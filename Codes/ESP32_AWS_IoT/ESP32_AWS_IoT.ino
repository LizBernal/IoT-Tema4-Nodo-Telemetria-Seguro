// ============================================================================
//  Práctica de Laboratorio: ESP32 a AWS IoT Core con MQTT sobre mTLS
//  Asignatura: Internet de las Cosas (ITIC - ITSOEH)
//  Elaborado por: Prof. Saúl Isaí Soto Ortiz
// ----------------------------------------------------------------------------
//  Qué hace este programa:
//    1. Conecta la ESP32 al Wi-Fi.                                       
//    2. Sincroniza el reloj por NTP (sin hora correcta NO hay TLS posible).
//    3. Abre una conexión MQTT cifrada con autenticación mutua (mTLS)
//       contra AWS IoT Core, puerto 8883, usando certificados X.509.
//    4. Publica telemetría en JSON cada 10 segundos en el topic:
//         esp32/<NOMBRE_DEL_THING>/telemetria
//    5. Se suscribe al topic de comandos:
//         esp32/<NOMBRE_DEL_THING>/comandos
//       y enciende/apaga el LED integrado (GPIO 2) al recibir "ON" / "OFF".
//
//  Archivos compañeros (deben estar en la MISMA carpeta que este sketch):
//    credenciales.h  -> tu red Wi-Fi, el endpoint de AWS y el nombre del Thing
//    certificados.h  -> la CA raíz, el certificado del dispositivo y su clave
//
//  *** REGLA DE SEGURIDAD DEL LABORATORIO ***
//  La clave privada es la IDENTIDAD de tu dispositivo: quien la tenga puede
//  hacerse pasar por tu ESP32. NUNCA la subas a un repositorio público ni la
//  compartas por mensajería. Este repositorio solo trae PLANTILLAS vacías.
// ============================================================================

#include <WiFi.h>             // Conexión Wi-Fi de la ESP32
#include <WiFiClientSecure.h> // Cliente TCP con TLS (cifrado + certificados)
#include <PubSubClient.h>     // Cliente MQTT (instalar desde el Gestor de Librerías)
#include <time.h>             // Reloj del sistema y sincronización NTP

#include "credenciales.h"     // WIFI_SSID, WIFI_PASSWORD, AWS_ENDPOINT, THING_NAME
#include "certificados.h"     // AWS_CA_RAIZ, AWS_CERT_DISPOSITIVO, AWS_CLAVE_PRIVADA

// ---------------------------------------------------------------------------
//  Constantes del programa
// ---------------------------------------------------------------------------
const int  PIN_LED            = 2;     // LED integrado de la placa (GPIO 2)
const int  PUERTO_MQTTS       = 8883;  // Puerto MQTT seguro de AWS IoT Core
const long GMT_DESPLAZAMIENTO = 0;     // TLS trabaja en UTC: desplazamiento 0
const int  PERIODO_TELEMETRIA = 10000; // Publicar cada 10 s
const int  ESPERA_RECONEXION  = 5000;  // Reintentar conexión cada 5 s

// Los topics se construyen con el nombre del Thing: cada equipo trabaja
// SOLO en su propio espacio de topics, y la política de AWS lo obliga.
char topicTelemetria[80];
char topicComandos[80];

// Objetos de red: primero el canal seguro (TLS) y encima el cliente MQTT.
WiFiClientSecure canalSeguro;
PubSubClient     clienteMQTT(canalSeguro);

// Estado del programa
bool          ledEncendido   = false;
unsigned long contador       = 0;   // Número de mensajes publicados
unsigned long ultimoEnvio    = 0;   // millis() del último envío
unsigned long ultimoIntento  = 0;   // millis() del último intento de conexión

