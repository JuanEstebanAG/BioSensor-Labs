#define LED_PIN 4    //defino el pin para el LED
#define ADC_PIN 5    //indico dende va el potenciometro

void setup() {
  // put your setup code here, to run once:
  pinMode(LED_PIN,OUTPUT);   //el pin GPIO4 sera salida digital
  Serial.begin(115200);       //inicializa el Serial
  analogReadResolution(12);   //Config del ADC
  /*3.3V ->111111111111 = 4095
  0.0V --->000000000000 =0*/

}

/*Este es el ciclo infinito
Donde pongo mi codigo ppal*/

void loop() {
  // put your main code here, to run repeatedly:
  digitalWrite(LED_PIN,HIGH); //enciende LED
  delay(500);                 //espera de 500ms
  digitalWrite(LED_PIN,LOW);  //apaga LED
  delay(500);                 //espera de 500ms

  int adcValue = analogRead(ADC_PIN); //Leo el ADC

  Serial.print("Valor del ADC: ");  //mensaje serial
  Serial.println(adcValue);

  

}
