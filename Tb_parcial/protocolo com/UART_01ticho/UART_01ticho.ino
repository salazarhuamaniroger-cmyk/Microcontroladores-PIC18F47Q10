/*
 * FORTI - ESP32 clasico ESP32-WROOM-32
 * Protocolo binario COBS + CRC-16/CCITT-FALSE
 *
 * UART2:
 * GPIO16 RX <- PIC RD0 TX2
 * GPIO17 TX -> PIC RD1 RX2
 *
 * 9600 baudios, 8N1
 *
 * Compatible con:
 * protocolo_com.c / protocolo_com.h
 * enlace_pic.c / enlace_pic.h
 */

#include <WiFi.h>
#include <WebServer.h>
#include <esp_system.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

// ================================================================
// WIFI SOFTAP
// ================================================================

const char* WIFI_SSID = "kalum";
const char* WIFI_PASS = "123456789";

IPAddress localIP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

// ================================================================
// UART2
// ================================================================

static const int PIN_RX_PIC = 16;
static const int PIN_TX_PIC = 17;

static const uint32_t UART_BAUD = 9600;

static const uint32_t PIC_TIMEOUT_MS = 1800;
static const uint32_t ACK_TIMEOUT_MS = 1100;
static const uint32_t CMD_COOLDOWN_MS = 400;

WebServer server(80);

// ================================================================
// PROTOCOLO BINARIO
// ================================================================

#define PROTO_VERSION       0x01

#define PKT_HEARTBEAT       0x01
#define PKT_TELEMETRY       0x02
#define PKT_NODE_EVENT      0x03
#define PKT_COMMAND         0x04
#define PKT_ACK             0x05
#define PKT_NACK            0x06
#define PKT_SYNC            0x07
#define PKT_STATUS          0x08

#define PROTO_MAX_PAYLOAD   64
#define PROTO_HEADER_SIZE   5
#define PROTO_CRC_SIZE      2

#define PROTO_MAX_RAW       (PROTO_HEADER_SIZE + PROTO_MAX_PAYLOAD + PROTO_CRC_SIZE)
#define PROTO_RX_BUFFER     80
#define PROTO_TX_BUFFER     80

// ================================================================
// ESTADO DE TELEMETRIA
// ================================================================

static bool picSeen = false;
static bool picAckSupported = false;

static int estado = 0;
static int nodos = 0;
static int nodoMapa = 0;
static int topico = 0;
static int gauss = 0;
static int iman = 0;
static int cmdAckPic = 0;

static uint32_t rxFrames = 0;
static uint32_t badFrames = 0;
static uint32_t rxOverflows = 0;
static uint32_t txCommands = 0;
static uint32_t ackTimeouts = 0;

static uint32_t lastFrameMs = 0;
static uint32_t statusCounter = 0;

static char lastValidLine[100] = "Sin tramas binarias";

// ================================================================
// RECEPCION COBS
// ================================================================

static uint8_t rxEncoded[PROTO_RX_BUFFER];
static size_t rxLen = 0;
static bool rxOverflow = false;

// ================================================================
// SECUENCIAS
// ================================================================

static uint16_t txSequence = 0;

// ================================================================
// CONTROL DE COMANDOS
// ================================================================

static bool pendingCommand = false;
static char pendingChar = '-';

static uint16_t pendingSequence = 0;

static bool pendingAckReceived = false;
static bool pendingNackReceived = false;

static uint32_t pendingStartedMs = 0;
static uint32_t pendingStatusBaseline = 0;
static uint32_t statusAfterAck = 0;

static char lastCommand = '-';

static bool lastCommandDone = false;
static bool lastCommandAck = false;
static bool lastCommandAccepted = false;

static bool hasNormalCommand = false;
static uint32_t lastNormalCommandMs = 0;

// ================================================================
// CRC-16/CCITT-FALSE
//
// Polinomio: 0x1021
// Inicial:   0xFFFF
// XOR final: 0x0000
// ================================================================

static uint16_t crc16_ccitt(const uint8_t* data, size_t length) {

  uint16_t crc = 0xFFFF;

  for (size_t i = 0; i < length; i++) {

    crc ^= ((uint16_t)data[i] << 8);

    for (uint8_t bit = 0; bit < 8; bit++) {

      if (crc & 0x8000) {
        crc = (uint16_t)((crc << 1) ^ 0x1021);
      } else {
        crc <<= 1;
      }
    }
  }

  return crc;
}

// ================================================================
// CODIFICACION COBS
// ================================================================

static size_t cobsEncode(
  const uint8_t* input,
  size_t length,
  uint8_t* output
) {

  size_t readIndex = 0;
  size_t writeIndex = 1;
  size_t codeIndex = 0;

  uint8_t code = 1;

  while (readIndex < length) {

    if (input[readIndex] == 0) {

      output[codeIndex] = code;

      code = 1;
      codeIndex = writeIndex++;

      readIndex++;

    } else {

      output[writeIndex++] = input[readIndex++];
      code++;

      if (code == 0xFF) {

        output[codeIndex] = code;

        code = 1;
        codeIndex = writeIndex++;
      }
    }
  }

  output[codeIndex] = code;

  return writeIndex;
}

// ================================================================
// DECODIFICACION COBS
// ================================================================

static size_t cobsDecode(
  const uint8_t* input,
  size_t length,
  uint8_t* output
) {

  if (length == 0) {
    return 0;
  }

  size_t readIndex = 0;
  size_t writeIndex = 0;

  while (readIndex < length) {

    uint8_t code = input[readIndex++];

    if (code == 0) {
      return 0;
    }

    size_t copyCount = (size_t)code - 1;

    if ((readIndex + copyCount) > length) {
      return 0;
    }


      for (size_t i = 0; i < copyCount; i++) {

      if (writeIndex >= PROTO_MAX_RAW) {
        return 0;
      }
    
      output[writeIndex++] = input[readIndex++];
    }

    if (code != 0xFF && readIndex < length) {
      output[writeIndex++] = 0;
    }

    if (writeIndex > PROTO_MAX_RAW) {
      return 0;
    }
  }

  return writeIndex;
}

// ================================================================
// CONVERSION BIG-ENDIAN
// ================================================================

static uint16_t readU16BE(const uint8_t* p) {
  return ((uint16_t)p[0] << 8) | p[1];
}

