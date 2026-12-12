#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// RemoteXY include library
#define REMOTEXY_MODE__WIFI_POINT
#include <WiFi.h>
#define REMOTEXY_WIFI_SSID "CAMBIAR"
#define REMOTEXY_WIFI_PASSWORD "CAMBIAR"
#define REMOTEXY_SERVER_PORT 6377
#include <RemoteXY.h>
// RemoteXY GUI configuration (165 bytes)
#pragma pack(push, 1)
uint8_t RemoteXY_CONF[] = {
  255,4,0,8,0,158,0,19,0,0,0,0,26,1,106,200,1,1,6,0,
  7,33,157,40,10,77,64,133,16,2,71,29,27,47,47,48,0,220,31,195,
  0,0,0,0,0,0,140,66,0,0,160,65,0,0,32,65,0,0,0,64,
  71,30,86,46,46,48,0,6,31,195,0,0,0,0,0,0,140,66,0,0,
  160,65,0,0,32,65,0,0,0,64,129,29,20,47,5,192,31,84,101,109,
  112,101,114,97,116,117,114,97,32,77,101,100,105,100,97,0,129,29,81,49,
  5,192,31,84,101,109,112,101,114,97,116,117,114,97,32,68,101,115,101,97,
  100,97,0,129,35,148,36,5,192,31,80,87,77,32,86,101,110,116,105,108,
  97,100,111,114,0
};
#pragma pack(pop)

struct {
  float PWM;                // entrada desde la app
  float TemperaturaMedida;  // salida a la app
  float TemperaturaDeseada; // salida a la app
  uint8_t connect_flag;     // estado de conexión
} RemoteXY;

// OLED config
#define ANCHO_PANTALLA    128
#define ALTO_PANTALLA     32
#define PIN_RESET_OLED    -1
#define PIN_I2C_SDA       8
#define PIN_I2C_SCL       9
Adafruit_SSD1306 pantalla(ANCHO_PANTALLA, ALTO_PANTALLA, &Wire, PIN_RESET_OLED);

// Pines y constantes
const int     PIN_ADC_TEMP      = 5;   // sensor 50 mV/°C
const uint8_t PIN_BTN_INC       = 6;
const uint8_t PIN_BTN_DEC       = 7;
const uint8_t PIN_PWM_VENT      = 4;

volatile int           contadorMediosGrados = 50;  // 25.0 °C inicial
const unsigned long    DEBOUNCE_MS          = 200;
volatile unsigned long ultimoInc = 0, ultimoDec = 0;
const unsigned long    TIEMPO_REFRESH       = 500;
unsigned long          ultimoRefresh        = 0;

// Prototipos
uint8_t calcularPWM(float medida, float deseada);
void    actualizarColorRGB(float temp);
void    procesarComandoSerial();

void IRAM_ATTR manejarIncremento() {
  unsigned long ahora = millis();
  if (ahora - ultimoInc > DEBOUNCE_MS) {
    contadorMediosGrados++;
    ultimoInc = ahora;
  }
}

void IRAM_ATTR manejarDecremento() {
  unsigned long ahora = millis();
  if (ahora - ultimoDec > DEBOUNCE_MS) {
    contadorMediosGrados--;
    ultimoDec = ahora;
  }
}

void setup() {
  Serial.begin(115200);

  // RemoteXY
  RemoteXY_Init();

  // OLED
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  if (!pantalla.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while (true) {} // stop if fails
  }
  pantalla.clearDisplay();
  pantalla.setTextColor(SSD1306_WHITE);

  // ADC 12 bits
  analogReadResolution(12);

  // Botones con interrupciones
  pinMode(PIN_BTN_INC, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_INC), manejarIncremento, FALLING);
  pinMode(PIN_BTN_DEC, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_DEC), manejarDecremento, FALLING);

  // PWM ventilador
  pinMode(PIN_PWM_VENT, OUTPUT);
  analogWrite(PIN_PWM_VENT, 0);

  // NeoPixel interno
  pinMode(RGB_BUILTIN, OUTPUT);
  digitalWrite(RGB_BUILTIN, HIGH);
}

void loop() {
  // Manejo RemoteXY
  RemoteXY_Handler();

  // Comandos Serial
  procesarComandoSerial();

  unsigned long ahora = millis();
  if (ahora - ultimoRefresh < TIEMPO_REFRESH) return;
  ultimoRefresh = ahora;

  // Lectura temp
  int   raw         = analogRead(PIN_ADC_TEMP);
  float voltaje     = raw * (3.3f / 4095.0f);
  float tempMedida  = voltaje / 0.05f;
  float tempDeseada = contadorMediosGrados * 0.5f;

  // Cálculo PWM (o usa RemoteXY.PWM)
  uint8_t ciclo = calcularPWM(tempMedida, tempDeseada);
  // Si prefieres controlar desde la app, descomenta la siguiente línea:
  // ciclo = constrain((int)RemoteXY.PWM, 0, 255);
  analogWrite(PIN_PWM_VENT, ciclo);

  // Indicador RGB
  actualizarColorRGB(tempMedida);

  // OLED
  pantalla.clearDisplay();
  pantalla.setTextSize(2);
  pantalla.setCursor(0, 0);
  pantalla.printf("Med: %.1fC", tempMedida);
  pantalla.setCursor(0, 16);
  pantalla.printf("Des: %.1fC", tempDeseada);
  pantalla.display();

  // Envía datos a la app
  RemoteXY.TemperaturaMedida  = tempMedida;
  RemoteXY.TemperaturaDeseada = tempDeseada;
}

uint8_t calcularPWM(float medida, float deseada) {
  float dif = medida - deseada;
  if      (dif > 7.0f) return 255;
  else if (dif > 4.0f) return 128;
  else if (dif > 1.0f) return  26;
  else                 return   0;
}

void actualizarColorRGB(float temp) {
  uint8_t r, g, b;
  if      (temp <= 10.0f) { r = 0;   g = 0;   b = 255; }
  else if (temp <= 20.0f) { r = 0;   g = 255; b =   0; }
  else if (temp <= 30.0f) { r = 255; g = 255; b =   0; }
  else if (temp <= 40.0f) { r = 255; g = 165; b =   0; }
  else if (temp <= 45.0f) { r = 255; g =   0; b = 128; }
  else                    { r = 255; g =   0; b =   0; }
  neopixelWrite(RGB_BUILTIN, r, g, b);
}

void procesarComandoSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    float tempMedida  = (analogRead(PIN_ADC_TEMP)*(3.3f/4095.0f))/0.05f;
    float tempDeseada = contadorMediosGrados * 0.5f;
    uint8_t ciclo     = calcularPWM(tempMedida, tempDeseada);
    int porcentajePWM = map(ciclo, 0, 255, 0, 100);
    switch (c) {
      case 'I': contadorMediosGrados++; Serial.printf("Temperatura deseada: %.1f °C\n", contadorMediosGrados * 0.5f); break;
      case 'D': contadorMediosGrados--; Serial.printf("Temperatura deseada: %.1f °C\n", contadorMediosGrados * 0.5f); break;
      case 'T': Serial.printf("Temperatura actual: %.1f °C\n", tempMedida); break;
      case 'P': Serial.printf("Temperatura deseada: %.1f °C\n", tempDeseada); break;
      case 'W': Serial.printf("Duty cycle ventilador: %d %%\n", porcentajePWM); break;
      default: break;
    }
  }
}
