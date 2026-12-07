// ============================================================================
//  certificados.h  —  PLANTILLA: pega aquí TUS tres archivos de AWS.
// ----------------------------------------------------------------------------
//  Al crear el Thing, AWS te dejó descargar tres archivos. Pega el contenido
//  COMPLETO de cada uno entre las marcas BEGIN/END que le corresponden:
//
//    AWS_CA_RAIZ          <- AmazonRootCA1.pem        (la autoridad de Amazon)
//    AWS_CERT_DISPOSITIVO <- *-certificate.pem.crt    (tu certificado público)
//    AWS_CLAVE_PRIVADA    <- *-private.pem.key        (tu clave: ¡SECRETA!)
//
//  *** ADVERTENCIA ***
//  La clave privada es la identidad de tu dispositivo. Si la subes a un
//  repositorio público, queda comprometida para siempre: cualquiera podrá
//  conectarse a AWS haciéndose pasar por tu ESP32 y el certificado deberá
//  desactivarse y regenerarse. Este archivo, YA RELLENO, no se comparte:
//  está en la lista de .gitignore del repositorio a propósito.
// ============================================================================
#pragma once

// --- 1. Autoridad certificadora raíz de Amazon (AmazonRootCA1.pem) ----------
static const char AWS_CA_RAIZ[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF
ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6
b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL
MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv
b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj
ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM
9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw
IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6
VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L
93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm
jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC
AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA
A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI
U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs
N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv
o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU
5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy
rqXRfboQnoZsG4q5WTP468SQvvG5
-----END CERTIFICATE-----
)EOF";

// --- 2. Certificado del dispositivo (xxxx-certificate.pem.crt) --------------
static const char AWS_CERT_DISPOSITIVO[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDWTCCAkGgAwIBAgIURR9WCIT0UPhMHwYRV71a1fbIhhEwDQYJKoZIhvcNAQEL
BQAwTTFLMEkGA1UECwxCQW1hem9uIFdlYiBTZXJ2aWNlcyBPPUFtYXpvbi5jb20g
SW5jLiBMPVNlYXR0bGUgU1Q9V2FzaGluZ3RvbiBDPVVTMB4XDTI2MTIwNDE5NTMz
MloXDTQ5MTIzMTIzNTk1OVowHjEcMBoGA1UEAwwTQVdTIElvVCBDZXJ0aWZpY2F0
ZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAO1jhArpcx50/XcWT9tk
fRo/h1nU5sdHjIbMceVm8mq/IDZFGVFeL6TJFB8DMUBGP0Mxe3bgLmqgbQbWOaU/
DvgW9ePX5BE5Hh29kHPmKJ4yz8qYL6YRfGxpCjUqPwM+U2tDLCiK4KWSAXdl72tU
wAmsq0iPlylDfe8R1EOEv6TyVVW6DL3LRhBhZT27i6XXQNYTo4Bm8mrlUITsJuGw
LufSoCuA3KcXaSpHACWY7fgjJliU1KYsxbmkULDyl0eTzhMvA7vH94c86xXZewGr
85upps3SARcI2DECUXN4TXcRPgGp2MrNGw/+rFI1nOxI2iTTre96/x87Z6xch7my
xPMCAwEAAaNgMF4wHwYDVR0jBBgwFoAUTHNDNql3Yjue//PnekkucZIjheswHQYD
VR0OBBYEFO31zbsKcw6UOQnYv/7MnCu3MBp9MAwGA1UdEwEB/wQCMAAwDgYDVR0P
AQH/BAQDAgeAMA0GCSqGSIb3DQEBCwUAA4IBAQCXJ134GuTPpaJc453pMlCuN0cK
pEjFZQTmEyXDFcw3tsfdJ7gKgBe9HagJudLFQROtJMEBVq/R2YaHhxjEotV6q5uL
2vMMqClUQX6U8INI18nCzPyKx5ScQ5Cx8BxiDsefVrh7GJNUb2Nihn5J0xmK3a5n
7dMdLhpeUf31P60rifU8qcAEaEIBnSYkR4ojShc6siuygbrUH6qP7ndVwHvMxPfK
ccCsKdJ06J7ldEsCtY4gU1IKn6JRuBwR8KwkVvrk0PjFoTRlh/1TwGeamu93DXxa
PxLIFccITKnHHAeO/nyeUQGltrUB0EdVZQea/xzc7RS4S0gEA9MJ1qMgQgf3
-----END CERTIFICATE-----
)EOF";