static uint32_t readU32BE(const uint8_t* p) {

  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

static void writeU16BE(uint8_t* p, uint16_t value) {
  p[0] = (uint8_t)(value >> 8);
  p[1] = (uint8_t)value;
}

// ================================================================
// CONEXION PIC
// ================================================================

static bool picOnline() {

  return picSeen &&
         ((uint32_t)(millis() - lastFrameMs) <= PIC_TIMEOUT_MS);
}

// ================================================================
// COMPROBACION DEL ESTADO ESPERADO
// ================================================================

static bool commandStateMatches(char c) {

  switch (c) {

    case 'E':
      return estado == 6;

    case '1':
      return topico == 1 &&
             estado == 0 &&
             nodos == 0;

    case '2':
      return topico == 2 &&
             estado == 0 &&
             nodos == 0;

    case 'F':
      return estado >= 1 && estado <= 4;

    case 'S':
      return estado == 0;

    case 'Z':
      return estado == 0 &&
             nodos == 0 &&
             nodoMapa == 0 &&
             topico == 0;

    default:
      return false;
  }
}

// ================================================================
// TRANSMISION DE UNA TRAMA BINARIA
// ================================================================

static bool enviarTrama(
  uint8_t tipo,
  uint16_t secuencia,
  const uint8_t* payload,
  uint8_t longitud
) {

  if (longitud > PROTO_MAX_PAYLOAD) {
    return false;
  }

  uint8_t raw[PROTO_MAX_RAW];
  uint8_t encoded[PROTO_TX_BUFFER];

  raw[0] = PROTO_VERSION;
  raw[1] = tipo;

  writeU16BE(&raw[2], secuencia);

  raw[4] = longitud;

  for (uint8_t i = 0; i < longitud; i++) {
    raw[5 + i] = payload[i];
  }

  size_t rawLength = PROTO_HEADER_SIZE + longitud;

  uint16_t crc = crc16_ccitt(raw, rawLength);

  raw[rawLength] = (uint8_t)(crc >> 8);
  raw[rawLength + 1] = (uint8_t)crc;

  rawLength += PROTO_CRC_SIZE;

  size_t encodedLength = cobsEncode(
    raw,
    rawLength,
    encoded
  );

  if (encodedLength + 1 > sizeof(encoded)) {
    return false;
  }

  encoded[encodedLength++] = 0x00;

  Serial2.write(encoded, encodedLength);

  return true;
}

// ================================================================
// ENVIO DE COMANDO AL PIC
// ================================================================

static bool enviarComandoBinario(char comando, uint16_t* secuenciaUsada) {

  uint8_t payload[1];

  payload[0] = (uint8_t)comando;

  uint16_t seq = txSequence++;

  if (!enviarTrama(
        PKT_COMMAND,
        seq,
        payload,
        1
      )) {

    return false;
  }

  if (secuenciaUsada != nullptr) {
    *secuenciaUsada = seq;
  }

  return true;
}

// ================================================================
// RECEPCION Y VALIDACION DE TRAMAS
// ================================================================

static void procesarTrama(
  const uint8_t* encoded,
  size_t encodedLength
) {

  uint8_t raw[PROTO_MAX_RAW];

  size_t rawLength = cobsDecode(
    encoded,
    encodedLength,
    raw
  );

  if (rawLength < PROTO_HEADER_SIZE + PROTO_CRC_SIZE) {
    badFrames++;
    return;
  }

  if (raw[0] != PROTO_VERSION) {
    badFrames++;
    return;
  }

  uint8_t tipo = raw[1];

  uint16_t secuencia = readU16BE(&raw[2]);

  uint8_t longitud = raw[4];

  if (longitud > PROTO_MAX_PAYLOAD) {
    badFrames++;
    return;
  }

  size_t expectedLength =
    PROTO_HEADER_SIZE +
    longitud +
    PROTO_CRC_SIZE;

  if (rawLength != expectedLength) {
    badFrames++;
    return;
  }

  uint16_t crcReceived =
    readU16BE(&raw[PROTO_HEADER_SIZE + longitud]);

  uint16_t crcCalculated =
    crc16_ccitt(
      raw,
      PROTO_HEADER_SIZE + longitud
    );

  if (crcReceived != crcCalculated) {
    badFrames++;
    return;
  }

  rxFrames++;

  picSeen = true;
  picAckSupported = true;
  lastFrameMs = millis();

  snprintf(
    lastValidLine,
    sizeof(lastValidLine),
    "BIN tipo=%02X seq=%u len=%u",
    tipo,
    secuencia,
    longitud
  );

  // --------------------------------------------------------------
  // STATUS
  // Payload:
  // [0] estado
  // [1] nodos
  // [2] nodo mapa
  // [3] topico
  // [4..5] gauss signed
  // [6] iman
  // [7] cmd_ok
  // --------------------------------------------------------------

  if (tipo == PKT_STATUS) {

    if (longitud != 8) {
      badFrames++;
      return;
    }

    estado = raw[5];
    nodos = raw[6];
    nodoMapa = raw[7];
    topico = raw[8];

    gauss = (int16_t)readU16BE(&raw[9]);

    iman = raw[11];

    cmdAckPic = raw[12];

    statusCounter++;

    return;
  }

  // --------------------------------------------------------------
  // HEARTBEAT
  // Payload:
  // [0..3] uptime
  // [4..5] ultima secuencia recibida por PIC
  // [6] estado enlace
  // --------------------------------------------------------------

  if (tipo == PKT_HEARTBEAT) {

    if (longitud != 7) {
      badFrames++;
      return;
    }

    return;
  }

  // --------------------------------------------------------------
  // ACK / NACK
  // Payload:
  // [0..1] secuencia del comando confirmado
  // [2] estado de validacion
  // --------------------------------------------------------------

  if (tipo == PKT_ACK || tipo == PKT_NACK) {

    if (longitud != 3) {
      badFrames++;
      return;
    }

    uint16_t acknowledgedSequence =
      readU16BE(&raw[5]);

    if (pendingCommand &&
        acknowledgedSequence == pendingSequence) {

      if (tipo == PKT_ACK && raw[7] == 0x00) {

        pendingAckReceived = true;
        pendingNackReceived = false;

        lastCommandAck = true;

        statusAfterAck = statusCounter;

        Serial.printf(
          "ACK valido para comando '%c', secuencia %u\n",
          pendingChar,
          pendingSequence
        );

      } else {

        pendingNackReceived = true;
        pendingAckReceived = false;

        lastCommandAck = false;

        Serial.printf(
          "NACK para comando '%c', secuencia %u\n",
          pendingChar,
          pendingSequence
        );
      }
    }

    return;
  }

  // Otros tipos validos se ignoran por ahora.
}

// ================================================================
// LECTOR UART2
// ================================================================

static void leerPIC() {

  while (Serial2.available() > 0) {

    uint8_t c = (uint8_t)Serial2.read();

    if (c == 0x00) {

      if (rxOverflow) {

        rxOverflows++;

      } else if (rxLen > 0) {

        procesarTrama(rxEncoded, rxLen);
      }

      rxLen = 0;
      rxOverflow = false;

      continue;
    }

    if (!rxOverflow) {

      if (rxLen < sizeof(rxEncoded)) {

        rxEncoded[rxLen++] = c;

      } else {

        rxOverflow = true;
        rxLen = 0;
      }
    }
  }
}

// ================================================================
// ACTUALIZACION DEL RESULTADO DE COMANDO
// ================================================================

static void actualizarACK() {

  if (!pendingCommand) {
    return;
  }

  // El PIC rechazo el comando.
  if (pendingNackReceived) {

    lastCommandDone = true;
    lastCommandAck = false;
    lastCommandAccepted = false;

    pendingCommand = false;

    return;
  }

  // El PIC recibio el comando.
  // Ahora esperamos un STATUS posterior al ACK.
  if (pendingAckReceived) {

    if (statusCounter > statusAfterAck &&
        commandStateMatches(pendingChar)) {

      lastCommandDone = true;
      lastCommandAck = true;
      lastCommandAccepted = true;

      pendingCommand = false;

      Serial.printf(
        "COMANDO '%c' confirmado por STATUS\n",
        pendingChar
      );

      return;
    }
  }

  if ((uint32_t)(millis() - pendingStartedMs) >= ACK_TIMEOUT_MS) {

    lastCommandDone = true;
    lastCommandAccepted = false;

    if (!pendingAckReceived) {
      lastCommandAck = false;
      ackTimeouts++;
    } else {
      // Hubo ACK de recepcion, pero no llego
      // el estado de aplicacion esperado.
      lastCommandAck = true;
    }

    pendingCommand = false;

    Serial.printf(
      "TIMEOUT comando '%c'. ACK=%s\n",
      pendingChar,
      lastCommandAck ? "SI" : "NO"
    );
  }
}

// ================================================================
// INICIO DE COMANDO
// ================================================================

static void iniciarComando(char c) {

  // E-STOP puede sustituir un comando normal pendiente.
  if (c == 'E') {
    pendingCommand = false;
  }

  uint16_t seq;

  if (!enviarComandoBinario(c, &seq)) {

    Serial.println("ERROR: no se pudo codificar comando");
    return;
  }

  pendingChar = c;
  lastCommand = c;

  pendingSequence = seq;

  pendingAckReceived = false;
  pendingNackReceived = false;

  pendingStartedMs = millis();
  pendingStatusBaseline = statusCounter;
  statusAfterAck = statusCounter;

  pendingCommand = true;

  lastCommandDone = false;
  lastCommandAck = false;
  lastCommandAccepted = false;

  txCommands++;

  Serial.printf(
    "ESP32 -> PIC: comando '%c', secuencia %u\n",
    c,
    seq
  );
}

// ================================================================
// CABECERAS HTTP
// ================================================================

static void enviarCabeceras() {

  server.sendHeader(
    "Cache-Control",
    "no-store, no-cache, must-revalidate, max-age=0"
  );

  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
  server.sendHeader("Connection", "close");
}

// ================================================================
// JSON
// Se conservan los nombres que utiliza la interfaz web.
// ================================================================

static void enviarJSON(int httpCode, const char* errorText = "") {

  char json[900];

  bool online = picOnline();

  uint32_t age = picSeen
    ? (uint32_t)(millis() - lastFrameMs)
    : 0xFFFFFFFFUL;

  char cmd =
    (lastCommand >= 32 && lastCommand <= 126)
    ? lastCommand
    : '-';

  snprintf(
    json,
    sizeof(json),

    "{\"seen\":%s,\"pic\":%s,\"ackSupport\":%s,\"ageMs\":%lu,"
    "\"estado\":%d,\"nodos\":%d,\"nodoMapa\":%d,\"topico\":%d,"
    "\"gauss\":%d,\"iman\":%d,\"ack\":%d,\"rx\":%lu,\"bad\":%lu,"
    "\"overflows\":%lu,\"tx\":%lu,\"ackTimeouts\":%lu,"
    "\"freeHeap\":%lu,\"uptimeMs\":%lu,"
    "\"pending\":%s,\"lastCmd\":\"%c\",\"cmdDone\":%s,"
    "\"cmdAck\":%s,\"cmdAccepted\":%s,\"lastLine\":\"%s\",\"error\":\"%s\"}",

    picSeen ? "true" : "false",
    online ? "true" : "false",
    picAckSupported ? "true" : "false",

    picSeen ? (unsigned long)age : 0UL,

    estado,
    nodos,
    nodoMapa,
    topico,
    gauss,
    iman,

    cmdAckPic,
    (unsigned long)rxFrames,
    (unsigned long)badFrames,
    (unsigned long)rxOverflows,
    (unsigned long)txCommands,
    (unsigned long)ackTimeouts,

    (unsigned long)ESP.getFreeHeap(),
    (unsigned long)millis(),

    pendingCommand ? "true" : "false",
    cmd,

    lastCommandDone ? "true" : "false",
    lastCommandAck ? "true" : "false",
    lastCommandAccepted ? "true" : "false",

    lastValidLine,
    errorText
  );

  enviarCabeceras();

  server.send(
    httpCode,
    "application/json; charset=utf-8",
    json
  );
}

// ================================================================
// VALIDACION DE COMANDOS
// ================================================================

static bool comandoValido(char c) {

  return c == 'E' ||
         c == '1' ||
         c == '2' ||
         c == 'F' ||
         c == 'S' ||
         c == 'Z';
}

// ================================================================
// MANEJADOR HTTP DE COMANDOS
// ================================================================

static void manejarComando() {

  if (!server.hasArg("c") ||
      server.arg("c").length() != 1) {

    enviarJSON(400, "Comando vacio o invalido");
    return;
  }

  const char c = server.arg("c").charAt(0);

  uint32_t now = millis();

  leerPIC();
  actualizarACK();

  if (!comandoValido(c)) {
    enviarJSON(400, "Comando no reconocido");
    return;
  }

  // E-STOP: prioridad sobre el comando pendiente.
  if (c == 'E') {

    iniciarComando('E');

    enviarJSON(
      202,
      "E-STOP transmitido; esperando confirmacion del PIC"
    );

    return;
  }

  if (!picOnline()) {
    enviarJSON(503, "No hay telemetria reciente del PIC");
    return;
  }

  if (!picAckSupported) {
    enviarJSON(409, "No se ha detectado protocolo binario valido");
    return;
  }

  if (pendingCommand) {

    enviarJSON(
      429,
      "Hay un comando esperando confirmacion"
    );

    return;
  }

  if (hasNormalCommand &&
      (uint32_t)(now - lastNormalCommandMs) < CMD_COOLDOWN_MS) {

    enviarJSON(429, "Espera antes de enviar otro comando");
    return;
  }

  if (estado == 6 && c != 'Z') {

    enviarJSON(
      409,
      "E-STOP activo: solo se permite Reiniciar"
    );

    return;
  }

  if (estado == 5 && c != 'Z') {

    enviarJSON(
      409,
      "Viaje terminado: pulsa Reiniciar"
    );

    return;
  }

  if (c == 'F' && (topico == 0 || estado != 0)) {

    enviarJSON(
      409,
      "Selecciona un topico y verifica que el robot este detenido"
    );

    return;
  }

  if ((c == '1' || c == '2') &&
      (estado != 0 || nodos > 0)) {

    enviarJSON(
      409,
      "No se puede cambiar el topico durante un recorrido"
    );

    return;
  }

  hasNormalCommand = true;
  lastNormalCommandMs = now;

  iniciarComando(c);

  enviarJSON(
    202,
    "Comando binario transmitido; esperando ACK y STATUS"
  );
}
// =========================================================================
// PAGINA WEB RESPONSIVE
// =========================================================================
static const char PAGINA[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="es">

<head>
<meta charset="utf-8">

<meta name="viewport"
content="width=device-width, initial-scale=1, viewport-fit=cover">

<meta name="theme-color" content="#0d4a9e">

<title>Forti · Control</title>

<style>

:root{
  --blue:#0d4a9e;
  --blue2:#1565c0;
  --muted:#53677f;
  --green:#23834b;
  --red:#c62828;
  --line:#d8e2ee;
  --paper:#fff
}

*{
  box-sizing:border-box
}

html{
  min-width:320px;
  background:#e9eff6
}

body{
  margin:0;
  min-height:100vh;
  min-height:100dvh;
  font-family:system-ui,-apple-system,"Segoe UI",Roboto,Arial,sans-serif;
  color:#16283e;
  background:#e9eff6
}

button{
  font:inherit;
  touch-action:manipulation
}

main{
  width:100%;
  max-width:480px;
  min-height:100vh;
  min-height:100dvh;
  margin:0 auto;
  padding:clamp(12px,4vw,22px);
  padding-bottom:calc(24px + env(safe-area-inset-bottom));
  background:linear-gradient(
    180deg,
    #d9e8f8 0,
    #f1f5f9 45%,
    #eef2f6 100%
  )
}

header{
  display:flex;
  align-items:flex-end;
  justify-content:space-between;
  gap:8px;
  flex-wrap:wrap
}

h1{
  margin:0;
  color:var(--blue);
  font-family:Georgia,"Times New Roman",serif;
  font-size:clamp(34px,10vw,44px);
  line-height:1
}

.version{
  font-size:10px;
  color:var(--muted);
  font-weight:700;
  text-align:right
}

.tag{
  margin:5px 0 0;
  color:var(--muted);
  font-size:11px
}

.hero{
  margin-top:14px;
  padding:17px;
  border-radius:22px;
  color:#fff;
  background:linear-gradient(135deg,#1257aa,#3687db);
  box-shadow:0 10px 24px #0d4a9e2b
}

.hero.done{
  background:linear-gradient(135deg,#1d6b3d,#32a764)
}

.hero.emerg{
  background:linear-gradient(135deg,#8b1717,#df3434)
}

.heroTop{
  display:flex;
  justify-content:space-between;
  align-items:center;
  gap:8px
}

.heroTop strong{
  font-size:11px;
  letter-spacing:.4px
}

.counter{
  font-size:11px;
  padding:4px 9px;
  border-radius:99px;
  background:#ffffff30;
  white-space:nowrap
}

.link{
  display:flex;
  align-items:center;
  gap:8px;
  margin-top:11px;
  padding:8px 10px;
  border-radius:11px;
  background:#ffffff24;
  font-size:11px;
  line-height:1.35;
  overflow-wrap:anywhere
}

.dot{
  width:9px;
  height:9px;
  border-radius:50%;
  flex:none;
  background:#31d17b
}

.dot.off{
  background:#ffb1a5
}

.state{
  margin:15px 0 0;
  font-size:clamp(24px,7vw,31px);
  line-height:1.08;
  font-weight:800;
  letter-spacing:-.5px;
  text-align:center;
  overflow-wrap:anywhere
}

.sub{
  margin:7px 0 0;
  text-align:center;
  font-size:11px;
  line-height:1.4;
  opacity:.96
}

.metrics{
  display:grid;
  grid-template-columns:repeat(2,minmax(0,1fr));
  gap:10px;
  margin-top:12px
}

.card{
  min-width:0;
  padding:13px;
  border:1px solid #e4ebf3;
  border-radius:17px;
  background:var(--paper);
  box-shadow:0 5px 16px #17385b12
}

.label{
  color:var(--muted);
  font-size:10px;
  font-weight:700;
  line-height:1.25
}

.value{
  margin-top:7px;
  color:var(--blue);
  font-size:clamp(18px,5vw,22px);
  font-weight:800;
  overflow-wrap:anywhere
}

.value.ok{
  color:var(--green)
}

.nodes{
  display:flex;
  gap:4px;
  flex-wrap:wrap;
  margin-top:9px
}

.nodes span{
  width:18px;
  height:18px;
  display:grid;
  place-items:center;
  border-radius:50%;
  border:1.5px solid #c7d5e5;
  background:#edf2f8;
  color:#61748c;
  font-size:9px;
  font-weight:800
}

.nodes span.on{
  border-color:#42b879;
  background:#2c9b5b;
  color:#fff
}

.nodes span.target{
  border-color:#5799e6;
  background:#dbeafe;
  color:var(--blue)
}

.smallNote{
  display:flex;
  align-items:center;
  gap:6px;
  margin-top:9px;
  color:var(--muted);
  font-size:10px;
  overflow-wrap:anywhere
}

.smallNote .dot{
  width:7px;
  height:7px
}

.section{
  display:flex;
  justify-content:space-between;
  align-items:center;
  gap:8px;
  margin:16px 2px 7px;
  color:var(--muted);
  font-size:10px;
  font-weight:800;
  text-transform:uppercase;
  letter-spacing:.3px
}

.badge{
  padding:3px 8px;
  border-radius:99px;
  background:#dceafe;
  color:var(--blue);
  font-size:9px;
  white-space:nowrap
}

.badge.red{
  background:#fee2e2;
  color:#a51f1f
}

.estop{
  width:100%;
  display:flex;
  align-items:center;
  justify-content:center;
  gap:10px;
  padding:13px 12px;
  border:2px solid #861b1b;
  border-radius:16px;
  background:linear-gradient(135deg,#ae1717,#e43737);
  color:#fff;
  box-shadow:0 7px 18px #c628283d;
  cursor:pointer
}

.estop:active{
  filter:brightness(.92)
}

.estop:disabled{
  opacity:.7
}

.estop .lamp{
  width:15px;
  height:15px;
  flex:none;
  border:3px solid #fff;
  border-radius:50%;
  background:#ffb5b5
}

.estop b{
  display:block;
  font-size:12px;
  line-height:1.25
}

.estop small{
  display:block;
  margin-top:3px;
  font-size:9px;
  line-height:1.3;
  opacity:.95
}

.topics,
.actions{
  display:grid;
  grid-template-columns:repeat(2,minmax(0,1fr));
  gap:9px
}

.topic{
  min-width:0;
  min-height:62px;
  padding:11px;
  border:1.5px solid #c8d8ea;
  border-radius:15px;
  background:#fff;
  text-align:left;
  cursor:pointer;
  box-shadow:0 4px 12px #17385b10
}

.topic b{
  display:block;
  color:var(--blue);
  font-size:12px
}

.topic small{
  display:block;
  margin-top:3px;
  color:var(--muted);
  font-size:9px;
  line-height:1.3
}

.topic.sel{
  border-color:#2676c9;
  background:#e5f0ff;
  box-shadow:0 0 0 2px #2676c92b
}

.act{
  display:flex;
  align-items:center;
  gap:8px;
  min-width:0;
  min-height:65px;
  padding:11px 9px;
  border:1.5px solid transparent;
  border-radius:15px;
  text-align:left;
  cursor:pointer
}

.act.go{
  background:#eaf8ef;
  border-color:#bde4cb
}

.act.stop{
  background:#fceeee;
  border-color:#efc5c5
}

.act .lamp{
  width:27px;
  height:27px;
  flex:none;
  border:3px solid #fff;
  border-radius:50%;
  background:#b9e2c8
}

.act.stop .lamp{
  background:#efb6b6
}

.act.go.sel .lamp{
  background:#299957;
  box-shadow:0 0 0 3px #a9dfbd
}

.act.stop.sel .lamp{
  background:#d52c2c;
  box-shadow:0 0 0 3px #f3bcbc
}

.act b{
  display:block;
  font-size:12px;
  overflow-wrap:anywhere
}

.act.go b{
  color:#1d713e
}

.act.stop b{
  color:#a31f1f
}

.act small{
  display:block;
  margin-top:3px;
  color:var(--muted);
  font-size:9px;
  line-height:1.25
}

.reset{
  width:100%;
  margin-top:8px;
  padding:12px;
  border:0;
  border-radius:14px;
  background:var(--blue);
  color:#fff;
  font-size:12px;
  font-weight:800;
  cursor:pointer
}

.notice{
  display:none;
  margin-top:10px;
  padding:10px 11px;
  border:1px solid #f1d38a;
  border-radius:12px;
  background:#fff7dd;
  color:#78520c;
  font-size:10px;
  line-height:1.4;
  overflow-wrap:anywhere
}

.notice.show{
  display:block
}

.notice.error{
  border-color:#efb0b0;
  background:#fff0f0;
  color:#9e1f1f
}

.notice.good{
  border-color:#b7e0c5;
  background:#effbf3;
  color:#1d713e
}

.debug{
  margin-top:12px;
  padding:10px 11px;
  border:1px solid #dce5ef;
  border-radius:12px;
  background:#ffffffb8;
  color:#52657c;
  font-size:9px;
  line-height:1.5;
  overflow-wrap:anywhere
}

.debug code{
  font-family:ui-monospace,Consolas,monospace;
  word-break:break-all
}

button:disabled{
  opacity:.42;
  cursor:not-allowed;
  filter:grayscale(.1)
}

button:focus-visible{
  outline:3px solid #ffbf47;
  outline-offset:2px
}

/* Telefonos estrechos */
@media(max-width:370px){

  main{
    padding:12px;
    padding-bottom:calc(20px + env(safe-area-inset-bottom))
  }

  .metrics{
    grid-template-columns:minmax(0,1fr)
  }

  .actions{
    grid-template-columns:minmax(0,1fr)
  }

  .card{
    padding:12px
  }

  .hero{
    padding:14px;
    border-radius:18px
  }

  .section{
    font-size:9px
  }
}

/* Telefonos medianos */
@media(min-width:371px) and (max-width:480px){

  main{
    padding-left:14px;
    padding-right:14px
  }

  .card{
    padding:12px
  }
}
/* Pantallas grandes */
@media(min-width:700px){

  body{
    padding:18px 0
  }

  main{
    min-height:calc(100vh - 36px);
    border-radius:22px;
    box-shadow:0 12px 38px #142d491a
  }
}


/* Diagnostico compacto: historial limitado en el navegador */
.diagPanel{
  margin-top:12px;padding:12px;border:1px solid #dce5ef;
  border-radius:14px;background:#fff;box-shadow:0 4px 12px #17385b0c
}
.diagGrid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.diagMetric{padding:9px;border-radius:10px;background:#f2f6fb;min-width:0}
.diagMetric small{display:block;color:var(--muted);font-size:9px;font-weight:700}
.diagMetric b{display:block;margin-top:4px;color:var(--blue);font-size:13px;overflow-wrap:anywhere}
.diagActions{display:flex;gap:8px;margin-top:9px}
.diagActions button{flex:1;min-width:0;padding:10px 7px;border:1px solid #cbd9e8;border-radius:10px;background:#f5f8fc;color:#174b85;font-size:10px;font-weight:800}
.eventLog{max-height:132px;overflow:auto;margin-top:9px;padding:8px;border-radius:9px;background:#101d2b;color:#d8e7f7;font:9px/1.55 ui-monospace,Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere}
.diagHint{margin-top:7px;color:var(--muted);font-size:9px;line-height:1.4}

</style>
</head>

<body>

<main>

  <header>
    <div>
      <h1>Forti</h1>
      <p class="tag">Panel de navegación · datos del PIC</p>
    </div>

    <div class="version">
      v2.4<br>
      UART2 · ACK real
    </div>
  </header>

  <section class="hero" id="hero" aria-live="polite">

    <div class="heroTop">
      <strong>ESTADO DEL SISTEMA</strong>
      <span class="counter" id="counter">Nodos: — / 4</span>
    </div>

    <div class="link">
      <span class="dot off" id="linkDot"></span>
      <span id="linkText">Esperando telemetría del PIC…</span>
    </div>

    <div class="state" id="stateText">SIN DATOS</div>

    <p class="sub" id="stateSub">
      La interfaz no inventa valores: espera una trama válida del PIC18F47Q10.
    </p>

  </section>

  <section class="metrics">

    <article class="card">

      <div class="label">NODOS DEL RECORRIDO</div>

      <div class="value" id="nodeValue">—</div>

      <div class="nodes">
        <span id="n1">1</span>
        <span id="n2">2</span>
        <span id="n3">3</span>
        <span id="n4">4</span>
        <span id="n5">5</span>
      </div>

      <div class="smallNote">
        <span class="dot off" id="nodeDot"></span>
        <span id="nodeNote">Sin telemetría</span>
      </div>

    </article>

    <article class="card">

      <div class="label">SENSOR HALL · SS49E</div>

      <div class="value" id="gaussValue">—</div>

      <div class="smallNote">
        <span class="dot off" id="hallDot"></span>
        <span id="hallText">Sin telemetría</span>
      </div>

      <div class="smallNote">
        Tópico: <b id="topicValue">—</b>
      </div>

    </article>

  </section>

  <div class="section">
    <span>Seguridad</span>
    <span class="badge red">Prioridad máxima</span>
  </div>

  <button class="estop" id="estop" type="button">
    <span class="lamp"></span>
    <span>
      <b>E-STOP · PARADA DE EMERGENCIA</b>
      <small>Se transmite sin esperar a que termine otro comando</small>
    </span>
  </button>

  <div class="section">
    <span>1. Seleccionar destino</span>
    <span class="badge">Obligatorio</span>
  </div>

  <div class="topics">

    <button class="topic" id="topic1" type="button">
      <b>Tópico 1</b>
      <small>Nodo 3 → desvío a izquierda · N4</small>
    </button>

    <button class="topic" id="topic2" type="button">
      <b>Tópico 2</b>
      <small>Nodo 3 → desvío a derecha · N5</small>
    </button>

  </div>

  <div class="section">
    <span>2. Movimiento</span>
    <span class="badge">Control</span>
  </div>

  <div class="actions">

    <button class="act go" id="go" type="button" disabled>
      <span class="lamp"></span>
      <span>
        <b>AVANZAR</b>
        <small id="goSub">Esperando PIC y tópico</small>
      </span>
    </button>

    <button class="act stop sel" id="stop" type="button" disabled>
      <span class="lamp"></span>
      <span>
        <b>DETENER</b>
        <small id="stopSub">Detenido</small>
      </span>
    </button>

  </div>

  <div class="section">
    <span>3. Nuevo recorrido</span>
    <span class="badge">Reinicio</span>
  </div>

  <button class="reset" id="reset" type="button" disabled>
    REINICIAR CONTADOR A CERO
  </button>

  <div class="notice show" id="notice">
    Esperando una trama HALL válida del PIC.
    Los controles de movimiento permanecen bloqueados.
  </div>

  <section class="diagPanel" aria-live="polite">
    <div class="section" style="margin:0 0 9px">
      <span>Diagnóstico del sistema</span>
      <span class="badge">Forti · ESP32</span>
    </div>

    <div class="diagGrid">
      <div class="diagMetric"><small>TRAMAS VÁLIDAS</small><b id="rxCount">0</b></div>
      <div class="diagMetric"><small>TRAMAS INVÁLIDAS</small><b id="badCount">0</b></div>
      <div class="diagMetric"><small>ACK DEL PIC</small><b id="ackCount">—</b></div>
      <div class="diagMetric"><small>EDAD DE TELEMETRÍA</small><b id="ageDiag">—</b></div>
      <div class="diagMetric"><small>COMANDOS TX</small><b id="txCount">0</b></div>
      <div class="diagMetric"><small>TIMEOUT ACK</small><b id="timeoutCount">0</b></div>
      <div class="diagMetric"><small>RAM LIBRE</small><b id="heapDiag">—</b></div>
      <div class="diagMetric"><small>UART RX OVERFLOW</small><b id="overflowDiag">0</b></div>
    </div>

    <div class="diagActions">
      <button id="copyDiag" type="button">COPIAR DIAGNÓSTICO</button>
      <button id="clearDiag" type="button">LIMPIAR REGISTRO</button>
    </div>
    <div class="eventLog" id="eventLog">Esperando eventos…</div>
    <div class="diagHint">El historial conserva como máximo 18 eventos en memoria del navegador. Copia este bloque y pégalo en ChatGPT para analizar el enlace y los errores.</div>
    <div class="debug">Última trama PIC: <code id="lastFrame">—</code></div>
  </section>

</main>

<script>

'use strict';

const $ = id => document.getElementById(id);

const EST = {
  STOP:0,
  RUN:1,
  PAUSE:2,
  LEFT:3,
  RIGHT:4,
  DONE:5,
  ESTOP:6
};

let current = null;
let normalBusy = false;
let lastEstopTap = 0;
let pollTimer = 0;
let noticeText = '';
let noticeType = '';

const EVENT_LIMIT = 18;
const diagEvents = [];
let previousPicOnline = null;
let previousPicState = null;
let previousBadFrames = null;

function logEvent(message) {
  const stamp = new Date().toLocaleTimeString();
  diagEvents.push(stamp + ' | ' + message);
  if (diagEvents.length > EVENT_LIMIT) diagEvents.shift();
  const box = $('eventLog');
  if (box) {
    box.textContent = diagEvents.length
      ? diagEvents.join('\n')
      : 'Sin eventos registrados';
    box.scrollTop = box.scrollHeight;
  }
}

function formatBytes(n) {
  if (!Number.isFinite(Number(n))) return '—';
  return (Number(n) / 1024).toFixed(1) + ' KB';
}

function diagnosticText() {
  const d = current || {};
  const lines = [
    'FORTI - REPORTE DE DIAGNOSTICO',
    'Fecha: ' + new Date().toISOString(),
    'Dispositivo: ESP32 clasico / ESP32-WROOM-32',
    'Firmware web: v2.4 diagnostico',
    'Wi-Fi AP: ' + location.host,
    'Pantalla: ' + window.innerWidth + 'x' + window.innerHeight,
    'Navegador: ' + navigator.userAgent,
    'UART: Serial2, GPIO16 RX / GPIO17 TX, 9600, 8N1',
    'PIC online: ' + !!d.pic,
    'ACK soportado: ' + !!d.ackSupport,
    'Edad telemetria ms: ' + (d.ageMs ?? '—'),
    'Estado: ' + (d.estado ?? '—'),
    'Nodos: ' + (d.nodos ?? '—'),
    'Nodo mapa: ' + (d.nodoMapa ?? '—'),
    'Topico: ' + (d.topico ?? '—'),
    'Gauss: ' + (d.gauss ?? '—'),
    'Iman: ' + (d.iman ?? '—'),
    'ACK PIC: ' + (d.ack ?? '—'),
    'Comando pendiente: ' + !!d.pending,
    'Ultimo comando: ' + (d.lastCmd ?? '—'),
    'Comandos TX: ' + (d.tx ?? '—'),
    'ACK timeout: ' + (d.ackTimeouts ?? '—'),
    'Tramas validas: ' + (d.rx ?? '—'),
    'Tramas invalidas: ' + (d.bad ?? '—'),
    'Error API: ' + (d.error || 'ninguno'),
    'Desbordamientos RX: ' + (d.overflows ?? '—'),
    'RAM libre: ' + (d.freeHeap ?? '—') + ' bytes',
    'Uptime ESP32 ms: ' + (d.uptimeMs ?? '—'),
    'Ultima trama: ' + (d.lastLine ?? '—'),
    '',
    'HISTORIAL DE EVENTOS:',
    ...(diagEvents.length ? diagEvents : ['Sin eventos'])
  ];
  return lines.join('\n');
}

const wait = ms =>
  new Promise(resolve => setTimeout(resolve, ms));

// ---------------- Mensajes de estado ----------------
function setNotice(text, type='') {

  noticeText = text;
  noticeType = type;

  const el = $('notice');

  el.textContent = text;
  el.className = 'notice show' + (type ? ' ' + type : '');
}

// ---------------- Verificacion de conexion ----------------
function onlineAndAck(d) {
  return !!(d && d.pic && d.ackSupport);
}

// ---------------- Actualizacion de interfaz ----------------
function render(d) {

  current = d;

  const seen = !!d.seen;
  const pic = !!d.pic;
  const ack = !!d.ackSupport;

  if (previousPicOnline !== pic) {
    logEvent(pic ? 'Enlace PIC recuperado' : 'PIC sin telemetria reciente');
    previousPicOnline = pic;
  }
  if (pic && previousPicState !== d.estado) {
    logEvent('Estado PIC: ' + d.estado + ' | nodo N' + d.nodoMapa + ' | topico ' + d.topico);
    previousPicState = d.estado;
  }
  if (previousBadFrames !== null && Number(d.bad) > previousBadFrames) {
    logEvent('Se detectaron tramas UART invalidas: total ' + d.bad);
  }
  previousBadFrames = Number(d.bad || 0);

  const emerg = seen && d.estado === EST.ESTOP;
  const done = seen && d.estado === EST.DONE;

  const moving = seen &&
    [EST.RUN, EST.PAUSE, EST.LEFT, EST.RIGHT].includes(d.estado);

  $('hero').classList.toggle('emerg', emerg);
  $('hero').classList.toggle('done', done);

  $('linkDot').classList.toggle('off', !pic);

  $('linkText').textContent = pic
    ? (
        ack
        ? 'PIC en línea · protocolo de 7 campos'
        : 'PIC en línea · firmware antiguo de 6 campos'
      )
    : (
        seen
        ? 'PIC sin telemetría reciente'
        : 'Esperando telemetría del PIC…'
      );

  $('stateText').textContent = !pic
    ? (seen ? 'PIC DESCONECTADO' : 'SIN DATOS')
    : emerg
      ? 'E-STOP ACTIVO'
      : done
        ? 'META ALCANZADA'
        : d.estado === EST.RUN
          ? 'EN MARCHA'
          : d.estado === EST.PAUSE
            ? 'PREPARANDO DESVÍO'
            : d.estado === EST.LEFT
              ? 'DESVÍO IZQUIERDO'
              : d.estado === EST.RIGHT
                ? 'DESVÍO DERECHO'
                : 'DETENIDO';

  $('stateSub').textContent = !pic
    ? 'No hay una trama HALL reciente. Revisa el enlace PIC TX2 → ESP32 RX2.'
    : !ack
      ? 'El PIC transmite 6 campos; para confirmar comandos debe transmitir 7 campos incluyendo cmd_ok.'
      : emerg
        ? 'El PIC confirmó la parada de emergencia.'
        : done
          ? 'El PIC informa que alcanzó el imán de destino y detuvo el movimiento.'
          : moving
            ? 'Estado de movimiento informado directamente por el PIC.'
            : (
                d.topico === 0
                ? 'Selecciona Tópico 1 o Tópico 2 antes de iniciar.'
                : 'Tópico ' + d.topico + ' recibido desde el PIC.'
              );

  // ---------------- Nodos y telemetria ----------------
  $('counter').textContent =
    'Nodos: ' + (seen ? d.nodos : '—') + ' / 4';

  $('nodeValue').textContent =
    seen ? (d.nodos + ' · N' + d.nodoMapa) : '—';

  $('gaussValue').textContent =
    seen ? (d.gauss + ' G') : '—';

  $('topicValue').textContent =
    seen ? (d.topico === 0 ? 'Ninguno' : d.topico) : '—';

  $('nodeDot').classList.toggle(
    'off',
    !seen || d.nodos === 0
  );

  $('nodeNote').textContent = !seen
    ? 'Sin telemetría'
    : done
      ? 'Destino alcanzado'
      : d.nodoMapa > 0
        ? 'Último nodo: N' + d.nodoMapa
        : 'En origen';

  $('hallDot').classList.toggle(
    'off',
    !seen || d.iman !== 1
  );

  $('hallText').textContent = !seen
    ? 'Sin telemetría'
    : (d.iman === 1 ? 'Imán presente' : 'Sin imán');

  [1,2,3,4,5].forEach(i => {

    const el = $('n' + i);

    el.className = '';

    if (
      seen &&
      (
        (i <= 3 && d.nodos >= i) ||
        d.nodoMapa === i
      )
    ) {
      el.classList.add('on');

    } else if (
      seen &&
      (
        (i === 4 && d.topico === 1) ||
        (i === 5 && d.topico === 2)
      )
    ) {
      el.classList.add('target');
    }
  });

  // ---------------- Diagnostico ----------------
  $('rxCount').textContent = d.rx;
  $('badCount').textContent = d.bad;

  $('ackCount').textContent =
    ack ? d.ack : 'No disponible';

  $('ageDiag').textContent = pic ? d.ageMs + ' ms' : 'Sin enlace';
  $('txCount').textContent = d.tx ?? 0;
  $('timeoutCount').textContent = d.ackTimeouts ?? 0;
  $('heapDiag').textContent = formatBytes(d.freeHeap);
  $('overflowDiag').textContent = d.overflows ?? 0;

  $('lastFrame').textContent =
    d.lastLine || '—';

  // ---------------- Seleccion de topico ----------------
  $('topic1').classList.toggle(
    'sel',
    seen && d.topico === 1
  );

  $('topic2').classList.toggle(
    'sel',
    seen && d.topico === 2
  );

  const can = onlineAndAck(d);

  const canChoose =
    can &&
    !normalBusy &&
    d.estado === EST.STOP &&
    d.nodos === 0;

  $('topic1').disabled = !canChoose;
  $('topic2').disabled = !canChoose;

  // ---------------- Botones de movimiento ----------------
  $('go').disabled =
    !can ||
    normalBusy ||
    d.estado !== EST.STOP ||
    d.topico === 0;

  $('stop').disabled =
    !can ||
    normalBusy ||
    emerg ||
    done ||
    !moving;

  $('reset').disabled =
    !can ||
    normalBusy;

  $('go').classList.toggle('sel', moving);
  $('stop').classList.toggle('sel', !moving);

  $('goSub').textContent = !can
    ? 'Requiere PIC + ACK'
    : d.topico === 0
      ? 'Selecciona tópico'
      : 'Iniciar / reanudar';

  $('stopSub').textContent = moving
    ? 'Detener movimiento'
    : 'No está en marcha';

  // ---------------- Mensajes de enlace ----------------
  if (!pic) {

    setNotice(
      'Sin tramas HALL recientes. Comprueba alimentación del PIC, GND común y PIC RD0/TX2 → ESP32 GPIO16/RX2.',
      'error'
    );

  } else if (!ack) {

    setNotice(
      'Hay comunicación PIC → ESP32, pero el PIC usa el protocolo antiguo de 6 campos. Graba el main.c que envía 7 campos y cmd_ok; por seguridad no habilito la marcha.',
      'error'
    );

  } else if (emerg) {

    setNotice(
      'E-STOP confirmado por el PIC. Solo Reiniciar puede liberar el bloqueo.',
      'error'
    );

  } else if (done) {

    setNotice(
      'Fin de recorrido confirmado por el PIC. Reinicia para comenzar otro viaje.',
      'good'
    );

  } else if (!noticeText || noticeType === 'error') {

    setNotice(
      d.topico === 0
        ? 'Selecciona un tópico. AVANZAR seguirá bloqueado hasta que el PIC confirme la selección.'
        : 'Enlace PIC activo y protocolo ACK disponible.',
      ''
    );
  }
}

// ---------------- Peticion de estado al ESP32 ----------------
async function getState() {

  const r = await fetch(
    '/estado?t=' + Date.now(),
    {cache:'no-store'}
  );

  if (!r.ok) {
    throw new Error('HTTP ' + r.status);
  }

  const d = await r.json();

  render(d);

  return d;
}

// ---------------- Consulta periodica ----------------
async function pollLoop() {

  try {
    if (!normalBusy) {
      await getState();
    }

  } catch (e) {

    $('linkDot').classList.add('off');

    $('linkText').textContent =
      'No responde el servidor Wi-Fi del ESP32';
    logEvent('Error HTTP: no responde el servidor del ESP32');
  }

  pollTimer = setTimeout(
    pollLoop,
    normalBusy ? 250 : 450
  );
}

// ---------------- Espera de confirmacion ----------------
async function waitForCommand(c, timeoutMs=1400) {

  const start = Date.now();

  while (Date.now() - start < timeoutMs) {

    const d = await getState();

    if (d.lastCmd === c && d.cmdDone) {
      return d;
    }

    if (c !== 'E' && d.lastCmd === 'E') {
      throw new Error(
        'E-STOP tomó prioridad y canceló la espera del comando normal.'
      );
    }

    await wait(110);
  }

  throw new Error(
    'Tiempo agotado esperando respuesta del PIC.'
  );
}

// ---------------- Comandos normales ----------------
async function sendNormal(c) {

  if (normalBusy || !onlineAndAck(current)) {
    return;
  }

  normalBusy = true;

  clearTimeout(pollTimer);

  if (current) {
    render(current);
  }

  try {

    const r = await fetch(
      '/cmd?c=' + encodeURIComponent(c) + '&t=' + Date.now(),
      {cache:'no-store'}
    );

    const q = await r.json();

    if (!r.ok) {
      throw new Error(
        q.error || 'El ESP32 rechazó el comando.'
      );
    }

    const d = await waitForCommand(c);

    if (!d.cmdAck) {
      throw new Error(
        'El ESP32 transmitió el byte, pero el PIC no devolvió ACK. Revisa GPIO17/TX2 → RD1/RX2.'
      );
    }

    if (!d.cmdAccepted) {
      throw new Error(
        'El PIC recibió el comando, pero su estado no confirma que la acción haya sido aceptada.'
      );
    }

    setNotice(
      'PIC confirmó el comando ' + c + ' y el estado recibido coincide.',
      'good'
    );
    logEvent('Comando ' + c + ' confirmado por ACK y estado');

  } catch (e) {

    setNotice(
      e.message || 'Fallo de comunicación.',
      'error'
    );
    logEvent('Error comando ' + c + ': ' + (e.message || 'fallo de comunicacion'));

  } finally {

    normalBusy = false;

    try {
      await getState();
    } catch (_) {}

    pollTimer = setTimeout(pollLoop, 150);
  }
}

// ---------------- Parada de emergencia ----------------
async function sendEstop() {

  const now = Date.now();

  if (now - lastEstopTap < 180) {
    return;
  }

  lastEstopTap = now;

  // No se bloquea por normalBusy:
  // el E-STOP puede sustituir el comando pendiente.
  try {

    const r = await fetch(
      '/cmd?c=E&t=' + now,
      {cache:'no-store'}
    );

    const q = await r.json();

    if (!r.ok) {
      throw new Error(
        q.error || 'No se pudo transmitir E-STOP.'
      );
    }

    const d = await waitForCommand('E', 1400);

    if (d.cmdAck && d.cmdAccepted) {

      setNotice(
        'E-STOP confirmado por el PIC.',
        'error'
      );
      logEvent('E-STOP confirmado por PIC');

    } else {

      setNotice(
        'El ESP32 envió E-STOP, pero el PIC no confirmó el estado de emergencia.',
        'error'
      );
    }

  } catch (e) {

    setNotice(
      e.message || 'No se confirmó E-STOP. Revisa el enlace.',
      'error'
    );
    logEvent('E-STOP: ' + (e.message || 'sin confirmacion'));

  } finally {

    try {
      await getState();
    } catch (_) {}

    if (!normalBusy) {
      pollTimer = setTimeout(pollLoop, 150);
    }
  }
}

// ---------------- Eventos de botones ----------------
$('topic1').addEventListener(
  'click',
  () => sendNormal('1')
);

$('topic2').addEventListener(
  'click',
  () => sendNormal('2')
);

$('go').addEventListener(
  'click',
  () => sendNormal('F')
);

$('stop').addEventListener(
  'click',
  () => sendNormal('S')
);

$('reset').addEventListener(
  'click',
  () => sendNormal('Z')
);

$('estop').addEventListener(
  'click',
  sendEstop
);

$('copyDiag').addEventListener('click', async () => {
  const report = diagnosticText();
  try {
    await navigator.clipboard.writeText(report);
    setNotice('Diagnóstico copiado. Pégalo en el chat para revisarlo.', 'good');
    logEvent('Reporte de diagnostico copiado');
  } catch (e) {
    // Alternativa compatible con navegadores que bloquean Clipboard API.
    const area = document.createElement('textarea');
    area.value = report;
    area.style.position = 'fixed';
    area.style.opacity = '0';
    document.body.appendChild(area);
    area.select();
    const ok = document.execCommand('copy');
    area.remove();
    setNotice(ok ? 'Diagnóstico copiado.' : 'No se pudo copiar; selecciona el registro manualmente.', ok ? 'good' : 'error');
  }
});

$('clearDiag').addEventListener('click', () => {
  diagEvents.length = 0;
  logEvent('Registro limpiado por el usuario');
});

// Iniciar consulta al ESP32
pollLoop();

</script>

</body>
</html>
)rawliteral";
// =========================================================================
// CONFIGURACION INICIAL DEL ESP32
// =========================================================================

void setup() {

  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("======================================");
  Serial.println("       FORTI - ESP32 v2.5 BINARIO");
  Serial.println("======================================");

  Serial.printf(
    "Reset reason: %d\n",
    (int)esp_reset_reason()
  );

  // --------------------------------------------------------------
  // UART2: ESP32-WROOM-32
  // GPIO16 = RX2
  // GPIO17 = TX2
  // --------------------------------------------------------------

  Serial2.begin(
    UART_BAUD,
    SERIAL_8N1,
    PIN_RX_PIC,
    PIN_TX_PIC
  );

  Serial.println("UART2 iniciado");
  Serial.println("RX2 = GPIO16");
  Serial.println("TX2 = GPIO17");
  Serial.println("Baud = 9600");
  Serial.println("Formato = 8N1");

  // --------------------------------------------------------------
  // WIFI ACCESS POINT
  // --------------------------------------------------------------

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);

  WiFi.softAPConfig(
    localIP,
    gateway,
    subnet
  );

  bool apOK = WiFi.softAP(
    WIFI_SSID,
    WIFI_PASS
  );

  delay(200);

  Serial.println();

  if (apOK) {
    Serial.println("Punto de acceso iniciado");
  } else {
    Serial.println("ERROR al iniciar punto de acceso");
  }

  Serial.print("SSID: ");
  Serial.println(WIFI_SSID);

  Serial.print("IP: http://");
  Serial.println(WiFi.softAPIP());

  // --------------------------------------------------------------
  // PAGINA WEB
  // --------------------------------------------------------------

  server.on("/", HTTP_GET, []() {

    enviarCabeceras();

    server.send_P(
      200,
      "text/html; charset=utf-8",
      PAGINA
    );
  });

  // --------------------------------------------------------------
  // ESTADO DEL PIC
  // --------------------------------------------------------------

  server.on("/estado", HTTP_GET, []() {

    leerPIC();
    actualizarACK();

    enviarJSON(200);
  });

  // --------------------------------------------------------------
  // COMANDOS
  // --------------------------------------------------------------

  server.on(
    "/cmd",
    HTTP_GET,
    manejarComando
  );

  // --------------------------------------------------------------
  // RUTAS NO ENCONTRADAS
  // --------------------------------------------------------------

  server.onNotFound([]() {

    enviarCabeceras();

    server.send(
      404,
      "text/plain; charset=utf-8",
      "Ruta no encontrada"
    );
  });

  server.begin();

  Serial.println();
  Serial.println("Servidor HTTP listo");
  Serial.println("FORTI disponible en http://192.168.4.1");
  Serial.println("Esperando tramas binarias del PIC...");
  Serial.println();
}

// =========================================================================
// BUCLE PRINCIPAL DEL ESP32
// =========================================================================

void loop() {

  // Leer continuamente las tramas binarias del PIC.
  leerPIC();

  // Actualizar confirmaciones de comandos.
  actualizarACK();

  // Atender solicitudes HTTP.
  server.handleClient();

  // Espera minima para no bloquear el procesador.
  delay(1);
}
