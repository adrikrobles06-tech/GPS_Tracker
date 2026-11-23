/*
  GPS Tracker con ESP32 + Neo 6M -> ThingSpeak + pantalla OLED
  -----------------------------------------------------------------
  Lee latitud/longitud por Serial2 y cada cierto tiempo las manda
  por WiFi a un canal de ThingSpeak. Además muestra la latitud y la
  altitud en una pantalla OLED SSD1306 (I2C).

  Conexiones:
    Neo 6M TX  -> ESP32 GPIO16 (RX2)
    Neo 6M RX  -> ESP32 GPIO17 (TX2)   [opcional, casi no se usa]
    Neo 6M VCC -> 5V regulados (tu regulador desde la batería de 9V)
    Neo 6M GND -> GND común con el ESP32
    ESP32 5V/VIN -> mismos 5V regulados
    ESP32 GND    -> GND común

    OLED VCC -> ESP32 3.3V
    OLED GND -> GND común
    OLED SDA -> ESP32 GPIO21
    OLED SCL -> ESP32 GPIO22

  Antes de subir el código:
    1) Crea una cuenta gratis en https://thingspeak.com
    2) Crea un "Channel" nuevo y activa Field1 = Latitude,
       Field2 = Longitude
    3) En "Channel Settings" marca la casilla "Show Location"
       eligiendo Field1 y Field2 como latitud/longitud
    4) En la pestaña "API Keys" copia el "Write API Key" y pégalo
       abajo en WRITE_API_KEY
    5) Llena también el nombre y contraseña de tu red WiFi
    6) Para ver el mapa: entra a tu canal en thingspeak.com
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- WiFi ----------
const char* WIFI_SSID     = "Totalplay-2.4G-8148";
const char* WIFI_PASSWORD = "ApRWWWcukHdQve9t";

// ---------- ThingSpeak ----------
const char* WRITE_API_KEY = "BH51MR8EH4COK22G";

// ThingSpeak (cuenta gratis) solo acepta una actualización cada
// 15 segundos como mínimo, por eso el intervalo de abajo.
const unsigned long ENVIO_INTERVALO_MS = 16000;

// ---------- GPS ----------
HardwareSerial gpsSerial(2);   // Serial2 del ESP32 (pines 16=RX2, 17=TX2)
TinyGPSPlus gps;

// ---------- OLED ----------
#define ANCHO_OLED   128
#define ALTO_OLED    64
#define OLED_RESET   -1      // sin pin de reset
#define OLED_ADDR    0x3C    // si no enciende, prueba 0x3D

Adafruit_SSD1306 display(ANCHO_OLED, ALTO_OLED, &Wire, OLED_RESET);

const unsigned long OLED_INTERVALO_MS = 1000;   // refresca la pantalla cada 1 s
unsigned long ultimoOLED = 0;
bool oledOK = false;

unsigned long ultimoEnvio = 0;

void setup() {
  Serial.begin(115200);                        // monitor serial para depurar
  gpsSerial.begin(9600, SERIAL_8N1, 16, 17);    // RX2=16, TX2=17

  // Inicia la pantalla OLED (I2C: SDA=21, SCL=22)
  Wire.begin(21, 22);
  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    oledOK = true;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Iniciando...");
    display.display();
  } else {
    Serial.println("No se encontro la pantalla OLED, revisa las conexiones");
  }

  conectarWiFi();
}

void loop() {
  // Alimenta el parser del GPS con cada byte disponible
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }

  // Si WiFi se cae en algún momento, intenta reconectar
  if (WiFi.status() != WL_CONNECTED) {
    conectarWiFi();
  }

  // Manda la ubicación cada ENVIO_INTERVALO_MS, solo si ya hay fix válido
  if (gps.location.isValid() && millis() - ultimoEnvio >= ENVIO_INTERVALO_MS) {
    ultimoEnvio = millis();
    enviarUbicacion();
  }

  // Actualiza la pantalla OLED cada OLED_INTERVALO_MS
  if (oledOK && millis() - ultimoOLED >= OLED_INTERVALO_MS) {
    ultimoOLED = millis();
    actualizarPantalla();
  }
}

void conectarWiFi() {
  Serial.print("Conectando a WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi conectado, IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nNo se pudo conectar a WiFi, se reintentará más adelante");
  }
}

void enviarUbicacion() {
  if (WiFi.status() != WL_CONNECTED) return;

  float lat = gps.location.lat();
  float lon = gps.location.lng();

  // Petición HTTP simple que ThingSpeak entiende directamente
  String url = "http://api.thingspeak.com/update?api_key=" + String(WRITE_API_KEY) +
               "&field1=" + String(lat, 6) +
               "&field2=" + String(lon, 6);

  HTTPClient http;
  http.begin(url);
  int codigo = http.GET();

  Serial.print("Enviado -> lat: ");
  Serial.print(lat, 6);
  Serial.print(" lon: ");
  Serial.print(lon, 6);
  Serial.print(" | respuesta ThingSpeak: ");
  Serial.println(codigo);

  http.end();
}

void actualizarPantalla() {
  display.clearDisplay();

  if (gps.location.isValid()) {
    // Latitud
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Latitud:");
    display.setTextSize(2);
    display.setCursor(0, 12);
    display.println(gps.location.lat(), 5);

    // ----- Longitud -----
    display.setTextSize(1);
    display.setCursor(0, 36);                    // Más abajo en la pantalla
    display.println("Longitud:");
    display.setTextSize(2);
    display.setCursor(0, 48);
    display.print(gps.location.lng(), 5);        // Longitud con 5 decimales
  } else {
    // Todavía no hay fix GPS
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Buscando senal GPS...");
    display.setCursor(0, 16);
    display.print("Satelites: ");
    display.println(gps.satellites.isValid() ? gps.satellites.value() : 0);
    display.setCursor(0, 32);
    display.println("(sal al aire libre)");
  }

  display.display();
}