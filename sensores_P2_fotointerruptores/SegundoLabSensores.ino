#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ================= PINES ESP32-S3 =================
#define PIN_SENSOR_DORSAL  4  
#define PIN_SENSOR_PALMAR  5  
#define PIN_BOTON_GUARDAR  15
#define PIN_BUZZER         18

// Pines I2C para la pantalla OLED
#define I2C_SDA 8
#define I2C_SCL 9

// ================= CONFIGURACIÓN OLED =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET    -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ================= VARIABLES DEL SISTEMA =================
int estadoActual = 0;   // 0=Centro/Reposo, 1=Dorsal, 2=Palmar
int estadoAnterior = 0; 
int repeticiones = 0;
int metRepeticiones = 15; 
int setsCompletados = 0;
int metSets = 3; // Meta de sets por sesión

int umbralDeteccion = 2000; // Se sobreescribirá con lo guardado en memoria

// Modo Complementario (Sostener flexión)
bool modoComplementario = false; 
int tiempoSostener = 5; 
unsigned long inicioFlexion = 0;
bool flexionCompletada = false;
unsigned long cronometroEjercicio = 0; 

// Almacenamiento Persistente y Multi-Paciente
Preferences preferencias;
String codigoPacienteActual = "000"; // Paciente por defecto

// ================= CONFIGURACIÓN BLE =================
BLEServer* pServer = NULL;
BLECharacteristic* pCharacteristic = NULL;
bool dispositivoConectado = false;

#define SERVICE_UUID        "4fafc201-1fc5-459c-bfeb-fc3381e4b301"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// --- NUEVO: Funcion unificada para procesar comandos (Serial y BLE) ---
void procesarComando(String peticion) {
  peticion.trim();
  if (peticion.length() == 0) return;

  if (peticion.startsWith("UMBRAL=")) {
    umbralDeteccion = peticion.substring(7).toInt();
    preferencias.putInt("umbral_adc", umbralDeteccion); // Guarda el cambio
    tone(PIN_BUZZER, 3000, 150); // Beep de confirmación
    Serial.println("Comando: Nuevo Umbral = " + String(umbralDeteccion));
  }
  else if (peticion.startsWith("TIEMPO=")) {
    tiempoSostener = peticion.substring(7).toInt();
    Serial.println("Comando: Nuevo Tiempo Sostener = " + String(tiempoSostener) + "s");
  } 
  else if (peticion == "MODO=1") { 
    modoComplementario = false;
    Serial.println("Comando: Modo Conteo Repeticiones");
  } 
  else if (peticion == "MODO=2") { 
    modoComplementario = true;
    Serial.println("Comando: Modo Sostener Flexion");
  }
  else if (peticion == "RESETEAR") {
    repeticiones = 0; 
    setsCompletados = 0;
    Serial.println("Comando: Contadores Reiniciados");
  }
  else if (peticion.startsWith("PACIENTE=")) {
    codigoPacienteActual = peticion.substring(9);
    Serial.println("Comando: Paciente Actual = " + codigoPacienteActual);
    mostrarMensajeOLED("PACIENTE", codigoPacienteActual);
    delay(1000);
  }
  else if (peticion == "LEER_HISTORIAL") {
    String indice = preferencias.getString("lista_pacientes", "");
    Serial.println("Comando: Enviando Historial...");
    
    if (indice == "") {
      pCharacteristic->setValue("HIST:VACIO");
      pCharacteristic->notify();
      Serial.println("Historial vacio.");
      return;
    }
    
    // Formato de envio: HIST:Codigo,Sets,Reps,Tiempo|Codigo,Sets,Reps,Tiempo
    String payload = "HIST:";
    int startIdx = 0;
    int commaIdx = indice.indexOf(',');
    
    while(commaIdx != -1) {
      String cod = indice.substring(startIdx, commaIdx);
      int s = preferencias.getInt((cod + "_s").c_str(), 0);
      int r = preferencias.getInt((cod + "_r").c_str(), 0);
      int t = preferencias.getInt((cod + "_t").c_str(), 0);
      payload += cod + "," + String(s) + "," + String(r) + "," + String(t) + "|";
      
      startIdx = commaIdx + 1;
      commaIdx = indice.indexOf(',', startIdx);
    }
    // Ultimo elemento (si no tiene coma final)
    if(startIdx < indice.length()) {
      String cod = indice.substring(startIdx);
      int s = preferencias.getInt((cod + "_s").c_str(), 0);
      int r = preferencias.getInt((cod + "_r").c_str(), 0);
      int t = preferencias.getInt((cod + "_t").c_str(), 0);
      payload += cod + "," + String(s) + "," + String(r) + "," + String(t);
    }
    
    // Enviar el mega-string
    pCharacteristic->setValue(payload.c_str());
    pCharacteristic->notify();
    Serial.println(payload);
  }
  else if (peticion.startsWith("BORRAR=")) {
    String codBorrar = peticion.substring(7);
    preferencias.remove((codBorrar + "_s").c_str());
    preferencias.remove((codBorrar + "_r").c_str());
    preferencias.remove((codBorrar + "_t").c_str());
    
    // Quitar del indice
    String indice = preferencias.getString("lista_pacientes", "");
    indice.replace(codBorrar + ",", ""); 
    indice.replace("," + codBorrar, "");
    if(indice == codBorrar) indice = ""; // Si era el unico
    
    preferencias.putString("lista_pacientes", indice);
    Serial.println("Comando: Paciente " + codBorrar + " borrado.");
    
    pCharacteristic->setValue("BORRADO_OK");
    pCharacteristic->notify();
  }
  else if (peticion == "CARGAR") {
    String indice = preferencias.getString("lista_pacientes", "");
    int u = preferencias.getInt("umbral_adc", 2000);
    Serial.println("--- DATOS EN MEMORIA ---");
    Serial.println("Indice de Pacientes: " + indice);
    Serial.printf("Umbral guardado: %d\n", u);
    Serial.println("------------------------");
  }
}

