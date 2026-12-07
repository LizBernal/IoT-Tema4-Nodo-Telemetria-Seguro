# Nodo de telemetría seguro: CoAP, API REST y AWS IoT Core

**Internet de las Cosas · Tema 4 · Ingeniería en TIC · ITSOEH**
Docente: Mtro. Saúl Isaí Soto Ortiz
Equipo: Abraham Calva · Luis Fernando Gonzaga López · Dilan Emir Ángeles Martínez · Lizbeth de Jesús Bernal Franco · Gustavo López Paz
7.º semestre, grupo B

Este repositorio reúne la solución de los tres laboratorios del Tema 4, desarrollados como **la evolución de un mismo nodo ESP32**. La capa de sensores se mantiene en las tres fases; lo que cambia es cómo salen los datos del dispositivo.

| Fase | Mecanismo | Carpeta | Estado |
|---|---|---|---|
| 1 | Telemetría ligera con **CoAP** (UDP, red local) | [`fase1-coap/`](fase1-coap/) | 🚧 En progreso |
| 2 | **API REST** generada por el ESP32 (HTTP + JSON + API key) | [`fase2-api-rest/`](fase2-api-rest/) | ✅ Retos 2 y 3 · 🚧 Reto 1 |
| 3 | Telemetría segura en **AWS IoT Core** (MQTT + mTLS) | [`fase3-aws-iot/`](fase3-aws-iot/) | ✅ Conexión y comandos (P3) · 🚧 Retos |

---

## Índice

