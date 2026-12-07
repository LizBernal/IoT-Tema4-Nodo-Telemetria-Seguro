#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>

// --- CONFIGURACIÓN DE RED WI-FI ---
const char* SSID_WIFI = "TU_NOMBRE_DE_RED";
const char* PASS_WIFI = "TU_CONTRASEÑA";

// --- CONFIGURACIÓN DE PINES (SOLO 2 LEDS) ---
const int PIN_LED_ESTADO = 2;  // LED Azul/Verde en placa o protoboard (Sistema Activo)
const int PIN_LED_ALARMA = 4;  // LED Rojo (Actuador de Alarma)

// --- MEMORIA NO VOLÁTIL (NVS) Y SERVIDOR WEB ---
Preferences preferences;
WebServer server(80);

// --- VARIABLES GLOBALES DE SIMULACIÓN Y ALARMA ---
float temp_simulada = 25.0;     // Valor inicial simulado de temperatura (°C)
float temp_max = 30.0;          // Umbral límite configurable (°C)
const float HISTERESIS = 2.0;   // Margen de histéresis (apaga a temp_max - HISTERESIS)
bool alarma_activa = false;

// --- ESTRUCTURA PARA REGISTRO DE EVENTOS ---
struct EventoAlarma {
  String mensaje;
  float valor_medido;
  unsigned long uptime_s;
};

const int MAX_EVENTOS = 10;
EventoAlarma historialEventos[MAX_EVENTOS];
int totalEventos = 0;

// --- FUNCIÓN DE EVALUACIÓN DE ALARMA CON HISTÉRESIS ---
void evaluarAlarma() {
  unsigned long uptime = millis() / 1000;

  // Condición de encendido (Supera el umbral)
  if (!alarma_activa && temp_simulada >= temp_max) {
    alarma_activa = true;
    digitalWrite(PIN_LED_ALARMA, HIGH);
    
    Serial.println("\n[🚨 ALERTA] ¡Umbral de temperatura superado!");
    Serial.printf("   - Temp. Actual: %.1f °C | Umbral: %.1f °C\n", temp_simulada, temp_max);
    Serial.println("   - Acción: LED de Alarma (GPIO 4) ENCENDIDO.");

    // Registrar en el historial de eventos
    if (totalEventos < MAX_EVENTOS) {
      historialEventos[totalEventos] = {"TEMP_MAX_EXCEDIDA", temp_simulada, uptime};
      totalEventos++;
    }
  } 
  // Condición de apagado con HISTÉRESIS (Baja del umbral menos el margen)
  else if (alarma_activa && temp_simulada < (temp_max - HISTERESIS)) {
    alarma_activa = false;
    digitalWrite(PIN_LED_ALARMA, LOW);
    
    Serial.println("\n[✅ NORMALIZACIÓN] Temperatura volvió a rango seguro (Histéresis).");
    Serial.printf("   - Temp. Actual: %.1f °C | Punto de Apagado: %.1f °C\n", temp_simulada, temp_max - HISTERESIS);
    Serial.println("   - Acción: LED de Alarma (GPIO 4) APAGADO.");

    if (totalEventos < MAX_EVENTOS) {
      historialEventos[totalEventos] = {"TEMP_NORMALIZADA", temp_simulada, uptime};
      totalEventos++;
    }
  }
}

// --- ENDPOINTS DE LA API REST ---

// GET /api/sensores
void handleGetSensores() {
  JsonDocument doc;
  doc["temperatura_simulada_c"] = temp_simulada;
  doc["umbral_temp_max_c"] = temp_max;
  doc["led_estado_gpio2"] = digitalRead(PIN_LED_ESTADO) == HIGH;
  doc["led_alarma_gpio4"] = digitalRead(PIN_LED_ALARMA) == HIGH;
  doc["alarma_activa"] = alarma_activa;
  doc["uptime_s"] = millis() / 1000;

  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

// GET /api/umbrales
void handleGetUmbrales() {
  JsonDocument doc;
  doc["temp_max"] = temp_max;
  doc["histeresis"] = HISTERESIS;
  doc["punto_apagado"] = temp_max - HISTERESIS;
  doc["persistente_nvs"] = true;

  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

// POST /api/umbrales (Guarda en NVS)
void handlePostUmbrales() {
  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"error\":\"Cuerpo JSON vacio\"}");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server.arg("plain"));
  if (err) {
    server.send(400, "application/json", "{\"error\":\"JSON invalido\"}");
    return;
  }

  if (doc.containsKey("temp_max")) {
    temp_max = doc["temp_max"];
    
    // Guardar en Memoria No Volátil (NVS)
    preferences.begin("alarmas", false);
    preferences.putFloat("temp_max", temp_max);
    preferences.end();

    Serial.printf("\n[💾 NVS UPDATE] Nuevo umbral temp_max guardado en Flash: %.1f °C\n", temp_max);

    evaluarAlarma(); // Reevaluar la alarma con el nuevo umbral

    server.send(200, "application/json", "{\"mensaje\":\"Umbral actualizado y guardado en NVS\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"Campo temp_max requerido\"}");
  }
}

