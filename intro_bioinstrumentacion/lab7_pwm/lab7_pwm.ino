const int ledPin = 4;  // Pin GPIO con LED (ajustar según esquema)

void setup() {
  pinMode(ledPin, OUTPUT);
  // Configurar PWM a 1 kHz, resolución 8-bit (0-255)
  analogWriteFrequency(ledPin, 1000);
  analogWriteResolution(ledPin, 8);
}

void loop() {
  // Incrementa duty cycle de 0% a 100%
  for (int porcentaje = 0; porcentaje <= 100; porcentaje += 2) {
    int valorPWM = porcentaje * 255 / 100;  // convierte % a valor 0-255
    analogWrite(ledPin, valorPWM);
    delay(50);
  }

  // Decrementa duty cycle de 100% a 0%
  for (int porcentaje = 100; porcentaje >= 0; porcentaje -= 2) {
    int valorPWM = porcentaje * 255 / 100;
    analogWrite(ledPin, valorPWM);
    delay(50);
  }
}
