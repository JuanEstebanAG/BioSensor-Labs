#define LED_PIN 4 //defino el pin para el LED

void setup() {
  // put your setup code here, to run once:
  pinMode(LED_PIN, OUTPUT);  // pin 4 será la salida digital
}

void loop() {
  // put your main code here, to run repeatedly:
  digitalWrite(LED_PIN, HIGH); // enciende el LED
  delay(500);
    digitalWrite(LED_PIN, LOW); // enciende el LED
  delay(500);
}
