#include <WiFi.h>
#include <HTTPClient.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const char* WIFI_SSID     = "Totalplay-2.4G-8148";
const char* WIFI_PASSWORD = "ApRWWWcukHdQve9t";

const char* WRITE_API_KEY = "BH51MR8EH4COK22G";

const unsigned long ENVIO_INTERVALO_MS = 16000;

HardwareSerial gpsSerial(2);
TinyGPSPlus gps;

#define ANCHO_OLED   128
#define ALTO_OLED    64
#define OLED_RESET   -1
#define OLED_ADDR    0x3C

Adafruit_SSD1306 display(ANCHO_OLED, ALTO_OLED, &Wire, OLED_RESET);

const unsigned long OLED_INTERVALO_MS = 1000;
unsigned long ultimoOLED = 0;
bool oledOK = false;

unsigned long ultimoEnvio = 0;

void setup() {
  Serial.begin(115200);
  gpsSerial.begin(9600, SERIAL_8N1, 16, 17);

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
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }

  if (WiFi.status() != WL_CONNECTED) {
    conectarWiFi();
  }

  if (gps.location.isValid() && millis() - ultimoEnvio >= ENVIO_INTERVALO_MS) {
    ultimoEnvio = millis();
    enviarUbicacion();
  }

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
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Latitud:");
    display.setTextSize(2);
    display.setCursor(0, 12);
    display.println(gps.location.lat(), 5);

    display.setTextSize(1);
    display.setCursor(0, 36);
    display.println("Longitud:");
    display.setTextSize(2);
    display.setCursor(0, 48);
    display.print(gps.location.lng(), 5);
  } else {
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