1. [Introducción](#1-introducción)
2. [Archivos](#2-archivos)
3. [Materiales](#3-materiales)
4. [Marco teórico](#4-marco-teórico)
5. [Esquema de funcionamiento](#5-esquema-de-funcionamiento)
6. [Configuración del entorno](#6-configuración-del-entorno)
7. [Código explicado por secciones](#7-código-explicado-por-secciones)
8. [Procedimiento de pruebas con evidencias](#8-procedimiento-de-pruebas-con-evidencias)
9. [Solución de problemas frecuentes](#9-solución-de-problemas-frecuentes)
10. [Preguntas de análisis](#10-preguntas-de-análisis)
11. [Trabajos de mejora](#11-trabajos-de-mejora)
12. [Conclusiones](#12-conclusiones)
13. [Referencias](#13-referencias)

---

## 1. Introducción

El escenario es el monitoreo ambiental de un espacio (laboratorio, aula o invernadero): varios nodos ESP32 miden **temperatura, humedad y luz**, y un **LED** representa un actuador que se puede encender a distancia. Los datos deben poder consultarse en la red local, concentrarse desde varios nodos, conservarse cuando falla la conexión y llegar a la nube de forma autenticada.

Cada fase resuelve una parte del problema y deja una carencia que motiva la siguiente:

- **Fase 1 (CoAP):** transmite con muy pocos recursos, pero sin seguridad y con un protocolo que necesita un cliente especial.
- **Fase 2 (API REST):** cualquier navegador o script puede consumir los datos; se agrega una API key, una red de tres nodos con tablero y envío a la nube con búfer local. Pero la API key es un secreto compartido que viaja en texto claro.
- **Fase 3 (AWS IoT Core):** cada nodo tiene su propio certificado X.509 y la comunicación va cifrada con autenticación mutua (mTLS).

> **Nota sobre los sensores:** en la Fase 2 las lecturas son **simuladas** porque el equipo no contaba con un DHT22 por nodo. El firmware conserva el código real y cambia de modo con `#define SIMULADO 1` / `0`; la API lo indica en cada respuesta con `"simulado": true`. En la Fase 3, `temperatura_c` viene del sensor interno del chip del ESP32.

## 2. Archivos

```
IoT-Tema4-Nodo-Telemetria-Seguro/
├── README.md                          ← este documento
├── .gitignore                         ← evita subir contraseñas, llaves y certificados
├── docs/
│   ├── diagrama-bloques.png           ← arquitectura general
│   └── evidencias/                    ← capturas de las pruebas (f1-, f2-, f3-)
├── fase1-coap/                        ← servidor CoAP en el ESP32
├── fase2-api-rest/
│   ├── firmware-nodos/
│   │   ├── Nodo1/Nodo1.ino            ← API REST + API key (mismo código,
│   │   ├── Nodo2/Nodo2.ino               solo cambia el nombre del nodo)
│   │   └── Nodo3/Nodo3.ino
│   ├── reto1-alarma/                  ← alarma con umbrales persistentes
│   ├── reto2-tablero/
│   │   └── dashboard_nodos.py         ← tablero de 3 nodos en paralelo + CSV
│   └── reto3-nube/
│       ├── Reto3_Nube/Reto3_Nube.ino  ← API + cola en flash + envío a ThingSpeak
│       └── verificar_nube.py          ← comprueba orden, duplicados y pérdidas
└── fase3-aws-iot/
    ├── ESP32_AWS_IoT/ESP32_AWS_IoT.ino ← MQTT sobre TLS con certificados X.509
    ├── politica_aws_iot.json          ← política de mínimos privilegios
    └── cliente_aws.py                 ← cliente Python (paho-mqtt)
```

> ⚠️ `credenciales.h` y `certificados.h` de la Fase 3 **no se suben**: contienen la contraseña del WiFi, el endpoint y la llave privada del dispositivo. El `.gitignore` los excluye.

## 3. Materiales

| Cantidad | Material | Uso |
|---|---|---|
| 3 | ESP32 DevKit (WiFi 2.4 GHz) | Un nodo por placa |
| 3 | Cable USB de datos | Programación y alimentación |
| 1 | Protoboard | Montaje del LED |
| 1 | LED rojo + resistencia limitadora | Actuador controlado desde la nube (Fase 3) |
| 3 | DHT22 + resistencia de 10 kΩ _(opcional)_ | Temperatura y humedad reales (`SIMULADO 0`) |
| 3 | LDR + resistencia de 10 kΩ _(opcional)_ | Nivel de luz real |
| 1 | Computadora con Arduino IDE 2.x y Python 3 | Firmware, tablero y clientes |
| 1 | Red WiFi de 2.4 GHz con Internet | Nodos y computadora en la misma red |
| 1 | Cuenta gratuita de ThingSpeak | Reto 3 de la Fase 2 |
| 1 | Cuenta de AWS con IoT Core | Fase 3 |

**Librerías:** ArduinoJson 7.x (Benoit Blanchon), PubSubClient (Nick O'Leary), DHT sensor library de Adafruit (solo con sensores reales). En Python: `requests` y `paho-mqtt`.

## 4. Marco teórico

**CoAP** (RFC 7252) es un protocolo REST para dispositivos limitados que viaja sobre **UDP** (puerto 5683). Su encabezado fijo ocupa 4 bytes, no requiere establecer conexión y, con la opción **Observe** (RFC 7641), un cliente puede suscribirse a un recurso y recibir notificaciones cuando cambia.

**HTTP/REST** (RFC 9110) organiza los datos como recursos identificados por URL, manipulados con métodos estándar (GET para leer, POST para actuar) y con **códigos de estado** que indican el resultado sin leer el cuerpo (200, 400, 401, 404, 503). Viaja sobre TCP, por lo que la entrega es confiable, pero cada petición lleva encabezados en texto que pesan más que los de CoAP.

**API key:** una clave que el cliente envía en un encabezado (`X-API-Key`). Es un control de acceso simple, pero es un **secreto compartido**: todos los clientes usan la misma clave y, sobre HTTP, viaja sin cifrar.

**Store-and-forward:** el nodo guarda cada lectura localmente antes de enviarla y solo la borra cuando el servidor confirma la recepción. Si se pierde la conexión, las lecturas se acumulan y se reenvían en orden al volver la red.

**MQTT con mTLS:** MQTT es un protocolo de publicación/suscripción con un broker central. En AWS IoT Core se usa sobre TLS (puerto 8883) con **autenticación mutua**: el dispositivo verifica al servidor con la CA raíz de Amazon y el servidor verifica al dispositivo con un certificado X.509 único. Una **política de mínimos privilegios** limita qué puede hacer cada certificado.

**NTP:** TLS comprueba que los certificados estén dentro de su periodo de validez, así que el nodo necesita la hora real antes de conectarse. Sin ella, el certificado del servidor parece inválido y la conexión falla.

## 5. Esquema de funcionamiento

![Diagrama de bloques](docs/diagrama-bloques.png)

El mismo nodo (izquierda) entrega sus lecturas por tres caminos:

```
                          ┌── Fase 1: CoAP / UDP :5683 ──────► Cliente CoAP (red local)
                          │
 ESP32 + sensores ────────┼── Fase 2: HTTP / TCP :80 ────────► Navegador · curl · dashboard_nodos.py
 (misma capa de           │        └─ HTTPS :443 (cola) ─────► ThingSpeak ─► verificar_nube.py
  percepción)             │
                          └── Fase 3: MQTT / TLS :8883 ──────► AWS IoT Core ─► MQTT test client · cliente_aws.py
```

**Fase 2 en detalle:**

```
 ESP32 (Nodo1..3)                          Computadora
 ┌──────────────────────┐   HTTP GET + X-API-Key   ┌─────────────────────┐
 │ lecturas simuladas   │ ◄──────────────────────── │ dashboard_nodos.py  │
 │ WebServer :80 (JSON) │ ────────────────────────► │ tabla + CSV         │
 └──────────┬───────────┘      200 / 401 / 503      └─────────────────────┘
            │ cada 20 s
            ▼
 /cola.csv (flash) ── HTTPS bulk_update ──► ThingSpeak
            ▲                 │
            └── se borra solo tras {"success": true}
```

**Fase 3 en detalle:**

```
 ESP32_Mesa_05                                   AWS IoT Core
 ┌───────────────────────┐  publish (cada 10 s)  ┌──────────────────────────────┐
 │ NTP → mTLS (X.509)    │ ────────────────────► │ esp32/ESP32_Mesa_05/telemetria│
 │ PubSubClient :8883    │ ◄──────────────────── │ esp32/ESP32_Mesa_05/comandos │
 │ LED (ON / OFF)        │   subscribe           │ Política: solo sus topics    │
 └───────────────────────┘                       └──────────────────────────────┘
```

## 6. Configuración del entorno

### Arduino IDE (todas las fases)

1. Instalar el soporte para placas **esp32** de Espressif (Gestor de placas) y seleccionar **ESP32 Dev Module**.
2. Instalar las librerías de la sección 3 según la fase.
3. Cargar el sketch y abrir el Monitor Serie a **115200** baudios.

> ⚠️ No subas a GitHub tu contraseña real de WiFi ni tus llaves de ThingSpeak o AWS. En este repositorio todas las credenciales están como texto de ejemplo.

### Fase 2

En cada sketch:

```cpp
const char* WIFI_SSID = "TU_RED_WIFI";      // red de 2.4 GHz
const char* WIFI_PASS = "TU_PASSWORD";
const char* API_KEY   = "itsoeh-iot-2026";  // la misma en nodos y tablero
```

En `dashboard_nodos.py`, escribir en `NODOS` la IP que muestra el Monitor Serie de cada placa. Instalar `pip install requests`.

**ThingSpeak (Reto 3):** crear un canal con Field 1 Temperatura, Field 2 Humedad, Field 3 Luz y Field 4 Seq; copiar el Channel ID y la Write API Key en `Reto3_Nube.ino`, y el Channel ID y la Read API Key en `verificar_nube.py`.

### Fase 3: AWS IoT Core

1. **Blindaje de costos:** *Zero spend budget* en AWS Budgets, alertas del nivel gratuito y una sola región (`us-east-1`).
2. **Thing:** Manage → Things → *Create single thing* con el nombre `ESP32_Mesa_05`, sin shadow.
3. **Certificado:** *Auto-generate a new certificate* y adjuntar la política `Politica_ESP32_Lab` (contenido de `politica_aws_iot.json`).
4. **Descargar** el certificado (`*-certificate.pem.crt`), la llave privada (`*-private.pem.key`, solo se entrega una vez) y `AmazonRootCA1.pem`. Verificar que el certificado esté **Active**.
5. **Endpoint:** Settings → *Device data endpoint* (`xxxx-ats.iot.us-east-1.amazonaws.com`).
6. Pegar WiFi, endpoint y `THING_NAME` en `credenciales.h`, y los tres certificados en `certificados.h`, dentro de la carpeta del sketch.
7. Para el cliente Python: `pip install paho-mqtt` y editar endpoint, Thing y rutas de los certificados en `cliente_aws.py`.

## 7. Código explicado por secciones

### 7.1 Endpoints de la API (Fase 2)

| Método | Ruta | Respuesta |
|---|---|---|
| GET | `/api` | Índice público (única ruta sin API key) |
| GET | `/api/estado` | IP, RSSI, heap libre, uptime |
| GET | `/api/sensores` | `temperatura_c`, `humedad_pct`, `luz_pct`, `led`, `simulado`, `uptime_s` |
| GET | `/api/sensores/temperatura` | Solo temperatura |
| GET | `/api/historial` | Últimas 10 lecturas |
| POST | `/api/led` | Body `{"led": true\|false}` |
| GET | `/api/nube` | Estado de la cola y del envío a la nube (solo `Reto3_Nube`) |

Ejemplo de respuesta de `/api/sensores` (cuerpo de 111 bytes):

```json
{"nodo":"Nodo1","temperatura_c":23,"humedad_pct":46.2,"luz_pct":66,"led":false,"simulado":true,"uptime_s":1234}
```

### 7.2 Autenticación con API key

```cpp
bool autorizado() {
  if (server.header("X-API-Key") == API_KEY) return true;
  enviarError(401, "API key invalida o ausente");
  return false;
}

// en setup(), ANTES de server.begin():
const char* encabezados[] = {"X-API-Key"};
server.collectHeaders(encabezados, 1);
```

Cada handler protegido empieza con `if (!autorizado()) return;`. La llamada a `collectHeaders()` es obligatoria: `WebServer` descarta los encabezados personalizados por defecto, y sin ella `server.header()` siempre devuelve vacío y todo responde 401.

### 7.3 Modo simulado

```cpp
#define SIMULADO 1        // 1 = simulado, 0 = DHT22 + LDR reales
#if !SIMULADO
#include <DHT.h>          // la librería solo se necesita con sensores reales
#endif
```

Los valores simulados cambian poco a poco dentro de rangos realistas (18–32 °C, 30–70 %, 5–95 % de luz), así que las gráficas se ven naturales.

### 7.4 Bucle sin bloqueo

```cpp
void loop() {
  server.handleClient();                        // se atiende siempre
  if (millis() - ultimoMuestreo >= INTERVALO_MS) {
    ultimoMuestreo = millis();
    guardarLectura();
  }
}
```

Se usa `millis()` en lugar de `delay()`; con un `delay(10000)` la API dejaría de responder durante 10 segundos. La Fase 3 usa el mismo patrón para publicar cada 10 s y reintentar la conexión cada 5 s.

### 7.5 Tablero de tres nodos (Reto 2)

```python
with ThreadPoolExecutor(max_workers=len(NODOS)) as pool:
    return list(pool.map(lambda par: consultar_nodo(*par), NODOS.items()))
```

Las tres consultas se lanzan a la vez. `consultar_nodo()` **siempre devuelve una fila**, aunque el nodo esté apagado: convierte cada caso en un estado (`OK`, `OFFLINE (timeout)`, `API KEY RECHAZADA`, `FALLA SENSOR`) y mide la latencia. Cada ciclo se agrega al archivo `lecturas_nodos.csv`.

### 7.6 Cola local y envío sin duplicados (Reto 3)

1. Cada 20 s se genera una lectura con un número de secuencia `seq` (guardado en `Preferences`) y la hora NTP, y se agrega a `/cola.csv` en LittleFS.
2. Si hay WiFi, se envían hasta 50 pendientes en un solo POST a `bulk_update` de ThingSpeak, cada una con su `created_at` original.
3. Solo si la respuesta es `{"success": true}`:

```cpp
ultimoSeqEnviado = ultimoDelLote;
prefs.putUInt("enviado", ultimoSeqEnviado);  // 1. guardar la confirmación
compactarCola();                             // 2. después borrar de la cola
```

Como la confirmación se guarda antes de borrar, si el nodo se reinicia a la mitad, al arrancar omite todo lo que tenga `seq <= ultimoSeqEnviado` y no envía nada repetido.

### 7.7 Conexión mTLS a AWS IoT Core (Fase 3)

Fragmento simplificado:

```cpp
clienteSeguro.setCACert(AWS_CA_RAIZ);               // verificar a AWS
clienteSeguro.setCertificate(AWS_CERT_DISPOSITIVO); // identidad del nodo
clienteSeguro.setPrivateKey(AWS_CLAVE_PRIVADA);
clienteMQTT.setServer(AWS_ENDPOINT, 8883);
clienteMQTT.connect(THING_NAME);                    // Client ID = nombre del Thing
```

- **`sincronizarHora()`:** obtiene la hora UTC por NTP antes de conectar (requisito de TLS).
- **`conectarAWS()`:** carga las tres credenciales, usa el puerto 8883, búfer MQTT de 512 bytes, keep-alive de 60 s y se suscribe a `esp32/ESP32_Mesa_05/comandos`.
- **`alRecibirComando()`:** enciende o apaga el LED del GPIO 2 si recibe exactamente `ON` u `OFF`.
- **`publicarTelemetria()`:** publica cada 10 s en `esp32/ESP32_Mesa_05/telemetria`:

```json
{"dispositivo":"ESP32_Mesa_05","temperatura_c":53.3,"rssi_dbm":-35,"heap_libre":179272,"led":false,"contador":42}
```

**Política de mínimos privilegios.** Todas sus reglas usan `${iot:Connection.Thing.ThingName}`, que AWS reemplaza por el nombre del Thing del certificado conectado:

| Regla | Acción | Recurso permitido |
|---|---|---|
| ConectarSoloConSuNombre | `iot:Connect` | Client ID = nombre del Thing |
| PublicarSoloSuTelemetria | `iot:Publish` | `esp32/<Thing>/telemetria` |
| SuscribirseSoloASusComandos | `iot:Subscribe` | `esp32/<Thing>/comandos` |
| RecibirSoloSusComandos | `iot:Receive` | `esp32/<Thing>/comandos` |

Se necesitan **dos adjuntos**: la política al certificado y el certificado al Thing.

## 8. Procedimiento de pruebas con evidencias

### Fase 1: CoAP

_[Pendiente: arranque del servidor CoAP, GET desde el cliente, notificaciones con Observe y retos]_

### Fase 2: API REST

**Prueba 1. Arranque del nodo.** Cargar el sketch y abrir el Monitor Serie; debe mostrarse la IP y un comando de prueba.

![Monitor Serie Nodo1](docs/evidencias/f2-monitor-serie-nodo1.png)

**Prueba 2. Petición sin API key.** Desde el navegador, `http://IP/api/sensores` debe responder **401**, porque el navegador no envía el encabezado.

![401 sin API key](docs/evidencias/f2-navegador-401-sin-api-key.png)

**Prueba 3. Petición con API key.** Debe responder **200** con las lecturas:

```bash
curl -i -H "X-API-Key: itsoeh-iot-2026" http://192.168.100.30/api/sensores
```

_[Pendiente: captura de curl con respuesta 200]_

### Reto 2: Tablero de tres nodos

**Prueba 4. Nodos en línea y fuera de línea.** Con `python dashboard_nodos.py`, cada nodo encendido aparece como `OK (simulado)` con su latencia; los apagados, como `OFFLINE (timeout)`, sin detener el tablero.

![Monitor Serie Nodo2](docs/evidencias/f2-monitor-serie-nodo2.png)

| Nodo1 en línea (65 ms) | Nodo2 en línea (69 ms) |
|---|---|
| ![Tablero Nodo1](docs/evidencias/f2-reto2-tablero-nodo1.png) | ![Tablero Nodo2](docs/evidencias/f2-reto2-tablero-nodo2.png) |

_[Pendiente: captura con los 3 nodos en línea y el CSV abierto]_

### Reto 3: Telemetría con búfer fuera de línea

**Prueba 5. Envío normal.** Cada 20 s el Monitor Serie confirma el envío y la cola queda vacía.

![Envíos confirmados](docs/evidencias/f2-reto3-envios-confirmados.png)

**Prueba 6. Desconexión.** Apagar el router unos minutos (las lecturas pendientes aumentan), reiniciar la placa sin red (la cola se recupera de la flash) y volver a encender el router (todas se envían en un solo lote).

_[Pendiente: capturas de la prueba de desconexión y de la gráfica de ThingSpeak]_

**Prueba 7. Verificación en la nube.** `python verificar_nube.py` revisa el campo `seq` del canal:

![Verificación en la nube](docs/evidencias/f2-reto3-verificacion-nube.png)

Resultado: 11 lecturas (seq 1 a 11), **en orden, sin duplicados y sin pérdidas**.

### Fase 3: AWS IoT Core

| # | Prueba | Resultado esperado | Estado |
|---|---|---|---|
| P1 | Arranque con el Monitor Serie a 115200 | WiFi, NTP y conexión mTLS establecida | _[Pendiente: captura]_ |
| P2 | MQTT test client suscrito a `esp32/ESP32_Mesa_05/telemetria` | Un JSON cada ~10 s | _[Pendiente: captura]_ |
| P3 | Publicar `ON` / `OFF` en `esp32/ESP32_Mesa_05/comandos` | El LED responde y el Monitor Serie registra el comando | ✅ Comprobada |
| P4 | `python cliente_aws.py` | Telemetría y comandos; la ESP32 se desconecta mientras corre | _[Pendiente: captura]_ |
| P5 | Client ID `Invasor` y publicar en el topic de otro equipo | Ambos rechazados por la política | _[Pendiente: captura]_ |

**Prueba P3. Comandos desde la nube.** El nodo recibe `OFF` en `esp32/ESP32_Mesa_05/comandos` y apaga el LED. La telemetría refleja el cambio: de `"led":true` (mensajes 36 a 41) pasa a `"led":false` (mensajes 42 y 43). El `contador` avanza sin saltos, así que no se perdió ningún mensaje en ese tramo.

![Comandos en el Monitor Serie](docs/evidencias/f3-p3-comandos-monitor-serie.png)

![LED encendido desde AWS](docs/evidencias/f3-p3-led-encendido.png)

**Por qué P4 desconecta a la ESP32:** AWS IoT Core admite **una sola sesión por Client ID**; como `cliente_aws.py` usa el mismo nombre de Thing, el broker cierra la sesión de la placa. **Por qué P5 se rechaza:** el Client ID `Invasor` no cumple la regla *ConectarSoloConSuNombre*, y publicar en el topic de otro equipo viola *PublicarSoloSuTelemetria*.

**Retos de la Fase 3:** DHT22 real (GPIO 15), regla de IoT con alerta y Device Shadow. _[Pendiente]_

## 9. Solución de problemas frecuentes

| Problema | Causa | Solución |
|---|---|---|
| `DHT.h: No such file or directory` | Falta la librería del sensor | Usar `SIMULADO 1` o instalar *DHT sensor library* de Adafruit con sus dependencias |
| Error con `JsonDocument` al compilar | ArduinoJson 6 instalada | Actualizar a ArduinoJson **7.x** |
| El Monitor Serie se queda en `Conectando a WiFi.....` | Red de 5 GHz, contraseña mal escrita (O/0) o señal débil | Usar una red de **2.4 GHz** y revisar SSID y contraseña |
| El tablero muestra todos los nodos `OFFLINE` | IP equivocada: se puso 192.168.1.x y el router usa 192.168.100.x | Copiar la IP exacta del Monitor Serie; puede cambiar al reiniciar (DHCP) |
| La laptop no ve a las placas | Está en otra red, o la red tiene aislamiento de clientes | Conectar todo a la misma red; usar un hotspot si la red escolar aísla equipos |
| El navegador muestra 401 | El navegador no puede enviar `X-API-Key` | Es lo esperado; usar `curl -H` o el tablero |
| Todo responde 401, incluso con la clave | Falta `server.collectHeaders()` | Llamarlo en `setup()` antes de `server.begin()` |
| En PowerShell `curl -H` falla | `curl` es un alias de `Invoke-WebRequest` | Escribir `curl.exe` |
| `Aun no hay hora NTP: lectura no encolada` | El nodo no se ha conectado a Internet desde que encendió | Esperar la primera conexión; después los cortes sí se guardan |
| `[NUBE] Fallo el envio (HTTP 401/400)` | Write API Key o Channel ID incorrectos | Revisar `TS_WRITE_KEY` y `TS_CHANNEL_ID` |
| `rc=-2` al conectar a AWS | No se estableció el canal seguro | Revisar en orden: hora (NTP), endpoint y certificados |
| `rc=5` | Identidad rechazada | Certificado **Active** y con la política y el Thing adjuntos |
| `rc=2` | Client ID no permitido | `THING_NAME` idéntico al nombre del Thing, letra por letra |
| La ESP32 se desconecta al abrir `cliente_aws.py` | Mismo Client ID en ambos | Comportamiento esperado (P4) |
| El LED no responde al comando | Topic incorrecto o comillas en el mensaje | Publicar `ON` en texto plano en `esp32/ESP32_Mesa_05/comandos` |
| `No such file` al compilar la Fase 3 | `credenciales.h` o `certificados.h` fuera de la carpeta del sketch | Poner los tres archivos en la misma carpeta |

## 10. Preguntas de análisis

1. **¿Por qué el nodo responde 503 cuando falla el sensor, en lugar de enviar el último valor conocido?**
   Porque un dato inventado o viejo es indistinguible de uno real para el cliente; el 503 le dice explícitamente que el servicio está temporalmente sin datos y le permite decidir qué hacer.

2. **¿Por qué el tablero consulta los nodos en paralelo?**
   Porque si las consultas fueran en secuencia, un nodo apagado haría esperar su tiempo límite (3 s) a todos los demás en cada ciclo.

3. **¿Qué pasaría si el nodo borrara la lectura de la cola antes de recibir la confirmación de la nube?**
   Si el envío fallara, esa lectura se perdería para siempre. Por eso primero se confirma y después se borra.

4. **¿Qué ventaja da enviar la hora original (`created_at`) en lugar de dejar que la nube ponga la hora de llegada?**
   Que cada lectura conserva el momento en que realmente se midió. Si la nube usara la hora de llegada, todas las lecturas acumuladas durante una desconexión aparecerían con la misma hora al reconectar: la gráfica mostraría un hueco seguido de un pico, y no se podría saber qué pasó durante el corte. Con la hora original la serie queda continua y fiel a lo ocurrido.

5. **¿Por qué una API key compartida no es suficiente para un despliegue real?**
   Porque es limitada e insegura. Es insegura porque una sola clave abre todos los nodos y, al viajar sin cifrar por HTTP, cualquiera en la red puede capturarla. Es limitada porque no identifica qué dispositivo envió cada dato, todos los clientes tienen los mismos permisos y, si se filtra, hay que cambiarla y recompilar el firmware de todas las placas. En un despliegue real se necesita cifrado (TLS) y una identidad propia y revocable por dispositivo, como los certificados X.509 de AWS IoT Core.

6. **¿Cuándo convendría usar CoAP en lugar de la API REST?**
   Cuando hay muchos dispositivos con recursos muy limitados, sobre todo con batería o en redes de baja potencia, y los datos no salen de un entorno controlado. CoAP usa UDP sin conexión y un encabezado de 4 bytes, así que gasta menos energía y ancho de banda por mensaje, y con Observe el cliente recibe cambios sin consultar constantemente. La API REST conviene cuando importa más la compatibilidad: consultar el nodo desde un navegador, un script o cualquier aplicación sin un cliente especial.

## 11. Trabajos de mejora

- **IP estable:** reservar la IP de cada nodo en el router o usar mDNS (`nodo1.local`), para no reconfigurar el tablero cada vez que cambia la IP.
- **API key distinta por nodo**, guardada en `Preferences` en lugar de escrita en el código, para poder cambiarla sin recompilar.
- **Validar el certificado de ThingSpeak** con su CA raíz en lugar de `setInsecure()`.
- **Límite de tamaño de la cola**, descartando las lecturas más antiguas para no llenar la flash en desconexiones muy largas.
- **Estadísticas del tablero:** calcular promedio, mínimo y máximo de la latencia a partir del CSV y graficarlas.
- **QoS 1 para comandos en la Fase 3:** con QoS 0 un `OFF` perdido no se reenvía; QoS 1 garantiza al menos una entrega.
- **Identidad separada para la aplicación:** darle a `cliente_aws.py` su propio certificado y Client ID para que no desconecte a la ESP32.
- **Llevar el búfer local a la Fase 3**, para que tampoco se pierdan lecturas cuando falla la conexión con AWS IoT Core.

## 12. Conclusiones

### Conclusión general

Los tres laboratorios demostraron que es viable integrar en un mismo nodo IoT protocolos ligeros, una API propia y telemetría segura en la nube, siempre que cada mecanismo se use para lo que mejor hace. La capa de percepción se escribió una sola vez y se reutilizó en todas las fases; lo único que cambió fue la forma de entregar los datos, lo que confirma la ventaja de separar la medición de la comunicación. La Fase 2 mostró que una API REST en el ESP32 respondió en la red local en menos de 70 ms en las pruebas y que, con un búfer en flash y números de secuencia, la nube recibió todas las lecturas en orden y sin duplicados. También dejó claro su límite: una API key compartida que viaja en texto claro no protege un despliegue real. La Fase 3 resolvió esa carencia con certificados por dispositivo y una política de mínimos privilegios, y el nodo recibió comandos desde la nube de forma autenticada. Por eso la propuesta del equipo es combinar los mecanismos: CoAP o HTTP para el diagnóstico en sitio y MQTT con autenticación mutua para la telemetría que sale a Internet, conservando el búfer local en todas las fases.

### Reflexiones de los integrantes

**Abraham Calva.** Antes de esta práctica veía la nube y la seguridad como algo que se agrega al final; trabajar el mismo nodo en tres fases me hizo ver que la forma de comunicar los datos se decide desde el diseño. Lo que más me enseñó fueron los errores: el tablero marcaba todos los nodos fuera de línea y el problema no estaba en el código, sino en que el router había asignado otra subred; y el 401 del navegador, que al principio parecía una falla, resultó ser la prueba de que la autenticación funcionaba. Con el Reto 3 entendí que la fiabilidad no depende solo de la red, sino del orden en que el nodo confirma y borra cada lectura. Considero viable integrar los tres mecanismos en un solo nodo, porque el ESP32 tuvo recursos suficientes para servir la API, guardar la cola en flash y enviar a la nube al mismo tiempo; lo que no considero viable es dejar la API key como única protección si los datos van a salir de la red local.

**Luis Fernando Gonzaga López.** Esta práctica me ayudó a entender que no existe un protocolo mejor en general, sino uno adecuado para cada situación. Al comparar los mecanismos, la diferencia de tamaño es clara: una respuesta de nuestra API pesa 111 bytes de datos más los encabezados HTTP, mientras que CoAP solo agrega 4 bytes de encabezado. En un nodo conectado a la corriente esa diferencia casi no importa, pero en uno con batería que transmite todo el día define cuánto dura. A cambio, HTTP permitió consultar los nodos desde el navegador, curl y un script de Python sin instalar nada especial, lo que facilitó construir el tablero. Por eso creo que integrar ambos en un mismo nodo es viable y útil: el protocolo ligero para transmitir con frecuencia y la API para configurar y diagnosticar.

**Dilan Emir Ángeles Martínez.** Mi reflexión se centra en la seguridad. En las primeras fases el nodo funcionaba bien, pero cualquiera conectado a la misma red podía leer los datos o encender el LED, y la API key solo lo resolvió en parte: es una sola clave para todos los nodos y viaja sin cifrar, así que basta con capturar una petición para tener acceso completo. La autenticación mutua con certificados X.509 corrige justamente esas carencias, porque cada dispositivo tiene su propia identidad y puede revocarse sin afectar a los demás. Considero viable llevar esta seguridad a un ESP32, aunque implica un costo en memoria y en la negociación TLS inicial, y obliga a cuidar dónde se guardan los certificados. La lección es que la seguridad debe planearse desde el inicio del proyecto y no agregarse al final.

**Lizbeth de Jesús Bernal Franco.** Lo que más me dejó esta práctica fue entender que un sistema IoT no solo tiene que medir bien, sino también garantizar que los datos lleguen completos y en orden. Una lectura perdida o duplicada puede llevar a una decisión equivocada, por ejemplo activar una alarma que no debía o no activarla cuando sí. El mecanismo del Reto 3 me pareció muy claro: cada lectura lleva un número de secuencia y una hora, y solo se borra del nodo cuando la nube confirma que la recibió; así, aunque se vaya el internet o se reinicie la placa, no se pierde ni se repite nada. En la Fase 3 vi que el campo `contador` cumple un papel parecido, porque permite detectar si falta algún mensaje cuando se publica con QoS 0. Creo que integrar estas fases es viable, pero solo si la fiabilidad se diseña desde el principio y no se da por hecho que la red siempre va a funcionar.

**Gustavo López Paz.** Mi reflexión es sobre lo que implica llevar un nodo a la nube en la práctica, más allá del código. AWS IoT Core resolvió la seguridad, pero también trajo responsabilidades nuevas: configurar un presupuesto de gasto cero para evitar cobros, trabajar en una sola región, cuidar que la llave privada nunca se comparta y entender reglas del servicio como que solo puede haber una sesión por Client ID, que es la razón por la que la placa se desconecta al abrir el cliente de Python. También me pareció importante que la política se escriba una sola vez y funcione para cualquier dispositivo, porque usa el nombre del Thing como variable; eso hace que el sistema pueda crecer sin reescribir permisos. Considero viable integrar los tres mecanismos en un solo nodo, siempre que el equipo entienda que la nube no solo es un lugar donde llegan los datos, sino un servicio que también hay que administrar.

## 13. Referencias

[1] Z. Shelby, K. Hartke y C. Bormann, "The Constrained Application Protocol (CoAP)," IETF, RFC 7252, jun. 2014. Disponible: https://www.rfc-editor.org/rfc/rfc7252

[2] K. Hartke, "Observing Resources in the Constrained Application Protocol (CoAP)," IETF, RFC 7641, sep. 2015. Disponible: https://www.rfc-editor.org/rfc/rfc7641

[3] R. Fielding, M. Nottingham y J. Reschke, "HTTP Semantics," IETF, RFC 9110, jun. 2022. Disponible: https://www.rfc-editor.org/rfc/rfc9110

[4] A. Banks y R. Gupta, Eds., "MQTT Version 3.1.1," OASIS Standard, oct. 2014. Disponible: https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/mqtt-v3.1.1.html

[5] Amazon Web Services, "AWS IoT Core Developer Guide." Disponible: https://docs.aws.amazon.com/iot/latest/developerguide/

[6] MathWorks, "Bulk-Write JSON Data," ThingSpeak Documentation. Disponible: https://www.mathworks.com/help/thingspeak/bulkwritejsondata.html

[7] S. I. Soto Ortiz, "API_ESP32: API REST en ESP32 (Tema 4.3)," GitHub. Disponible: https://github.com/ssoto123/API_ESP32

[8] S. I. Soto Ortiz, "Práctica de Laboratorio: ESP32 a AWS IoT Core con MQTT sobre mTLS," GitHub. Disponible: https://github.com/ssoto123/Practica-de-Laboratorio-ESP32-AWS-IoT-Core-con-mTLS

[9] Espressif Systems, "Arduino-ESP32 Documentation." Disponible: https://docs.espressif.com/projects/arduino-esp32/

[10] B. Blanchon, "ArduinoJson Documentation." Disponible: https://arduinojson.org/