// POST /api/simular (Simula lecturas del sensor)
void handlePostSimular() {
  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"error\":\"Cuerpo JSON vacio\"}");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server.arg("plain"));
  if (err) {
    server.send(400, "application/json", "{\"error\":\"JSON invalido\"}");
    return;
  }

  if (doc.containsKey("temperatura")) {
    temp_simulada = doc["temperatura"];
    Serial.printf("\n[🌡️ SIMULACIÓN] Nueva temperatura recibida por API: %.1f °C\n", temp_simulada);
    
    evaluarAlarma(); // Evaluar alarma con la nueva temperatura

    server.send(200, "application/json", "{\"mensaje\":\"Temperatura simulada actualizada\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"Campo temperatura requerido\"}");
  }
}

// GET /api/eventos
void handleGetEventos() {
  JsonDocument doc;
  JsonArray arrayEventos = doc.to<JsonArray>();

  for (int i = 0; i < totalEventos; i++) {
    JsonObject obj = arrayEventos.add<JsonObject>();
    obj["evento"] = historialEventos[i].mensaje;
    obj["valor_medido"] = historialEventos[i].valor_medido;
    obj["uptime_s"] = historialEventos[i].uptime_s;
  }

  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

// ROUTE NOT FOUND (404)
void handleNotFound() {
  server.send(404, "application/json", "{\"error\":\"Ruta no encontrada\"}");
}

// --- SETUP Y LOOP PRINCIPAL ---
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=============================================");
  Serial.println("   ESP32 API REST - RETO 1 (MODO SIMULACIÓN)");
  Serial.println("=============================================");

  // Configurar Pines
  pinMode(PIN_LED_ESTADO, OUTPUT);
  pinMode(PIN_LED_ALARMA, OUTPUT);
  digitalWrite(PIN_LED_ESTADO, HIGH); // Encender LED de estado (GPIO 2)
  digitalWrite(PIN_LED_ALARMA, LOW);  // LED Alarma apagado por defecto (GPIO 4)

  // Cargar Umbrales guardados en Memoria Flash NVS
  preferences.begin("alarmas", true); // Modo lectura
  temp_max = preferences.getFloat("temp_max", 30.0); // Valor por defecto: 30.0 °C
  preferences.end();

  Serial.println("[💾 NVS] Umbrales cargados de memoria no volátil:");
  Serial.printf("   - Umbral temp_max: %.1f °C\n", temp_max);
  Serial.printf("   - Histéresis: %.1f °C (Apaga a %.1f °C)\n", HISTERESIS, temp_max - HISTERESIS);

  // Conexión a la red Wi-Fi
  Serial.printf("[📶 WIFI] Conectando a %s...", SSID_WIFI);
  WiFi.begin(SSID_WIFI, PASS_WIFI);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" ¡CONECTADO!");
  Serial.print("   - Dirección IP asignada: http://");
  Serial.println(WiFi.localIP());

  // Registrar Rutas del Servidor HTTP
  server.on("/api/sensores", HTTP_GET, handleGetSensores);
  server.on("/api/umbrales", HTTP_GET, handleGetUmbrales);
  server.on("/api/umbrales", HTTP_POST, handlePostUmbrales);
  server.on("/api/simular", HTTP_POST, handlePostSimular);
  server.on("/api/eventos", HTTP_GET, handleGetEventos);
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("[🚀 SERVIDOR] Servidor REST listo para recibir solicitudes.");
  Serial.println("=============================================\n");
}

void loop() {
  server.handleClient(); // Procesar peticiones HTTP
}