// Callback para leer lo que envía la App Flutter
class CallbacksCaracteristica: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) {
      String peticion = pChar->getValue();
      if (peticion.length() > 0) {
        Serial.print("BLE RX: ");
        procesarComando(peticion);
      }
    }
};

class ServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) { dispositivoConectado = true; }
    void onDisconnect(BLEServer* pServer) { 
      dispositivoConectado = false; 
      BLEDevice::startAdvertising(); 
    }
};

void setup() {
  // 1. Iniciar OLED
  Wire.begin(I2C_SDA, I2C_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;); // Error critico
  }
  display.clearDisplay();
  mostrarMensajeOLED("Sistema Rehab", "Preparado...");

  // 2. Iniciar Serial (USB Nativo) sin esperas molestas
  Serial.begin(115200);
  
  // 3. Configurar Pines
  pinMode(PIN_BOTON_GUARDAR, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  analogReadResolution(12);

  // 4. Memoria y BLE
  preferencias.begin("sesiones", false);
  umbralDeteccion = preferencias.getInt("umbral_adc", 2000);

  BLEDevice::init("Rehab_ESP32S3");
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);
  
  pCharacteristic = pService->createCharacteristic(
                      CHARACTERISTIC_UUID,
                      BLECharacteristic::PROPERTY_READ   |
                      BLECharacteristic::PROPERTY_WRITE  | 
                      BLECharacteristic::PROPERTY_WRITE_NR |
                      BLECharacteristic::PROPERTY_NOTIFY 
                    );
                    
  pCharacteristic->addDescriptor(new BLE2902());
  pCharacteristic->setCallbacks(new CallbacksCaracteristica());
  pService->start();
  
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  BLEDevice::startAdvertising();
  
  Serial.println("SISTEMA OK");
  
  // Mostrar datos guardados al arrancar para verificacion
  String indiceGlobal = preferencias.getString("lista_pacientes", "NINGUNO");
  Serial.println(">> Pacientes registrados: " + indiceGlobal);
  
  cronometroEjercicio = millis();
}

void loop() {
  manejarConsola();
  leerSensores();
  verificarGuardado();
  actualizarMonitor();
  enviarDatosBLE();
  delay(50);
}

// ======================== FUNCIONES PRINCIPALES ========================

