/*
   -- New project --
   
   This source code of graphical user interface 
   has been generated automatically by RemoteXY editor.
   To compile this code using RemoteXY library 3.1.13 or later version 
   download by link http://remotexy.com/en/library/
   To connect using RemoteXY mobile app by link http://remotexy.com/en/download/                   
     - for ANDROID 4.15.01 or later version;
     - for iOS 1.12.1 or later version;
    
   This source code is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.    
*/

//////////////////////////////////////////////
//        RemoteXY include library          //
//////////////////////////////////////////////

// you can enable debug logging to Serial at 115200
//#define REMOTEXY__DEBUGLOG    

// RemoteXY select connection mode and include library 
#define REMOTEXY_MODE__WIFI_POINT

#include <WiFi.h>

// RemoteXY connection settings 
#define REMOTEXY_WIFI_SSID "CAMBIAR"
#define REMOTEXY_WIFI_PASSWORD "CAMBIAR"
#define REMOTEXY_SERVER_PORT 6377

 
#define LED_PIN 4    //defino el pin para el LED
#define ADC_PIN 5    //indico dende va el potenciometro

#include <RemoteXY.h> // incluir biblioteca

// RemoteXY GUI configuration  
#pragma pack(push, 1)  
uint8_t RemoteXY_CONF[] =   // 69 bytes
  { 255,1,0,4,0,62,0,19,0,0,0,0,31,1,106,200,1,1,2,0,
  2,29,108,44,22,0,12,8,31,1,79,78,0,79,70,70,0,71,24,48,
  54,54,56,0,15,24,165,0,0,0,0,0,240,127,69,0,0,122,68,0,
  0,250,67,0,0,200,66,24,0 };
  
// this structure defines all the variables and events of your control interface 
struct {

    // input variables
  uint8_t switch_je; // =1 if switch ON and =0 if OFF

    // output variables
  float voltaje; // from 0 to 4095

    // other variable
  uint8_t connect_flag;  // =1 if wire connected, else =0

} RemoteXY;   
#pragma pack(pop)
 
/////////////////////////////////////////////
//           END RemoteXY include          //
/////////////////////////////////////////////



void setup() 
{
  RemoteXY_Init (); 
  pinMode(LED_PIN,OUTPUT);   //el pin GPIO4 sera salida digital
  Serial.begin(115200);       //inicializa el Serial
  analogReadResolution(12);   //Config del ADC
  
  
  // TODO you setup code
  
}

void loop() 
{ 
  RemoteXY_Handler ();
  digitalWrite(LED_PIN,RemoteXY.switch_je); //enciende o apaga el led según la APP
  
  int adcValue = analogRead(ADC_PIN); //Leo el ADC

  Serial.print("Valor del ADC: ");  //mensaje serial
  Serial.println(adcValue);
  
  
  RemoteXY.voltaje = adcValue; //Envio el valor adc a la app

  RemoteXY_delay(500); 

  
  
  // TODO you loop code
  // use the RemoteXY structure for data transfer
  // do not call delay(), use instead RemoteXY_delay() 


}