// ---------------------------------------------------------------------------
//  Sincronizar el reloj por NTP.
//  ¿Por qué es OBLIGATORIO? Los certificados X.509 tienen ventana de validez
//  (fecha de emisión y de caducidad). Si el reloj de la ESP32 marca 1970,
//  el certificado de AWS "todavía no es válido" y el handshake TLS muere.
//  Esta función SÍ reintenta (máx. 3 rondas), a diferencia de copiar y pegar
//  un "reintentando..." que en realidad no reintenta nada.
// ---------------------------------------------------------------------------
bool sincronizarHora() {
  for (int ronda = 1; ronda <= 3; ronda++) {
    // Offset 0 (UTC): la validación de certificados se hace contra la hora
    // universal; la zona horaria local solo afectaría cómo se IMPRIME la hora.
    configTime(GMT_DESPLAZAMIENTO, 0, "pool.ntp.org", "time.google.com");
    Serial.print("Sincronizando reloj por NTP (intento ");
    Serial.print(ronda);
    Serial.print(") ");

    // Esperar hasta que el reloj supere una fecha razonable (nov 2023).
    // Antes de sincronizar, time() devuelve segundos desde 1970: casi 0.
    time_t ahora = time(nullptr);
    int esperas = 0;
    while (ahora < 1700000000 && esperas < 20) {  // 20 x 500 ms = 10 s por ronda
      delay(500);
      Serial.print(".");
      ahora = time(nullptr);
      esperas++;
    }

    if (ahora >= 1700000000) {
      Serial.println("\nReloj sincronizado: ");
      Serial.println(ctime(&ahora));  // Muestra la fecha/hora resultante
      return true;
    }
    Serial.println("\nSin respuesta NTP en esta ronda.");
  }
  Serial.println("[ERROR] No se pudo sincronizar el reloj. Sin hora no hay TLS:");
  Serial.println("        revisa que la red tenga salida a Internet (puerto UDP 123).");
  return false;
}

// ---------------------------------------------------------------------------
//  Callback de comandos: se ejecuta SOLO cuando llega un mensaje al topic
//  de comandos. El payload llega como arreglo de bytes SIN fin de cadena,
//  por eso se copia byte a byte y se agrega '\0' al final.
// ---------------------------------------------------------------------------
void alRecibirComando(char* topic, byte* payload, unsigned int longitud) {
  char mensaje[32];
  unsigned int n = min(longitud, (unsigned int)(sizeof(mensaje) - 1));
  for (unsigned int i = 0; i < n; i++) mensaje[i] = (char)payload[i];
  mensaje[n] = '\0';

  Serial.print("Comando recibido en ");
  Serial.print(topic);
  Serial.print(": \"");
  Serial.print(mensaje);
  Serial.println("\"");

  if (strcmp(mensaje, "ON") == 0) {
    ledEncendido = true;
    digitalWrite(PIN_LED, HIGH);
    Serial.println("-> LED ENCENDIDO");
  } else if (strcmp(mensaje, "OFF") == 0) {
    ledEncendido = false;
    digitalWrite(PIN_LED, LOW);
    Serial.println("-> LED APAGADO");
  } else {
    Serial.println("-> Comando no reconocido (se esperaba ON u OFF). Se ignora.");
  }
}

// ---------------------------------------------------------------------------
//  Intentar la conexión MQTT sobre mTLS (un intento; el loop decide cuándo
//  reintentar, para no bloquear el programa en un while infinito).
// ---------------------------------------------------------------------------
bool conectarAWS() {
  // Cargar las tres piezas de la identidad ANTES de conectar:
  canalSeguro.setCACert(AWS_CA_RAIZ);               // ¿En quién confío? (Amazon)
  canalSeguro.setCertificate(AWS_CERT_DISPOSITIVO); // ¿Quién soy? (mi certificado)
  canalSeguro.setPrivateKey(AWS_CLAVE_PRIVADA);     // Lo pruebo con mi clave

  clienteMQTT.setServer(AWS_ENDPOINT, PUERTO_MQTTS);
  clienteMQTT.setBufferSize(512);   // El handshake mTLS no cabe en los 256 B por defecto
  clienteMQTT.setKeepAlive(60);     // Latido cada 60 s para que AWS no cierre la sesión
  clienteMQTT.setCallback(alRecibirComando);

  Serial.print("Conectando a AWS IoT Core como \"");
  Serial.print(THING_NAME);
  Serial.print("\" ... ");

  // El Client ID ES el nombre del Thing: la política de mínimos privilegios
  // de esta práctica solo permite conectar con ese identificador.
  if (clienteMQTT.connect(THING_NAME)) {
    Serial.println("¡Conexión mTLS establecida!");
    clienteMQTT.subscribe(topicComandos);
    Serial.print("Suscrito a comandos en: ");
    Serial.println(topicComandos);
    return true;
  }

  // Diagnóstico: código de estado de PubSubClient + detalle del error TLS.
  Serial.print("falló. rc=");
  Serial.print(clienteMQTT.state());
   char detalle[128] = {0};
  int codigoTLS = canalSeguro.lastError(detalle, sizeof(detalle));
  if (codigoTLS != 0) {
    Serial.print(" | Error TLS: ");
    Serial.println(detalle);
  } else {
    Serial.println();
  }
  Serial.println("  Guía rápida: rc=-2 = no se abrió el canal seguro (certificados,");
  Serial.println("  hora o endpoint); rc=5 = AWS rechazó la identidad (política o");
  Serial.println("  certificado inactivo); rc=2 = Client ID no permitido por la política.");
  return false;
}