// Mantenemos la consola por si estamos probando sin celular
void manejarConsola() {
  if (Serial.available() > 0) {
    String peticion = Serial.readStringUntil('\n');
    peticion.trim();
    if (peticion.length() > 0) {
      Serial.print("SERIAL RX: ");
      procesarComando(peticion);
    }
  }
}

void leerSensores() {
  // --- FILTRO DE RUIDO POR PROMEDIO (32 muestras) ---
  long sumaDorsal = 0;
  long sumaPalmar = 0;
  for(int i=0; i<32; i++) {
    sumaDorsal += analogRead(PIN_SENSOR_DORSAL);
    sumaPalmar += analogRead(PIN_SENSOR_PALMAR);
  }
  int valDorsal = sumaDorsal / 32;
  int valPalmar = sumaPalmar / 32;

  // --- FILTRO DE HISTÉRESIS (+/- 100 unidades) ---
  int margen = 100; 
  static bool sensorDorsalActivo = false;
  static bool sensorPalmarActivo = false;

  // Lógica de histéresis: Solo cambia si cruza los límites con margen
  if (valDorsal < (umbralDeteccion - margen)) sensorDorsalActivo = true;
  else if (valDorsal > (umbralDeteccion + margen)) sensorDorsalActivo = false;

  if (valPalmar < (umbralDeteccion - margen)) sensorPalmarActivo = true;
  else if (valPalmar > (umbralDeteccion + margen)) sensorPalmarActivo = false;

  // Determinar estado actual basado en las banderas estables
  int stActual = 0; // Centro
  if (sensorDorsalActivo) stActual = 1;
  else if (sensorPalmarActivo) stActual = 2;

  // --- LÓGICA DE CONTEO CON ANTI-REBOTE TEMPORAL (Debounce) ---
  static unsigned long lastDebounceTime = 0;
  static int lastStableState = 0;

  // Si el estado detectado ha cambiado, reiniciamos el cronómetro
  if (stActual != lastStableState) {
    lastDebounceTime = millis();
    lastStableState = stActual;
  }

  // Solo procesamos el cambio si el estado ha sido el mismo por al menos 150ms
  if ((millis() - lastDebounceTime) > 150) {
    
    // --- LÓGICA DE REHABILITACIÓN ---
    if (modoComplementario) {
      // 1. Detección de INICIO de flexión (Transición de Centro a Extremo)
      if (stActual != estadoActual && estadoActual == 0 && (stActual == 1 || stActual == 2)) {
        inicioFlexion = millis();
        flexionCompletada = false;
        Serial.println("Posicion alcanzada... sostener.");
      } 
      
      // 2. Conteo de TIEMPO (Debe correr aunque el estado NO cambie)
      if ((stActual == 1 || stActual == 2) && !flexionCompletada) {
        if ((millis() - inicioFlexion) >= (uint32_t)(tiempoSostener * 1000UL)) {
          flexionCompletada = true;
          repeticiones++;
          if (repeticiones >= metRepeticiones) {
            repeticiones = 0;
            setsCompletados++;
            tone(PIN_BUZZER, 1500, 800); 
          } else {
            tone(PIN_BUZZER, 2000, 800); 
          }
          Serial.println("¡Tiempo completado! Rep: " + String(repeticiones));
        }
      }
    } 
    else {
      // MODO 1: Conteo Normal (Solo en cambios de estado)
      if (stActual != estadoActual && estadoActual == 0 && (stActual == 1 || stActual == 2)) {
        repeticiones++;
        if (repeticiones >= metRepeticiones) {
          repeticiones = 0;
          setsCompletados++;
          tone(PIN_BUZZER, 1500, 600); 
        } else {
          tone(PIN_BUZZER, 1000, 100); 
        }
      }
    }

    // Actualizamos el estado oficial después de procesar la lógica
    estadoActual = stActual;
  }
}

