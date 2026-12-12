#define LED_PIN 4 //defino el pin para el LED

void setup() {
  // put your setup code here, to run once:
  pinMode(LED_PIN, OUTPUT);  // pin 4 será la salida digital
}
// Se debe mantener presionado BOOT cada vez que se ingrese un código, cuando aparezca connecting en el output, y se suelta. (Lemos no explicó nada de eso)
void loop() {
  // put your main code here, to run repeatedly:
  digitalWrite(LED_PIN, HIGH); // enciende el LED
  delay(500);
    digitalWrite(LED_PIN, LOW); // enciende el LED
  delay(500);
}