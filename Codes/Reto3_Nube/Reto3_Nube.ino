// =====================================================
//  Reto 3 - Telemetria a la nube (ThingSpeak)
//  API REST con API key + cola local en flash (LittleFS)
//  Practica Tema 4.3 - Internet de las Cosas - ITSOEH
// =====================================================
//  Como funciona:
//   1. Cada 20 s toma una lectura, le pone un numero de secuencia (seq)
//      y la hora real (NTP), y la AGREGA a /cola.csv en la flash.
//   2. Si hay WiFi, manda a ThingSpeak las pendientes, de la mas vieja
//      a la mas nueva, en un solo POST (bulk_update) con su hora original.
//   3. Solo cuando ThingSpeak confirma ({"success":true}) guarda el
//      ultimo seq confirmado en memoria no volatil y borra esas lineas.
//      -> Sin WiFi: las lecturas se acumulan y no se pierde ninguna,
//         ni aunque la placa se reinicie.
//      -> Sin duplicados: una lectura con seq <= ultimo confirmado
//         nunca se vuelve a enviar.
// =====================================================
//  Librerias (Gestor de librerias):
//    - "DHT sensor library" de Adafruit: SOLO si SIMULADO = 0
//    - "ArduinoJson" de Benoit Blanchon, version 7.x
//  HTTPClient, LittleFS y Preferences ya vienen con el core ESP32.
// =====================================================

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <time.h>
#include <ArduinoJson.h>

// ---------------- CONFIGURACION (cambia esto) ----------------
const char* WIFI_SSID = "Estudiantes";
const char* WIFI_PASS = "SomosLobos";
const char* NODO      = "Nodo1";
const char* API_KEY   = "itsoeh-iot-2026";     // la del Reto 2

// ThingSpeak: Channel ID y Write API Key de tu canal
const char* TS_CHANNEL_ID = "3596657";
const char* TS_WRITE_KEY  = "RX6FPNV6FRY63IW7";

// 1 = lecturas SIMULADAS (temperatura, humedad y luz): no necesita
//     sensores ni la libreria DHT. La API lo avisa con "simulado": true.
// 0 = lecturas reales con DHT22 + LDR (requiere la libreria DHT de Adafruit)
#define SIMULADO 1

#if !SIMULADO
#include <DHT.h>
#endif

// ---------------- PINES (ajusta a tu cableado) ---------------
#define PIN_DHT   4
#define TIPO_DHT  DHT22
#define PIN_LDR   34       // ADC1 (32-39): ADC2 no funciona con WiFi
#define PIN_LED   2

// ---------------- TIEMPOS -------------------------------------
const unsigned long INTERVALO_MS = 20000;      // >= 15 s (limite ThingSpeak gratis)
const int TAM_HISTORIAL = 10;                  // /api/historial: ultimas 10
const int MAX_POR_ENVIO = 50;                  // lecturas por POST
const char* ARCHIVO_COLA = "/cola.csv";
const char* ARCHIVO_TMP  = "/cola.tmp";

WebServer server(80);
#if !SIMULADO
DHT dht(PIN_DHT, TIPO_DHT);
#endif
Preferences prefs;

struct Lectura {
  unsigned long t_s;
  float temp;
  float hum;
  int luz;
};
Lectura historial[TAM_HISTORIAL];
int numLecturas = 0;
unsigned long ultimoMuestreo = 0;
bool ledEncendido = false;

// Estado de la telemetria
uint32_t seqActual = 0;          // ultimo seq asignado a una lectura
uint32_t ultimoSeqEnviado = 0;   // ultimo seq que la nube CONFIRMO
int ultimoCodigoNube = 0;
String ultimoEnvioOk = "nunca";

// =============================================================
//  Sensores
// =============================================================
float tempSim = 24.0, humSim = 45.0;
int luzSim = 60;

float leerTemperatura() {
#if !SIMULADO
  return dht.readTemperature();
#endif
  tempSim = constrain(tempSim + random(-5, 6) / 10.0f, 18.0f, 32.0f);
  return tempSim;
}

float leerHumedad() {
#if !SIMULADO
  return dht.readHumidity();
#endif
  humSim = constrain(humSim + random(-10, 11) / 10.0f, 30.0f, 70.0f);
  return humSim;
}