void verificarGuardado() {
  if (digitalRead(PIN_BOTON_GUARDAR) == LOW) {
    // 1. Feedback inmediato
    tone(PIN_BUZZER, 2500, 50); 
    display.clearDisplay();
    display.setCursor(0, 10);
    display.println("  GUARDANDO...  ");
    display.display();

    delay(300); // Anti-rebote
    
    // 2. Cálculo de datos
    unsigned long tGuardado = (millis() - cronometroEjercicio) / 1000;
    
    // 3. Guardado persistente por PACIENTE
    preferencias.putInt((codigoPacienteActual + "_r").c_str(), repeticiones);
    preferencias.putInt((codigoPacienteActual + "_s").c_str(), setsCompletados);
    preferencias.putInt((codigoPacienteActual + "_t").c_str(), (int)tGuardado);
    
    // Actualizar el índice maestro si el paciente es nuevo
    String indice = preferencias.getString("lista_pacientes", "");
    if (indice.indexOf(codigoPacienteActual) == -1) {
      if (indice.length() > 0) indice += ",";
      indice += codigoPacienteActual;
      preferencias.putString("lista_pacientes", indice);
    }
    
    // 4. Verificación por Serial
    Serial.println("\n--- SESION GUARDADA CON EXITO ---");
    Serial.println("Paciente: " + codigoPacienteActual);
    Serial.printf("Sets: %d\n", setsCompletados);
    Serial.printf("Repeticiones: %d\n", repeticiones);
    Serial.printf("Tiempo total: %d segundos\n", tGuardado);
    Serial.println("---------------------------------");

    // 5. Feedback final de éxito
    tone(PIN_BUZZER, 1800, 200); 
    delay(250);
    tone(PIN_BUZZER, 2200, 400); 
    
    mostrarMensajeOLED("PACIENTE " + codigoPacienteActual, "GUARDADO OK");
    delay(1500); 
  }
}

void actualizarMonitor() {
  static unsigned long ultimoUIRefresh = 0;
  if (millis() - ultimoUIRefresh < 200) return; // Refresh más rápido para el segundero
  ultimoUIRefresh = millis();

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  // Fila 1: Título del Modo
  display.setCursor(0, 0);
  if (modoComplementario) {
    display.print("MODO: SOSTENER " + String(tiempoSostener) + "s");
  } else {
    display.print("MODO: CONTEO LIBRE");
  }
  
  // Fila 2: Progreso de Repeticiones y Sets
  display.setCursor(0, 11);
  display.printf("Rep:%d/%d Set:%d/%d", repeticiones, metRepeticiones, setsCompletados, metSets);
  
  // Fila 3: Información dinámica (Postura o Cronómetro)
  display.setCursor(0, 22);
  if (modoComplementario && estadoActual != 0 && !flexionCompletada) {
    // Si el paciente está flexionando en Modo 2, mostrar segundero
    int segTranscurridos = (millis() - inicioFlexion) / 1000;
    if (segTranscurridos > tiempoSostener) segTranscurridos = tiempoSostener;
    
    String lado = (estadoActual == 1) ? "DOR" : "PAL";
    display.print("[" + lado + "] MANTENER: " + String(segTranscurridos) + "s");
  } else {
    // Mostrar postura actual y umbral
    String posStr = (estadoActual == 1) ? "DORSAL" : ((estadoActual == 2) ? "PALMAR" : "CENTRO");
    display.print(posStr + " | UMB:" + String(umbralDeteccion));
  }
  
  display.display();
}

void enviarDatosBLE() {
  static unsigned long ultimoBLERefresh = 0;
  if (!dispositivoConectado || (millis() - ultimoBLERefresh < 200)) return;
  ultimoBLERefresh = millis();

  int pendientes = metRepeticiones - repeticiones;
  if(pendientes < 0) pendientes = 0;

  char paqueteEnvio[64];
  // Formato: Modo ; Reps_Hechas ; Reps_Pendientes ; SegundosSostenido ; UmbralActual ; Sets_Completados
  snprintf(paqueteEnvio, sizeof(paqueteEnvio), "%d;%d;%d;%d;%d;%d", 
            modoComplementario ? 1 : 0, 
            repeticiones, 
            pendientes,
            (estadoActual != 0 && modoComplementario) ? (millis() - inicioFlexion)/1000 : 0,
            umbralDeteccion,
            setsCompletados
          );
          
  pCharacteristic->setValue(paqueteEnvio);
  pCharacteristic->notify();
}

void mostrarMensajeOLED(String linea1, String linea2) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(linea1);
  display.setCursor(0, 16);
  display.println(linea2);
  display.display();
}