// ---------------------------------------------------------------------------
//  Publicar una lectura de telemetría en JSON.
//  Sin sensores externos: se usa el sensor INTERNO de temperatura del chip
//  (valor aproximado), la intensidad Wi-Fi (RSSI), la memoria libre y el
//  estado del LED. En el Reto 1 se sustituye por un DHT22 real.
// ---------------------------------------------------------------------------
void publicarTelemetria() {
  char payload[256];
  snprintf(payload, sizeof(payload),
           "{\"dispositivo\":\"%s\",\"temperatura_c\":%.1f,\"rssi_dbm\":%d,"
           "\"heap_libre\":%u,\"led\":%s,\"contador\":%lu}",
           THING_NAME,
           temperatureRead(),              // Sensor interno del ESP32 (°C aprox.)
           WiFi.RSSI(),                    // Intensidad de la señal Wi-Fi (dBm)
           (unsigned int)ESP.getFreeHeap(),// Memoria RAM libre (bytes)
           ledEncendido ? "true" : "false",
           (unsigned long)(contador + 1));

  if (clienteMQTT.publish(topicTelemetria, payload)) {
    contador++;
    Serial.print("Telemetría #");
    Serial.print(contador);
    Serial.print(" -> ");
    Serial.println(payload);
  } else {
    Serial.println("[ERROR] No se pudo publicar (¿payload mayor que el búfer de 512 B?).");
  }
}

// ---------------------------------------------------------------------------
//  setup(): se ejecuta una sola vez al encender o reiniciar la placa.
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);

  // Construir los topics propios a partir del nombre del Thing.
  snprintf(topicTelemetria, sizeof(topicTelemetria), "esp32/%s/telemetria", THING_NAME);
  snprintf(topicComandos,   sizeof(topicComandos),   "esp32/%s/comandos",   THING_NAME);

  // 1) Wi-Fi ------------------------------------------------------------
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando al Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("\nWi-Fi conectado. IP local: ");
  Serial.println(WiFi.localIP());

  // 2) Reloj ------------------------------------------------------------
  sincronizarHora();   // Si falla, la conexión TLS fallará con rc=-2: ya sabes por qué.

  // 3) AWS --------------------------------------------------------------
  conectarAWS();
}

// ---------------------------------------------------------------------------
//  loop(): se repite para siempre. Nada de delays largos aquí dentro:
//  mientras loop() no corre, nadie atiende los mensajes que llegan.
// ---------------------------------------------------------------------------
void loop() {
  // Si el Wi-Fi se cayó, hay que recuperarlo antes que MQTT.
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi perdido. Reconectando...");
    WiFi.reconnect();
    delay(1000);
    return;
  }

  // Reconexión NO bloqueante: un intento cada 5 s, sin congelar el programa.
  if (!clienteMQTT.connected()) {
    if (millis() - ultimoIntento >= ESPERA_RECONEXION) {
      ultimoIntento = millis();
      conectarAWS();
    }
    return;
  }

  clienteMQTT.loop();  // Atiende el latido (keep-alive) y los comandos entrantes

  // Telemetría periódica, temporizada con millis() (nunca con delay()).
  if (millis() - ultimoEnvio >= PERIODO_TELEMETRIA) {
    ultimoEnvio = millis();
    publicarTelemetria();
  }
}
