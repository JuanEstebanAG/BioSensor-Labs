#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- Configuración de la pantalla OLED ---
#define ANCHO_PANTALLA    128
#define ALTO_PANTALLA     32
#define PIN_RESET_OLED    -1
#define PIN_I2C_SDA       8
#define PIN_I2C_SCL       9
Adafruit_SSD1306 pantalla(ANCHO_PANTALLA, ALTO_PANTALLA, &Wire, PIN_RESET_OLED);

// --- Pines y constantes del sistema ---
const int     PIN_ADC_TEMP      = 5;   // Sensor (50 mV/°C)
const uint8_t PIN_BTN_INC       = 6;   // +0.5 °C
const uint8_t PIN_BTN_DEC       = 7;   // −0.5 °C
const uint8_t PIN_PWM_VENT      = 4;   // PWM ventilador (LED)

volatile int           contadorMediosGrados = 50;  // 25.0 °C inicial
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

  // OLED
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  if (!pantalla.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while (true) {}  // Detener si falla
  }
  pantalla.clearDisplay();
  pantalla.setTextColor(SSD1306_WHITE);

  // ADC de 12 bits
  analogReadResolution(12);

  // Pulsadores con interrupciones
  pinMode(PIN_BTN_INC, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_INC), manejarIncremento, FALLING);
  pinMode(PIN_BTN_DEC, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_DEC), manejarDecremento, FALLING);

  // Salida PWM (ventilador simulado)
  pinMode(PIN_PWM_VENT, OUTPUT);
  analogWrite(PIN_PWM_VENT, 0);

  // Habilita el driver del NeoPixel interno
  pinMode(RGB_BUILTIN, OUTPUT);
  digitalWrite(RGB_BUILTIN, HIGH);
}

void loop() {
  // Procesar comandos por Serial
  procesarComandoSerial();

  // Refresco periódico
  unsigned long ahora = millis();
  if (ahora - ultimoRefresh < TIEMPO_REFRESH) return;
  ultimoRefresh = ahora;

  // Lectura de temperatura
  int   raw         = analogRead(PIN_ADC_TEMP);
  float voltaje     = raw * (3.3f / 4095.0f);
  float tempMedida  = voltaje / 0.05f;

  // Set‑point
  float tempDeseada = contadorMediosGrados * 0.5f;

  // PWM ventilador
  uint8_t ciclo = calcularPWM(tempMedida, tempDeseada);
  analogWrite(PIN_PWM_VENT, ciclo);

  // RGB en función de la temp medida
  actualizarColorRGB(tempMedida);

  // Pantalla OLED
  pantalla.clearDisplay();
  pantalla.setTextSize(2);
  pantalla.setCursor(0, 0);
  pantalla.printf("Med: %.1fC", tempMedida);
  pantalla.setCursor(0, 16);
  pantalla.printf("Des: %.1fC", tempDeseada);
  pantalla.display();
}

// --------------------------------------------------
// calcularPWM(): establece duty según diferencia
// --------------------------------------------------
uint8_t calcularPWM(float medida, float deseada) {
  float dif = medida - deseada;
  if      (dif > 7.0f) return 255;  // >7 °C → 100%
  else if (dif > 4.0f) return 128;  // >4 °C → 50%
  else if (dif > 1.0f) return  26;  // >1 °C → 10%
  else                 return   0;  // ≤1 °C →  0%
}

// --------------------------------------------------
// actualizarColorRGB(): LED RGB según temp medida
// --------------------------------------------------
void actualizarColorRGB(float temp) {
  uint8_t r, g, b;
  if      (temp <= 10.0f) { r = 0;   g = 0;   b = 255; }  // Azul
  else if (temp <= 20.0f) { r = 0;   g = 255; b =   0; }  // Verde
  else if (temp <= 30.0f) { r = 255; g = 255; b =   0; }  // Amarillo
  else if (temp <= 40.0f) { r = 255; g = 165; b =   0; }  // Naranja
  else if (temp <= 45.0f) { r = 255; g =   0; b = 128; }  // Rosa
  else                    { r = 255; g =   0; b =   0; }  // Rojo

  // Controla el NeoPixel interno
  neopixelWrite(RGB_BUILTIN, r, g, b);
}

// --------------------------------------------------
// procesarComandoSerial(): I, D, T, P, W
// --------------------------------------------------
void procesarComandoSerial() {
  while (Serial.available()) {
    char c = Serial.read();

    float tempMedida  = (analogRead(PIN_ADC_TEMP) * (3.3f/4095.0f)) / 0.05f;
    float tempDeseada = contadorMediosGrados * 0.5f;
    uint8_t ciclo     = calcularPWM(tempMedida, tempDeseada);
    int porcentajePWM = map(ciclo, 0, 255, 0, 100);

    switch (c) {
      case 'I':
        contadorMediosGrados++;
        Serial.printf("Temperatura deseada: %.1f °C\n", contadorMediosGrados * 0.5f);
        break;
      case 'D':
        contadorMediosGrados--;
        Serial.printf("Temperatura deseada: %.1f °C\n", contadorMediosGrados * 0.5f);
        break;
      case 'T':
        Serial.printf("Temperatura actual: %.1f °C\n", tempMedida);
        break;
      case 'P':
        Serial.printf("Temperatura deseada: %.1f °C\n", tempDeseada);
        break;
      case 'W':
        Serial.printf("Duty cycle ventilador: %d %%\n", porcentajePWM);
        break;
      default:
        break;
    }
  }
}