int leerLuzPct() {
#if SIMULADO
  luzSim = constrain(luzSim + (int)random(-3, 4), 5, 95);
  return luzSim;
#endif
  int crudo = analogRead(PIN_LDR);
  return map(crudo, 0, 4095, 0, 100);          // si sale al reves: map(crudo, 0, 4095, 100, 0)
}

float redondear1(float x) { return roundf(x * 10.0f) / 10.0f; }

// =============================================================
//  Hora (NTP, en UTC)
// =============================================================
bool horaValida() { return time(nullptr) > 1700000000; }   // ya sincronizo NTP

String fechaUTC(time_t t) {
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S +0000", &tmv);
  return String(buf);
}

// =============================================================
//  Respuestas JSON y API key
// =============================================================
void enviarJson(int codigo, JsonDocument& doc) {
  String salida;
  serializeJson(doc, salida);
  server.send(codigo, "application/json", salida);
}

void enviarError(int codigo, const String& mensaje) {
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["codigo"] = codigo;
  doc["error"] = mensaje;
  enviarJson(codigo, doc);
}

bool autorizado() {
  if (server.header("X-API-Key") == API_KEY) return true;
  enviarError(401, "API key invalida o ausente");
  return false;
}

// =============================================================
//  Cola local en flash
// =============================================================

// Agrega una lectura al final de la cola: seq,epoch,temp,hum,luz
void encolarLectura(float t, float h, int luz) {
  if (!horaValida()) {
    Serial.println("[NUBE] Aun no hay hora NTP: lectura no encolada");
    return;
  }
  seqActual++;
  prefs.putUInt("seq", seqActual);             // el contador sobrevive reinicios
  File f = LittleFS.open(ARCHIVO_COLA, FILE_APPEND);
  if (!f) {
    Serial.println("[NUBE] Error abriendo la cola");
    return;
  }
  f.printf("%lu,%lu,%.1f,%.1f,%d\n", (unsigned long)seqActual,
           (unsigned long)time(nullptr), t, h, luz);
  f.close();
}

// Cuenta las lecturas que la nube aun no ha confirmado
int contarPendientes() {
  File f = LittleFS.open(ARCHIVO_COLA, FILE_READ);
  if (!f) return 0;
  int n = 0;
  while (f.available()) {
    String l = f.readStringUntil('\n');
    unsigned long seq;
    if (sscanf(l.c_str(), "%lu", &seq) == 1 && seq > ultimoSeqEnviado) n++;
  }
  f.close();
  return n;
}

// Reescribe la cola dejando solo lo que NO se ha confirmado
void compactarCola() {
  File in = LittleFS.open(ARCHIVO_COLA, FILE_READ);
  File out = LittleFS.open(ARCHIVO_TMP, FILE_WRITE);
  if (!in || !out) {
    if (in) in.close();
    if (out) out.close();
    return;
  }
  while (in.available()) {
    String l = in.readStringUntil('\n');
    l.trim();
    unsigned long seq;
    if (l.length() && sscanf(l.c_str(), "%lu", &seq) == 1 && seq > ultimoSeqEnviado) {
      out.println(l);
    }
  }
  in.close();
  out.close();
  LittleFS.remove(ARCHIVO_COLA);
  LittleFS.rename(ARCHIVO_TMP, ARCHIVO_COLA);
}

