#include <Adafruit_NeoPixel.h>
#define PIN_LED 48           // GPIO donde está conectado el LED
#define NUM_LEDS 1           // Número de LEDs en la tira

Adafruit_NeoPixel led(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);

void setup() {
    led.begin();          // Inicializa la tira
    led.show();           // Apaga todos los LEDs al inicio
}

void loop() {
    led.setPixelColor(0, led.Color(255, 0, 0));   // Rojo
    led.show();
    delay(1000);

    led.setPixelColor(0, led.Color(0, 255, 0));   // Verde
    led.show();
    delay(1000);

    led.setPixelColor(0, led.Color(0, 0, 255));   // Azul
    led.show();
    delay(1000);

    led.setPixelColor(0, led.Color(255, 255, 0)); // Amarillo
    led.show();
    delay(1000);

    led.setPixelColor(0, led.Color(255, 0, 255)); // Magenta
    led.show();
    delay(1000);

    led.setPixelColor(0, led.Color(0, 255, 255)); // Cyan
    led.show();
    delay(1000);

    led.setPixelColor(0, 0);                      // Apagar
    led.show();
    delay(1000);
}
