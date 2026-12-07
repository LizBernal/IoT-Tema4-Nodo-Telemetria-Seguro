// =====================================================
//  API REST ESP32 protegida con API key  -  Nodo2
//  Reto 2 (Dashboard de tres nodos)
//  Practica Tema 4.3 - Internet de las Cosas - ITSOEH
// =====================================================
//  Librerias (Gestor de librerias del Arduino IDE):
//    - "DHT sensor library" de Adafruit: SOLO si SIMULADO = 0
//    - "ArduinoJson" de Benoit Blanchon, version 7.x
// =====================================================

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// ---------------- CONFIGURACION (cambia esto) ----------------
const char* WIFI_SSID = "Estudiantes";
const char* WIFI_PASS = "SomosLobos";
const char* NODO      = "Nodo2";            // nombre de ESTE nodo
const char* API_KEY   = "itsoeh-iot-2026";     // igual en los 3 nodos y en el dashboard

// 1 = lecturas SIMULADAS (temperatura, humedad y luz): no necesita
//     sensores ni la libreria DHT. La API lo avisa con "simulado": true.
// 0 = lecturas reales con DHT22 + LDR (requiere la libreria DHT de Adafruit)
#define SIMULADO 1

#if !SIMULADO
#include <DHT.h>
#endif

// ---------------- PINES (ajusta a tu cableado) ---------------
#define PIN_DHT   4        // DATA del DHT22
#define TIPO_DHT  DHT22
#define PIN_LDR   34       // usa un pin ADC1 (32-39): ADC2 no funciona con WiFi
#define PIN_LED   2        // LED integrado en la mayoria de placas

// ---------------- HISTORIAL ----------------------------------
const unsigned long INTERVALO_MS = 10000;      // una lectura cada 10 s
const int TAM_HISTORIAL = 10;                  // ultimas 10 lecturas

WebServer server(80);
#if !SIMULADO
DHT dht(PIN_DHT, TIPO_DHT);
#endif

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

// =============================================================
//  Utilidades
// =============================================================
float redondear1(float x) { return roundf(x * 10.0f) / 10.0f; }

// Valores simulados: cambian poco a poco para que parezcan reales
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
  int crudo = analogRead(PIN_LDR);             // 0..4095
  return map(crudo, 0, 4095, 0, 100);          // si sale al reves, usa map(crudo, 0, 4095, 100, 0)
}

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

// Revisa el encabezado X-API-Key. Si no coincide responde 401.
bool autorizado() {
  if (server.header("X-API-Key") == API_KEY) return true;
  enviarError(401, "API key invalida o ausente");
  return false;
}

// =============================================================
//  Handlers (uno por endpoint)
// =============================================================

// GET /api  -> indice publico (no pide API key)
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
  e.add("POST /api/led   {\"led\": true|false}");
  enviarJson(200, doc);
}

// GET /api/estado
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

// GET /api/sensores
void handleSensores() {
  if (!autorizado()) return;
  float t = leerTemperatura();
  float h = leerHumedad();
  if (isnan(t) || isnan(h)) {                  // no inventamos datos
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

// GET /api/sensores/temperatura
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

// GET /api/historial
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

// POST /api/led   cuerpo: {"led": true}  o  {"led": false}
void handleLed() {
  if (!autorizado()) return;
  if (!server.hasArg("plain") || server.arg("plain").length() == 0) {
    enviarError(400, "Falta el cuerpo JSON");
    return;
  }
  JsonDocument entrada;
  DeserializationError err = deserializeJson(entrada, server.arg("plain"));
  if (err) {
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

// Cualquier otra ruta
void handleNoEncontrado() {
  enviarError(404, "Ruta no encontrada: " + server.uri());
}

// =============================================================
//  Historial y WiFi
// =============================================================
void guardarLectura() {
  float t = leerTemperatura();
  float h = leerHumedad();
  if (isnan(t) || isnan(h)) return;            // lectura mala: no se guarda

  if (numLecturas == TAM_HISTORIAL) {          // lleno: recorre a la izquierda
    for (int i = 1; i < TAM_HISTORIAL; i++) historial[i - 1] = historial[i];
    numLecturas--;
  }
  historial[numLecturas].t_s = millis() / 1000;
  historial[numLecturas].temp = redondear1(t);
  historial[numLecturas].hum = redondear1(h);
  historial[numLecturas].luz = leerLuzPct();
  numLecturas++;
}

void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando a WiFi");
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);                                // aqui si vale delay: el server aun no arranca
    Serial.print(".");
    if (millis() - inicio > 20000) {           // 20 s sin conectar: reinicia
      Serial.println("\nNo se pudo conectar. Reiniciando...");
      ESP.restart();
    }
  }
  Serial.println();
  Serial.print("Conectado. IP de ");
  Serial.print(NODO);
  Serial.print(": ");
  Serial.println(WiFi.localIP());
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

  conectarWiFi();

  // IMPORTANTE: sin esto WebServer descarta X-API-Key y todo da 401
  const char* encabezados[] = {"X-API-Key"};
  server.collectHeaders(encabezados, 1);

  // Tabla de rutas: lo que no se registra aqui no existe para el cliente
  server.on("/api", HTTP_GET, handleIndice);
  server.on("/api/estado", HTTP_GET, handleEstado);
  server.on("/api/sensores", HTTP_GET, handleSensores);
  server.on("/api/sensores/temperatura", HTTP_GET, handleTemperatura);
  server.on("/api/historial", HTTP_GET, handleHistorial);
  server.on("/api/led", HTTP_POST, handleLed);
  server.onNotFound(handleNoEncontrado);

  server.begin();
  Serial.println("API lista en el puerto 80");
  Serial.print("Prueba: curl -H \"X-API-Key: ");
  Serial.print(API_KEY);
  Serial.print("\" http://");
  Serial.print(WiFi.localIP());
  Serial.println("/api/sensores");

  guardarLectura();                            // primera lectura del historial
  ultimoMuestreo = millis();
}

void loop() {
  server.handleClient();                       // atender peticiones SIEMPRE

  if (millis() - ultimoMuestreo >= INTERVALO_MS) {   // sin delay()
    ultimoMuestreo = millis();
    guardarLectura();
    if (WiFi.status() != WL_CONNECTED) {       // si se cae el WiFi, reintenta
      Serial.println("WiFi perdido, reconectando...");
      WiFi.reconnect();
    }
  }
}