// Manda a ThingSpeak las pendientes, en orden, con su hora original
void enviarPendientes() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[NUBE] Sin WiFi. Pendientes en cola: %d\n", contarPendientes());
    return;
  }
  File f = LittleFS.open(ARCHIVO_COLA, FILE_READ);
  if (!f) return;

  JsonDocument doc;
  doc["write_api_key"] = TS_WRITE_KEY;
  JsonArray updates = doc["updates"].to<JsonArray>();
  uint32_t ultimoDelLote = 0;
  int n = 0;

  while (f.available() && n < MAX_POR_ENVIO) {
    String l = f.readStringUntil('\n');
    l.trim();
    if (l.length() == 0) continue;
    unsigned long seq, ts;
    float t, h;
    int luz;
    if (sscanf(l.c_str(), "%lu,%lu,%f,%f,%d", &seq, &ts, &t, &h, &luz) != 5) continue;
    if (seq <= ultimoSeqEnviado) continue;     // ya confirmado: NO se duplica

    JsonObject u = updates.add<JsonObject>();
    u["created_at"] = fechaUTC((time_t)ts);    // hora en que se MIDIO, no en que se envio
    u["field1"] = String(t, 1);
    u["field2"] = String(h, 1);
    u["field3"] = luz;
    u["field4"] = seq;                         // permite verificar orden y duplicados
    ultimoDelLote = seq;
    n++;
  }
  f.close();
  if (n == 0) return;

  String cuerpo;
  serializeJson(doc, cuerpo);

  WiFiClientSecure cliente;
  cliente.setInsecure();                       // sin validar certificado (aceptable en el lab)
  HTTPClient http;
  String url = String("https://api.thingspeak.com/channels/") + TS_CHANNEL_ID + "/bulk_update.json";
  http.begin(cliente, url);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(8000);
  int codigo = http.POST(cuerpo);
  String respuesta = http.getString();
  http.end();
  ultimoCodigoNube = codigo;

  if ((codigo == 200 || codigo == 202) && respuesta.indexOf("true") >= 0) {
    // Primero se guarda la confirmacion y DESPUES se borra de la cola:
    // si se va la luz a la mitad, al reiniciar no se reenvia nada repetido.
    ultimoSeqEnviado = ultimoDelLote;
    prefs.putUInt("enviado", ultimoSeqEnviado);
    compactarCola();
    ultimoEnvioOk = fechaUTC(time(nullptr));
    Serial.printf("[NUBE] OK: %d lecturas enviadas (hasta seq %lu). Pendientes: %d\n",
                  n, (unsigned long)ultimoSeqEnviado, contarPendientes());
  } else {
    Serial.printf("[NUBE] Fallo el envio (HTTP %d): %s -> se reintenta en 20 s\n",
                  codigo, respuesta.c_str());
  }
}

// =============================================================
//  Handlers de la API
// =============================================================
void handleIndice() {
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["auth"] = "Encabezado X-API-Key requerido en todas las rutas excepto /api";
  JsonArray e = doc["endpoints"].to<JsonArray>();
  e.add("GET  /api");
  e.add("GET  /api/estado");
  e.add("GET  /api/sensores");
  e.add("GET  /api/sensores/temperatura");
  e.add("GET  /api/historial");
  e.add("GET  /api/nube");
  e.add("POST /api/led   {\"led\": true|false}");
  enviarJson(200, doc);
}

void handleEstado() {
  if (!autorizado()) return;
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi_dbm"] = WiFi.RSSI();
  doc["heap_libre"] = ESP.getFreeHeap();
  doc["uptime_s"] = millis() / 1000;
  enviarJson(200, doc);
}

void handleSensores() {
  if (!autorizado()) return;
  float t = leerTemperatura();
  float h = leerHumedad();
  if (isnan(t) || isnan(h)) {
    enviarError(503, "Fallo la lectura del DHT22");
    return;
  }
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["temperatura_c"] = redondear1(t);
  doc["humedad_pct"] = redondear1(h);
  doc["luz_pct"] = leerLuzPct();
  doc["led"] = ledEncendido;
  doc["simulado"] = (bool)SIMULADO;
  doc["uptime_s"] = millis() / 1000;
  enviarJson(200, doc);
}

void handleTemperatura() {
  if (!autorizado()) return;
  float t = leerTemperatura();
  if (isnan(t)) {
    enviarError(503, "Fallo la lectura del DHT22");
    return;
  }
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["temperatura_c"] = redondear1(t);
  doc["simulado"] = (bool)SIMULADO;
  enviarJson(200, doc);
}

void handleHistorial() {
  if (!autorizado()) return;
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["intervalo_s"] = INTERVALO_MS / 1000;
  doc["total"] = numLecturas;
  doc["simulado"] = (bool)SIMULADO;
  JsonArray arr = doc["lecturas"].to<JsonArray>();
  for (int i = 0; i < numLecturas; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["t_s"] = historial[i].t_s;
    o["temperatura_c"] = historial[i].temp;
    o["humedad_pct"] = historial[i].hum;
    o["luz_pct"] = historial[i].luz;
  }
  enviarJson(200, doc);
}

// GET /api/nube -> estado de la telemetria (evidencia del reto)
void handleNube() {
  if (!autorizado()) return;
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["plataforma"] = "ThingSpeak";
  doc["canal"] = TS_CHANNEL_ID;
  doc["hora_ntp_ok"] = horaValida();
  doc["pendientes_en_cola"] = contarPendientes();
  doc["ultimo_seq_generado"] = seqActual;
  doc["ultimo_seq_confirmado"] = ultimoSeqEnviado;
  doc["ultimo_codigo_http"] = ultimoCodigoNube;
  doc["ultimo_envio_ok_utc"] = ultimoEnvioOk;
  enviarJson(200, doc);
}