// --- 3. Clave privada del dispositivo (xxxx-private.pem.key) -----------------
static const char AWS_CLAVE_PRIVADA[] = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
MIIEpQIBAAKCAQEA7WOECulzHnT9dxZP22R9Gj+HWdTmx0eMhsxx5Wbyar8gNkUZ
UV4vpMkUHwMxQEY/QzF7duAuaqBtBtY5pT8O+Bb149fkETkeHb2Qc+YonjLPypgv
phF8bGkKNSo/Az5Ta0MsKIrgpZIBd2Xva1TACayrSI+XKUN97xHUQ4S/pPJVVboM
vctGEGFlPbuLpddA1hOjgGbyauVQhOwm4bAu59KgK4DcpxdpKkcAJZjt+CMmWJTU
pizFuaRQsPKXR5POEy8Du8f3hzzrFdl7Aavzm6mmzdIBFwjYMQJRc3hNdxE+AanY
ys0bD/6sUjWc7EjaJNOt73r/HztnrFyHubLE8wIDAQABAoIBAQCa1NKVr2gHUHTV
THcveF5kVVU5kTQofBE7BnOvFTM9zoT7AJyfxpe6mfAGvjVMX8T5VXfatCNyJkqW
L/mPPw7LX2ZngjNdzGxJJ4/lGBQcArYmxJYncbY+m1AuFuzcd7U++6P8mYAmXZGZ
R6Id1jwe00EwZX9JSZ0E5hMVKqs4sBiVCzKx89wT/cptySm5BfP3n0HPc4fl+Wde
wFi0hYaqfRXcde+7x4b88/Ge23RC164CWwsAP3X7pkI1g5xp/KkrrpmpWaWPz7xS
I56phvvDTiJ8ON3GlEHz6HJdAlgOis0VbnV966V8aj303uqBUcBrM7plL5jrvOpf
cwf6k/HJAoGBAP87HEF75hFXFNtbmFMBhaGGvzw9eNpLfIA14nk/GD4+YQ95PZpn
zVJpVvbFHyNDPiofs6MJ778GewvMHQa2NnzIpEG3OH78NkUydwtU9j6yz4rnapsc
O6fZzZuTDx0naILnxaMU1eJwyTzLTYsjAPyMDkLCT8c9SCByupSd+wvdAoGBAO4a
pEN/bEy8ERI+WMQSHgDNK1idNM3nZ4k2W9tNVSlcFcsp6YrV7eVB9YyPqy0riXlh
VD8VdYThq51aU94FIawO+IQs92YKUIJ1QMkDAeo+9N5+G/kMi/cjgBxDC6n9joNj
2K5yZZ0zbR6DVnyLeoi+rLjwLUWZ9qS0j30s1a8PAoGBAJqANcKONd8ZT87Zy4Oz
0CjPYMQekiHSwDL8a3Pp9cr4B9lOEzR80ZWpnrMS8J5v/hmRxzRSt4ZzbdjeXlPJ
yYIQEx6UwuZb1p5cxiNd8xJRO8FiBO6QUKxy9DvQ8b08Nc/IbaMi4baJf8gFaZNo
RRibz6Yp6hE5z4eU6807NNUhAoGAQKEwpzWmMun1hEsyEv6L8FHAi0wYsi82tlLv
+gXysMhTDhNxVgMdkNYnjaDNqPQhW7YkhP8RKCGNUKfdDe28pxRlNpNyD9uK4O5s
yGMtmOS/2MjIVQCn2UxkkMdOGjU+AsIOZcOde18jJl4mEqZVe1quTYC7+SGChlCQ
hjyuP9cCgYEA8xE2Ah2BW/Mh95nWj0OYxGmJoSuBtFaMZ/UYYwJaxUiMj3lDnq61
Js8DV4L8rsesogXlAsWnhEal1MuSZh91tmM0Zn0IB/svsEkK9piilUB/vCywDBqI
iJiS0DZ/W2oejboKLjOn5bFuLECQKCSrLVkfoq3CsyH96clhtxaM8To=
-----END RSA PRIVATE KEY-----

)EOF";