void handleLed() {
  if (!autorizado()) return;
  if (!server.hasArg("plain") || server.arg("plain").length() == 0) {
    enviarError(400, "Falta el cuerpo JSON");
    return;
  }
  JsonDocument entrada;
  if (deserializeJson(entrada, server.arg("plain"))) {
    enviarError(400, "JSON invalido");
    return;
  }
  if (!entrada["led"].is<bool>()) {
    enviarError(400, "El campo 'led' debe ser true o false");
    return;
  }
  ledEncendido = entrada["led"].as<bool>();
  digitalWrite(PIN_LED, ledEncendido ? HIGH : LOW);
  JsonDocument doc;
  doc["nodo"] = NODO;
  doc["led"] = ledEncendido;
  enviarJson(200, doc);
}

void handleNoEncontrado() {
  enviarError(404, "Ruta no encontrada: " + server.uri());
}

// =============================================================
//  Muestreo
// =============================================================
void tomarLectura() {
  float t = leerTemperatura();
  float h = leerHumedad();
  if (isnan(t) || isnan(h)) {
    Serial.println("Lectura del DHT22 fallida, se omite");
    return;
  }
  t = redondear1(t);
  h = redondear1(h);
  int luz = leerLuzPct();

  // historial en RAM para /api/historial
  if (numLecturas == TAM_HISTORIAL) {
    for (int i = 1; i < TAM_HISTORIAL; i++) historial[i - 1] = historial[i];
    numLecturas--;
  }
  historial[numLecturas] = {millis() / 1000, t, h, luz};
  numLecturas++;

  // cola persistente para la nube
  encolarLectura(t, h, luz);
}

// =============================================================
//  WiFi
// =============================================================
void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando a WiFi");
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Conectado. IP de ");
    Serial.print(NODO);
    Serial.print(": ");
    Serial.println(WiFi.localIP());
  } else {
    // A diferencia del Reto 2 NO reiniciamos: el nodo sigue midiendo
    // y encolando; se reconecta solo cuando vuelva la red.
    Serial.println("Sin WiFi por ahora. Se seguira intentando.");
  }
}

// =============================================================
//  setup / loop
// =============================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
#if !SIMULADO
  dht.begin();
#endif
  randomSeed(esp_random());

  // Flash: cola de lecturas
  if (!LittleFS.begin(true)) Serial.println("Error montando LittleFS");
  // Si se fue la luz justo al compactar, recupera la cola
  if (!LittleFS.exists(ARCHIVO_COLA) && LittleFS.exists(ARCHIVO_TMP)) {
    LittleFS.rename(ARCHIVO_TMP, ARCHIVO_COLA);
  }

  // Memoria no volatil: contadores de secuencia
  prefs.begin("telemetria", false);
  seqActual = prefs.getUInt("seq", 0);
  ultimoSeqEnviado = prefs.getUInt("enviado", 0);
  Serial.printf("Cola recuperada: seq generado=%lu, confirmado=%lu, pendientes=%d\n",
                (unsigned long)seqActual, (unsigned long)ultimoSeqEnviado, contarPendientes());

  conectarWiFi();
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");   // hora UTC; se sincroniza sola al haber red

  const char* encabezados[] = {"X-API-Key"};
  server.collectHeaders(encabezados, 1);

  server.on("/api", HTTP_GET, handleIndice);
  server.on("/api/estado", HTTP_GET, handleEstado);
  server.on("/api/sensores", HTTP_GET, handleSensores);
  server.on("/api/sensores/temperatura", HTTP_GET, handleTemperatura);
  server.on("/api/historial", HTTP_GET, handleHistorial);
  server.on("/api/nube", HTTP_GET, handleNube);
  server.on("/api/led", HTTP_POST, handleLed);
  server.onNotFound(handleNoEncontrado);
  server.begin();
  Serial.println("API lista en el puerto 80");

  ultimoMuestreo = millis();
}

void loop() {
  server.handleClient();

  if (millis() - ultimoMuestreo >= INTERVALO_MS) {
    ultimoMuestreo = millis();
    tomarLectura();
    enviarPendientes();
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
  }
}
