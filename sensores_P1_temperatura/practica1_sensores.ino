// ╔══════════════════════════════════════════════════════════════╗
// ║   PRÁCTICA #1 — Laboratorio de Sensores (Resolución)        ║
// ║   Universidad de Antioquia · Bioingeniería                   ║
// ║   Docentes: Diana Gómez · Gustavo Meneses                    ║
// ║──────────────────────────────────────────────────────────────║
// ║   Hardware : ESP32-S3                                        ║
// ║   Circuito A: LM35 → Buffer → Amp. no inv. (K=5) → ADC     ║
// ║   Circuito B: 3.3V → 2.7kΩ → Diodo → Buffer (K=1) → ADC   ║
// ║   Display   : OLED SSD1306 128×32 I2C (0.91")               ║
// ║   Storage   : LittleFS (calibración diodo)                   ║
// ║   Servidor  : WebServer local en puerto 80                   ║
// ║──────────────────────────────────────────────────────────────║
// ║   Rango medición : 20 °C – 30 °C                             ║
// ║   ADC             : 12 bits → 4095 cuentas                   ║
// ║   Vref⁺           : 3.3 V                                    ║
// ║   Ganancia K (LM35): 5  (1 + 40k/10k)                       ║
// ║   Resolución ΔT   : 0.0161 °C/cuenta (LM35)                 ║
// ╚══════════════════════════════════════════════════════════════╝


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 1 — LIBRERÍAS
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

#include <WiFi.h>               // Conectividad WiFi del ESP32-S3
#include <WebServer.h>          // Servidor HTTP local (puerto 80)
#include <LittleFS.h>           // Sistema de archivos interno (calibración)
#include <Wire.h>               // Comunicación I2C para el OLED
#include <Adafruit_GFX.h>       // Librería gráfica base Adafruit
#include <Adafruit_SSD1306.h>   // Driver OLED SSD1306
// Nota: instalar "Adafruit SSD1306" y "Adafruit GFX Library" en el gestor de librerías


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 2 — CONFIGURACIÓN WiFi
//  Cambiar por los datos de tu red antes de cargar
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

const char* WIFI_SSID     = "TU_SSID";
const char* WIFI_PASSWORD = "TU_PASSWORD";


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 3 — PINES DE HARDWARE
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

// ADC — salidas de los amplificadores
// IMPORTANTE ESP32-S3: GPIO0–3 son strapping pins → evitarlos
// ADC1: GPIO4–GPIO10 son seguros. ADC2 tiene restricciones con WiFi.
#define PIN_LM35        5    // GPIO5 — ADC1_CH4 — Vout amp. no inv. (K=5)
#define PIN_DIODO       4    // GPIO4 — ADC1_CH3 — Vout buffer diodo (K=1)

// I2C para OLED
#define PIN_SDA         41    // GPIO6 — SDA (I2C)
#define PIN_SCL         42    // GPIO7 — SCL (I2C)
#define SCREEN_WIDTH    128  // Ancho en píxeles
#define SCREEN_HEIGHT   32   // Alto en píxeles
#define OLED_RESET      -1   // Sin pin de reset (comparte reset con ESP32)
#define OLED_ADDR       0x3C // Dirección I2C del SSD1306


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 4 — CONSTANTES DEL SISTEMA
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

// ADC
#define ADC_BITS        12
#define ADC_MAX         4095.0f     // 2^12 - 1
#define VREF_PLUS       3.3f        // V — referencia positiva

// LM35 — circuito de acondicionamiento
//   Sensibilidad del LM35: 10 mV/°C = 0.01 V/°C
//   Ganancia amp. no inversor: K = 1 + RF/Ri = 1 + 40k/10k = 5
//   Factor combinado: K × S = 5 × 0.01 = 0.05 V/°C
//
//   Ecuación del circuito:
//     Vout = K × S × T = 0.05 × T  [V]
//     T = Vout / 0.05 = (ADC × Vref / 4095) / 0.05  [°C]
//
//   Ejemplo real:   T=25°C → Vout=1.25V → ADC≈1551
//                   T=20°C → Vout=1.00V → ADC≈1241
//                   T=30°C → Vout=1.50V → ADC≈1862
#define SENSIBILIDAD    0.01f       // V/°C (10 mV/°C)
#define GANANCIA_K      5.0f        // K = 1 + RF/Ri = 1 + 40k/10k
#define FACTOR_KS       0.05f       // K × S = 5 × 0.01  [V/°C]

// Resolución teórica del sistema LM35
//   ΔVx = Vref / ADC_MAX        = 3.3/4095  = 0.8059 mV  (resolución ADC)
//   ΔVs = ΔVx / K              = 0.8059/5  = 0.1612 mV  (referida al sensor)
//   ΔT  = ΔVs / Sensibilidad   = 0.1612/10 = 0.0161 °C
#define RESOLUCION_DVX  0.0008059f  // V  — resolución del ADC
#define RESOLUCION_DVS  0.0001612f  // V  — resolución referida al sensor
#define RESOLUCION_DT   0.0161f     // °C — resolución en temperatura

// Promedio de lecturas ADC para reducir ruido
#define N_MUESTRAS      128

// LittleFS — archivo CSV para datos experimentales del diodo
#define ARCHIVO_CALIB   "/calib_diodo.csv"

// Temporización (milisegundos)
#define INTERVALO_LECTURA   500
#define INTERVALO_OLED      1000    // ms — frecuencia de refresco OLED
#define INTERVALO_PAGINA    3000


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 5 — VARIABLES GLOBALES — LM35
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

int   g_lm35_adc   = 0;      // Valor crudo del ADC (0–4095)
float g_lm35_vout  = 0.0f;   // Voltaje post-amplificador [V]
float g_lm35_tempC = 0.0f;   // Temperatura [°C]
float g_lm35_tempF = 0.0f;   // Temperatura [°F]


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 6 — VARIABLES GLOBALES — DIODO
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

int   g_diodo_adc   = 0;       // Valor crudo ADC
float g_diodo_vout  = 0.0f;    // Voltaje leído por ADC (= VF, buffer K=1) [V]
float g_diodo_vf    = 0.0f;    // VF real del diodo [V]
float g_diodo_tempC = 0.0f;    // T calculada con ecuación experimental [°C]

// Regresión lineal: VF = m·T + b  (experimental, mínimos cuadrados)
float  g_reg_m         = 0.0f;
float  g_reg_b         = 0.0f;
bool   g_reg_lista     = false;   // true cuando hay ≥3 puntos
int    g_n_puntos      = 0;

// Acumuladores para cálculo de regresión
double g_sum_x  = 0.0, g_sum_y  = 0.0;
double g_sum_xy = 0.0, g_sum_x2 = 0.0;


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 7 — VARIABLES DE TEMPORIZACIÓN Y ESTADO
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

unsigned long g_t_lectura = 0;
unsigned long g_t_oled    = 0;
unsigned long g_t_pagina  = 0;
int           g_oled_pagina = 0;  // Página actual del OLED (0–3)


// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
//  SECCIÓN 8 — OBJETOS GLOBALES
// ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

WebServer        server(80);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);


// ════════════════════════════════════════════════════════════════
//  MÓDULO A — LECTURA Y CÁLCULO DE SENSORES
// ════════════════════════════════════════════════════════════════

// ──────────────────────────────────────────────────────────────
// Lee N_MUESTRAS del ADC y devuelve el promedio (reduce ruido)
// ──────────────────────────────────────────────────────────────
int leerADCPromedio(int pin) {
  long suma = 0;
  for (int i = 0; i < N_MUESTRAS; i++) {
    suma += analogRead(pin);
    delayMicroseconds(80);
  }
  return (int)(suma / N_MUESTRAS);
}

// ──────────────────────────────────────────────────────────────
// Convierte un valor ADC a voltaje real (V)
//   V = ADC × Vref / ADC_MAX
// ──────────────────────────────────────────────────────────────
float adcAVoltaje(int adc) {
  return ((float)adc * VREF_PLUS) / ADC_MAX;
}

// ──────────────────────────────────────────────────────────────
// LM35: convierte Vout del amplificador a temperatura [°C]
//
//   Cadena real del circuito:
//     LM35 → Buffer(K=1) → AmpNoInv(K=5) → ADC
//     Vout = K × S × T = 0.05 × T   →   T = Vout / 0.05
//
//   En función del ADC:
//     T = (ADC × Vref / ADC_MAX) / (K × S)
//     T = (ADC × 3.3) / (4095 × 0.05)
//
//   NOTA: El diferencial se reemplazó por buffer (restaba 0),
//   por lo que NO hay sustracción de offset de 20°C.
//   ADC=0 → T=0°C, no T=20°C.
// ──────────────────────────────────────────────────────────────
float calcularTemperaturaLM35(float vout) {
  return vout / FACTOR_KS;
}

// ──────────────────────────────────────────────────────────────
// DIODO: convierte VF a temperatura usando la regresión
//   Despejando T de VF = m·T + b  →  T = (VF − b) / m
// ──────────────────────────────────────────────────────────────
float calcularTemperaturaDiodo(float vf) {
  if (!g_reg_lista || fabsf(g_reg_m) < 1e-7f) return 0.0f;
  return (vf - g_reg_b) / g_reg_m;
}

// ──────────────────────────────────────────────────────────────
// Actualiza todas las lecturas y variables globales
// ──────────────────────────────────────────────────────────────
void actualizarSensores() {
  // ── LM35 ──────────────────────────────────────────────────
  //   T = Vout / (K × S) = Vout / 0.05
  g_lm35_adc   = leerADCPromedio(PIN_LM35);
  g_lm35_vout  = adcAVoltaje(g_lm35_adc);
  g_lm35_tempC = calcularTemperaturaLM35(g_lm35_vout);
  g_lm35_tempF = g_lm35_tempC * 9.0f / 5.0f + 32.0f;

  // ── DIODO ─────────────────────────────────────────────────
  //   Buffer (K=1): Vout_ADC = VF del diodo directamente
  //   NO se divide por K (el diodo no tiene amp. de ganancia)
  g_diodo_adc  = leerADCPromedio(PIN_DIODO);
  g_diodo_vout = adcAVoltaje(g_diodo_adc);
  g_diodo_vf   = g_diodo_vout;  // Buffer K=1 → VF = Vout

  if (g_reg_lista) {
    g_diodo_tempC = calcularTemperaturaDiodo(g_diodo_vf);
  }
}


// ════════════════════════════════════════════════════════════════
//  MÓDULO B — LITTLEFS: ALMACENAMIENTO DE CALIBRACIÓN DEL DIODO
// ════════════════════════════════════════════════════════════════

// ──────────────────────────────────────────────────────────────
// Guarda un par (T_LM35, VF_diodo) al final del CSV
// ──────────────────────────────────────────────────────────────
void guardarPunto(float temp_ref, float vf) {
  File f = LittleFS.open(ARCHIVO_CALIB, "a");
  if (!f) { Serial.println("[LittleFS] ERROR escritura"); return; }
  f.printf("%.6f,%.8f\n", temp_ref, vf);
  f.close();
  Serial.printf("[LittleFS] Guardado: T=%.4f°C, VF=%.6fV\n", temp_ref, vf);
}

// ──────────────────────────────────────────────────────────────
// Recalcula regresión lineal VF = m·T + b  (mínimos cuadrados)
// ──────────────────────────────────────────────────────────────
void recalcularRegresion() {
  File f = LittleFS.open(ARCHIVO_CALIB, "r");
  if (!f) return;

  g_sum_x = g_sum_y = g_sum_xy = g_sum_x2 = 0.0;
  g_n_puntos = 0;

  while (f.available()) {
    String linea = f.readStringUntil('\n');
    linea.trim();
    if (linea.length() == 0) continue;
    int coma = linea.indexOf(',');
    if (coma < 0) continue;

    float t  = linea.substring(0, coma).toFloat();
    float vf = linea.substring(coma + 1).toFloat();

    g_sum_x  += t;
    g_sum_y  += vf;
    g_sum_xy += (double)t * vf;
    g_sum_x2 += (double)t * t;
    g_n_puntos++;
  }
  f.close();

  if (g_n_puntos >= 3) {
    double denom = (double)g_n_puntos * g_sum_x2 - g_sum_x * g_sum_x;
    if (fabs(denom) > 1e-10) {
      g_reg_m = (float)(((double)g_n_puntos * g_sum_xy - g_sum_x * g_sum_y) / denom);
      g_reg_b = (float)((g_sum_y - (double)g_reg_m * g_sum_x) / g_n_puntos);
      g_reg_lista = true;
      Serial.printf("[Regresión] VF = %.6f·T + %.6f  (n=%d)\n", g_reg_m, g_reg_b, g_n_puntos);
    }
  } else {
    g_reg_lista = false;
  }
}

// ──────────────────────────────────────────────────────────────
// Borra el archivo de calibración y reinicia acumuladores
// ──────────────────────────────────────────────────────────────
void borrarCalibracion() {
  LittleFS.remove(ARCHIVO_CALIB);
  g_sum_x = g_sum_y = g_sum_xy = g_sum_x2 = 0.0;
  g_n_puntos = 0;
  g_reg_lista = false;
  g_reg_m = 0.0f;
  g_reg_b = 0.0f;
  Serial.println("[LittleFS] Calibración borrada");
}


// ════════════════════════════════════════════════════════════════
//  MÓDULO C — OLED SSD1306 128×32: VISUALIZACIÓN LOCAL
//  4 páginas rotativas cada INTERVALO_PAGINA ms
//  Pág 0: T en °C y °F (LM35)
//  Pág 1: ADC, bits, Vref+, Vout
//  Pág 2: Resolución del sistema
//  Pág 3: VF y T del diodo
// ════════════════════════════════════════════════════════════════

void actualizarOLED() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  switch (g_oled_pagina) {

    // ── Página 0: Temperatura LM35 ────────────────────────────
    case 0:
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.print("LM35 Sensor");
      // Temperatura (Res: 0.016 C) -> 2 decimales es correcto
      display.setTextSize(2);
      display.setCursor(0, 12);
      display.print(g_lm35_tempC, 2);
      display.setTextSize(1);
      display.print(" C");
      // Fahrenheit
      display.setCursor(85, 24);
      display.print(g_lm35_tempF, 1);
      display.print("F");
      break;

    // ── Página 1: ADC, bits, Vref+, Vout ──────────────────────
    case 1:
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.print("ADC:");
      display.print(g_lm35_adc);
      display.print("  n=12bits");

      display.setCursor(0, 12);
      display.print("Vref+=3.3V");

      display.setCursor(0, 24);
      display.print("Vout=");
      display.print(g_lm35_vout, 4);
      display.print("V");
      break;

    // ── Página 2: Resolución ──────────────────────────────────
    case 2:
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.print("-- Resolucion --");

      display.setCursor(0, 12);
      display.print("dT  = 0.0161 C");

      display.setCursor(0, 24);
      display.print("dVs = 0.161 mV");
      break;

    // ── Página 3: Diodo ───────────────────────────────────────
    case 3:
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.print("Diodo VF:");

      display.setTextSize(2);
      display.setCursor(0, 12);
      display.print(g_diodo_vf, 4); // Cambio de 1 bit visible en el 4to decimal
      display.setTextSize(1);
      display.print(" V");

      display.setCursor(0, 24);
      if (g_reg_lista) {
        display.print("T=");
        display.print(g_diodo_tempC, 2);
        display.print("C  n=");
        display.print(g_n_puntos);
      } else {
        display.print("Cal:");
        display.print(g_n_puntos);
        display.print("/3 pts");
      }
      break;
  }

  display.display();
}


// ════════════════════════════════════════════════════════════════
//  MÓDULO D — WEBSERVER: PÁGINAS Y ENDPOINTS
// ════════════════════════════════════════════════════════════════

// ──────────────────────────────────────────────────────────────
// GET /  →  Dashboard HTML completo
// ──────────────────────────────────────────────────────────────
void handleRoot() {
  String html = R"rawhtml(
<!DOCTYPE html><html lang='es'>
<head>
<meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'>
<title>Lab Sensores — ESP32-S3</title>
<style>
:root{--bg:#0d1117;--s:#161b22;--s2:#1c2333;--b:#30363d;--a:#00e5a0;--a2:#4dd0fa;--a3:#ff7b72;--gold:#d29922;--t:#e6edf3;--tm:#8b949e;--td:#484f58}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--t);font-family:'Courier New',monospace;font-size:13px;min-height:100vh}
body::before{content:'';position:fixed;inset:0;background-image:linear-gradient(rgba(0,229,160,.025)1px,transparent 1px),linear-gradient(90deg,rgba(0,229,160,.025)1px,transparent 1px);background-size:40px 40px;pointer-events:none;z-index:0}
header{position:relative;z-index:1;padding:1.5rem 1rem;text-align:center;border-bottom:1px solid var(--b);background:linear-gradient(180deg,rgba(0,229,160,.06)0%,transparent 100%)}
h1{font-size:1.5rem;color:var(--a);letter-spacing:.06em}
.sub{color:var(--tm);font-size:.75rem;margin-top:.3rem}
main{position:relative;z-index:1;max-width:1100px;margin:0 auto;padding:.8rem}
.grid-2{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:1px;background:var(--b)}
.card{background:var(--s);padding:1rem}
.card-h{display:flex;align-items:center;gap:.5rem;margin-bottom:.8rem;padding-bottom:.6rem;border-bottom:1px solid var(--b)}
.dot{width:7px;height:7px;border-radius:50%}
.dg{background:var(--a)}.db{background:var(--a2)}.dr{background:var(--a3)}.dgold{background:var(--gold)}
h2{font-size:.8rem;letter-spacing:.12em;text-transform:uppercase;color:var(--t)}
.big{font-size:2rem;font-weight:700;line-height:1.1}
.cg{color:var(--a)}.cb{color:var(--a2)}.cr{color:var(--a3)}.cgold{color:var(--gold)}
.unit{font-size:.75rem;color:var(--tm);margin-left:.25rem}
.row{display:flex;justify-content:space-between;align-items:center;padding:.35rem 0;border-bottom:1px solid var(--b)}
.row:last-child{border:none}
.rl{color:var(--tm);font-size:.72rem;text-transform:uppercase;letter-spacing:.05em}
.rv{color:var(--t);font-size:.85rem}
.tag{display:inline-block;font-size:.65rem;padding:1px 7px;border-radius:10px;margin-left:.3rem;vertical-align:middle}
.tg{background:rgba(0,229,160,.12);color:var(--a);border:1px solid rgba(0,229,160,.25)}
.tb{background:rgba(77,208,250,.12);color:var(--a2);border:1px solid rgba(77,208,250,.25)}
.eq{background:rgba(0,229,160,.05);border:1px solid rgba(0,229,160,.2);border-left:3px solid var(--a);padding:.5rem .8rem;border-radius:0 6px 6px 0;font-size:.78rem;margin:.5rem 0;line-height:1.6}
.eq.b{background:rgba(77,208,250,.05);border-color:rgba(77,208,250,.2);border-left-color:var(--a2)}
.btn{padding:.45rem 1rem;border:none;border-radius:5px;cursor:pointer;font-family:inherit;font-size:.78rem;letter-spacing:.04em;transition:opacity .2s;margin:.2rem}
.btn:hover{opacity:.75}
.btng{background:rgba(0,229,160,.12);color:var(--a);border:1px solid rgba(0,229,160,.3)}
.btnb{background:rgba(77,208,250,.12);color:var(--a2);border:1px solid rgba(77,208,250,.3)}
.btnr{background:rgba(255,123,114,.12);color:var(--a3);border:1px solid rgba(255,123,114,.3)}
.stok{background:rgba(0,229,160,.12);color:var(--a);padding:2px 8px;border-radius:4px;font-size:.7rem}
.stw{background:rgba(210,153,34,.12);color:var(--gold);padding:2px 8px;border-radius:4px;font-size:.7rem}
#chart-wrap{position:relative;height:200px;border-left:1.5px solid var(--b);border-bottom:1.5px solid var(--b);margin:1rem 0 .5rem}
canvas{width:100%!important;height:100%!important}
.full{grid-column:1/-1}
.upd{position:fixed;bottom:.8rem;right:.8rem;background:var(--s);border:1px solid var(--b);padding:.3rem .7rem;border-radius:16px;font-size:.65rem;color:var(--tm);z-index:10}
</style>
</head>
<body>
<header>
  <h1>&#9881; Práctica #1 — Resolución de Sensores</h1>
  <p class='sub'>Universidad de Antioquia · Bioingeniería · ESP32-S3 · ADC 12 bits · Vref+ = 3.3 V · Rango: 20–30 °C</p>
</header>
<main>
<div class='grid-2' style='margin-bottom:1px'>
  <div class='card'>
    <div class='card-h'><span class='dot dg'></span><h2>Circuito A — Sensor LM35</h2></div>
    <div class='big cg' id='c_tc'>--</div><span class='unit'>°C</span>&nbsp;&nbsp;
    <span class='big cg' style='font-size:1.3rem' id='c_tf'>--</span><span class='unit'>°F</span>
    <div style='margin-top:.8rem'>
      <div class='row'><span class='rl'>ADC (raw)</span><span class='rv' id='c_adc'>--</span></div>
      <div class='row'><span class='rl'>Vout amplificador</span><span class='rv' id='c_vo'>-- V</span></div>
      <div class='row'><span class='rl'>Bits (n)</span><span class='rv'>12 <span class='tag tg'>12 bits</span></span></div>
      <div class='row'><span class='rl'>Vref+</span><span class='rv'>3.300 V</span></div>
      <div class='row'><span class='rl'>Ganancia K</span><span class='rv'>5 &nbsp;(RF=40k, Ri=10k)</span></div>
      <div class='row'><span class='rl'>Resolución dVx</span><span class='rv cgold'>0.8059 mV</span></div>
      <div class='row'><span class='rl'>Resolución dVs</span><span class='rv cgold'>0.1612 mV</span></div>
      <div class='row'><span class='rl'>Resolución dT</span><span class='rv cg' style='font-weight:700'>0.0161 °C</span></div>
    </div>
    <div class='eq'>
      Vout = K × S × T = 0.05·T &ensp;[V]<br>
      T = Vout / 0.05 = (ADC × 3.3) / (4095 × 0.05) &ensp;[°C]
    </div>
  </div>
  <div class='card'>
    <div class='card-h'><span class='dot db'></span><h2>Circuito B — Sensor Diodo</h2></div>
    <div class='big cb' id='d_vf'>--</div><span class='unit'>V (VF diodo)</span>
    <div style='margin-top:.2rem;font-size:1.2rem' class='cb' id='d_tc'>--<span class='unit'>°C (experimental)</span></div>
    <div style='margin-top:.8rem'>
      <div class='row'><span class='rl'>ADC (raw)</span><span class='rv' id='d_adc'>--</span></div>
      <div class='row'><span class='rl'>Vout buffer</span><span class='rv' id='d_vo'>-- V</span></div>
      <div class='row'><span class='rl'>R polarización</span><span class='rv'>2.7 k → IF ~ 1 mA</span></div>
      <div class='row'><span class='rl'>Estado calibración</span><span id='d_st' class='stw'>Pendiente</span></div>
      <div class='row'><span class='rl'>Puntos registrados</span><span class='rv' id='d_np'>0 / 3 mín.</span></div>
      <div class='row'><span class='rl'>Pendiente m</span><span class='rv' id='d_m'>-- V/°C</span></div>
      <div class='row'><span class='rl'>Intercepto b</span><span class='rv' id='d_b'>-- V</span></div>
    </div>
    <div class='eq b' id='d_eq'>VF(T) = m·T + b &nbsp;&#8592; ecuación experimental</div>
  </div>
</div>
<div class='grid-2' style='background:var(--b)'>
  <div class='card full'>
    <div class='card-h'><span class='dot db'></span><h2>Gráfica VF vs T — Diodo (experimental)</h2></div>
    <div id='chart-wrap'><canvas id='cv'></canvas></div>
    <div>
      <button class='btn btng' onclick='registrar()'>+ Registrar punto actual</button>
      <button class='btn btnb' onclick='window.open("/api/csv","_blank")'>Descargar CSV</button>
      <button class='btn btnr' onclick='borrar()'>Borrar calibración</button>
    </div>
    <div id='lista' style='margin-top:.6rem;max-height:120px;overflow-y:auto;font-size:.72rem;color:var(--tm)'></div>
  </div>
</div>
</main>
<div class='upd'>Auto-actualiza 1s &nbsp;|&nbsp; <span id='hora'>--</span></div>
<script>
let ptsT=[],ptsVF=[],datos={};
async function fetch_datos(){try{const r=await fetch('/api/datos');datos=await r.json();actualizar(datos);if(datos.puntos){ptsT=datos.puntos.map(p=>p[0]);ptsVF=datos.puntos.map(p=>p[1]);}grafica();}catch(e){}}
function actualizar(d){set('c_tc',d.lm35_c.toFixed(3));set('c_tf',d.lm35_f.toFixed(2));set('c_adc',d.lm35_adc);set('c_vo',d.lm35_v.toFixed(4)+' V');set('d_vf',d.d_vf.toFixed(4));set('d_adc',d.d_adc);set('d_vo',d.d_vo.toFixed(4)+' V');set('d_np',d.d_pts+' / 3 mín.');set('d_m',d.d_m.toFixed(6)+' V/°C');set('d_b',d.d_b.toFixed(6)+' V');if(d.d_calib){set('d_tc',d.d_tc.toFixed(3)+'<span class="unit">°C</span>');gel('d_st').textContent='OK';gel('d_st').className='stok';set('d_eq','VF(T) = '+d.d_m.toFixed(5)+'·T + '+d.d_b.toFixed(5));}else{gel('d_st').textContent='Necesita >=3 puntos';gel('d_st').className='stw';}gel('hora').textContent=new Date().toLocaleTimeString();if(d.puntos&&d.puntos.length>0){let h='<b style="color:var(--tm)">Puntos registrados:</b><br>';d.puntos.slice().reverse().forEach((p,i)=>{h+='<div>#'+(d.puntos.length-i)+' T='+p[0].toFixed(3)+'°C VF='+p[1].toFixed(4)+'V</div>';});gel('lista').innerHTML=h;}}
function gel(id){return document.getElementById(id);}
function set(id,v){const e=gel(id);if(e)e.innerHTML=v;}
function grafica(){const cv=gel('cv'),wrap=gel('chart-wrap');cv.width=wrap.clientWidth;cv.height=wrap.clientHeight;const ctx=cv.getContext('2d');ctx.clearRect(0,0,cv.width,cv.height);if(ptsT.length<1){ctx.fillStyle='#484f58';ctx.font='12px Courier New';ctx.fillText('Registra puntos calentando/enfriando el diodo con el LM35 como referencia',16,cv.height/2);return;}const pad={l:52,r:16,t:16,b:28};const W=cv.width-pad.l-pad.r,H=cv.height-pad.t-pad.b;const minT=Math.min(...ptsT)-0.3,maxT=Math.max(...ptsT)+0.3;const minV=Math.min(...ptsVF)-0.003,maxV=Math.max(...ptsVF)+0.003;const tx=t=>pad.l+(t-minT)/(maxT-minT)*W;const ty=v=>pad.t+(1-(v-minV)/(maxV-minV))*H;ctx.strokeStyle='#30363d';ctx.lineWidth=1;for(let i=0;i<=4;i++){const y=pad.t+(H/4)*i;ctx.beginPath();ctx.moveTo(pad.l,y);ctx.lineTo(pad.l+W,y);ctx.stroke();const v=maxV-(maxV-minV)*(i/4);ctx.fillStyle='#484f58';ctx.font='9px Courier New';ctx.textAlign='right';ctx.fillText(v.toFixed(4),pad.l-3,y+4);}[minT,((minT+maxT)/2).toFixed(1),maxT].forEach((t,i)=>{const x=pad.l+W/2*i;ctx.fillStyle='#484f58';ctx.font='9px Courier New';ctx.textAlign='center';ctx.fillText(parseFloat(t).toFixed(1)+'°C',x,pad.t+H+18);});if(datos.d_calib){const m=datos.d_m,b=datos.d_b;ctx.strokeStyle='rgba(0,229,160,0.35)';ctx.lineWidth=1.5;ctx.setLineDash([5,4]);ctx.beginPath();ctx.moveTo(tx(minT),ty(m*minT+b));ctx.lineTo(tx(maxT),ty(m*maxT+b));ctx.stroke();ctx.setLineDash([]);}ctx.strokeStyle='#4dd0fa';ctx.lineWidth=1.5;ctx.beginPath();ptsT.forEach((t,i)=>i===0?ctx.moveTo(tx(t),ty(ptsVF[i])):ctx.lineTo(tx(t),ty(ptsVF[i])));ctx.stroke();ptsT.forEach((t,i)=>{ctx.beginPath();ctx.arc(tx(t),ty(ptsVF[i]),4,0,Math.PI*2);ctx.fillStyle='#4dd0fa';ctx.fill();});}
async function registrar(){const r=await fetch('/api/registrar',{method:'POST'});const d=await r.json();alert('Punto registrado:\nT = '+d.t.toFixed(4)+' °C\nVF = '+d.vf.toFixed(6)+' V');fetch_datos();}
async function borrar(){if(!confirm('Borrar todos los datos de calibración?'))return;await fetch('/api/borrar',{method:'POST'});ptsT=[];ptsVF=[];alert('Calibración borrada.');fetch_datos();}
fetch_datos();setInterval(fetch_datos,1000);window.addEventListener('resize',grafica);
</script>
</body></html>
)rawhtml";
  server.send(200, "text/html; charset=utf-8", html);
}

// ──────────────────────────────────────────────────────────────
// GET /api/datos  →  JSON con todos los valores en tiempo real
// ──────────────────────────────────────────────────────────────
void handleApiDatos() {
  // Leer puntos del CSV para incluirlos en el JSON
  String puntos_json = "[";
  File f = LittleFS.open(ARCHIVO_CALIB, "r");
  bool primero = true;
  if (f) {
    while (f.available()) {
      String linea = f.readStringUntil('\n');
      linea.trim();
      if (linea.length() == 0) continue;
      int coma = linea.indexOf(',');
      if (coma < 0) continue;
      if (!primero) puntos_json += ",";
      puntos_json += "[" + linea.substring(0, coma) + "," + linea.substring(coma + 1) + "]";
      primero = false;
    }
    f.close();
  }
  puntos_json += "]";

  String json = "{";
  json += "\"lm35_adc\":"  + String(g_lm35_adc)           + ",";
  json += "\"lm35_c\":"    + String(g_lm35_tempC, 6)       + ",";
  json += "\"lm35_f\":"    + String(g_lm35_tempF, 6)       + ",";
  json += "\"lm35_v\":"    + String(g_lm35_vout, 6)        + ",";
  json += "\"d_adc\":"     + String(g_diodo_adc)           + ",";
  json += "\"d_vf\":"      + String(g_diodo_vf, 6)         + ",";
  json += "\"d_vo\":"      + String(g_diodo_vout, 6)       + ",";
  json += "\"d_tc\":"      + String(g_diodo_tempC, 6)      + ",";
  json += "\"d_pts\":"     + String(g_n_puntos)            + ",";
  json += "\"d_m\":"       + String(g_reg_m, 8)            + ",";
  json += "\"d_b\":"       + String(g_reg_b, 8)            + ",";
  json += String("\"d_calib\":") + (g_reg_lista ? "true" : "false") + ",";
  json += "\"puntos\":"    + puntos_json;
  json += "}";

  server.send(200, "application/json", json);
}

// ──────────────────────────────────────────────────────────────
// POST /api/registrar  →  Guarda el punto actual (T_LM35, VF)
// ──────────────────────────────────────────────────────────────
void handleApiRegistrar() {
  guardarPunto(g_lm35_tempC, g_diodo_vf);
  recalcularRegresion();
  String json = "{\"t\":" + String(g_lm35_tempC, 6) +
                ",\"vf\":" + String(g_diodo_vf, 6)  +
                ",\"pts\":" + String(g_n_puntos) + "}";
  server.send(200, "application/json", json);
}

// ──────────────────────────────────────────────────────────────
// GET /api/csv  →  Descarga el archivo CSV
// ──────────────────────────────────────────────────────────────
void handleApiCSV() {
  File f = LittleFS.open(ARCHIVO_CALIB, "r");
  if (!f) { server.send(404, "text/plain", "Sin datos"); return; }
  server.sendHeader("Content-Disposition", "attachment; filename=calib_diodo.csv");
  server.streamFile(f, "text/csv");
  f.close();
}

// ──────────────────────────────────────────────────────────────
// POST /api/borrar  →  Elimina el CSV de calibración
// ──────────────────────────────────────────────────────────────
void handleApiBorrar() {
  borrarCalibracion();
  server.send(200, "application/json", "{\"ok\":true}");
}


// ════════════════════════════════════════════════════════════════
//  SETUP — Configuración inicial del sistema
// ════════════════════════════════════════════════════════════════

void setup() {
  Serial.begin(115200);
  delay(600);
  Serial.println();
  Serial.println("+===========================================+");
  Serial.println("|  Práctica #1 — Resolución de Sensores     |");
  Serial.println("|  Universidad de Antioquia · Bioingeniería |");
  Serial.println("+===========================================+");

  // ── 1. Configurar ADC ──────────────────────────────────────
  analogReadResolution(ADC_BITS);
  analogSetAttenuation(ADC_11db);     // Rango 0–3.3V
  pinMode(PIN_LM35,  INPUT);
  pinMode(PIN_DIODO, INPUT);
  Serial.printf("[ADC] %d bits | Rango 0–%.1fV | LM35=GPIO%d | Diodo=GPIO%d\n",
                ADC_BITS, VREF_PLUS, PIN_LM35, PIN_DIODO);

  // ── 2. OLED SSD1306 128×32 ─────────────────────────────────
  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("[OLED] ERROR: No se encontró el display");
  } else {
    Serial.println("[OLED] Iniciado correctamente");
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);  display.print("Practica #1");
  display.setCursor(0, 12); display.print("Iniciando...");
  display.display();

  // ── 3. LittleFS ────────────────────────────────────────────
  if (!LittleFS.begin(true)) {
    Serial.println("[LittleFS] Fallo → formateando...");
    LittleFS.format();
    LittleFS.begin();
  }
  if (LittleFS.exists(ARCHIVO_CALIB)) {
    Serial.println("[LittleFS] Cargando calibración previa...");
    recalcularRegresion();
  }

  // ── 4. WiFi ────────────────────────────────────────────────
  display.clearDisplay();
  display.setCursor(0, 0);  display.print("Conectando WiFi");
  display.setCursor(0, 12); display.print(WIFI_SSID);
  display.display();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[WiFi] Conectando");

  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 60) {
    delay(500); Serial.print("."); intentos++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] OK → IP: " + WiFi.localIP().toString());
    display.clearDisplay();
    display.setCursor(0, 0);  display.print("WiFi OK!");
    display.setCursor(0, 12); display.print(WiFi.localIP().toString());
    display.display();
    delay(2500);
  } else {
    Serial.println("\n[WiFi] Sin conexión → solo LCD");
    display.clearDisplay();
    display.setCursor(0, 0);  display.print("Sin WiFi");
    display.setCursor(0, 12); display.print("Solo OLED activo");
    display.display();
    delay(2000);
  }

  // ── 5. Rutas del WebServer ─────────────────────────────────
  server.on("/",              HTTP_GET,  handleRoot);
  server.on("/api/datos",     HTTP_GET,  handleApiDatos);
  server.on("/api/registrar", HTTP_POST, handleApiRegistrar);
  server.on("/api/csv",       HTTP_GET,  handleApiCSV);
  server.on("/api/borrar",    HTTP_POST, handleApiBorrar);
  server.begin();
  Serial.println("[WebServer] Puerto 80 activo");

  display.clearDisplay();
  display.setCursor(0, 0);  display.print("Sistema listo!");
  display.setCursor(0, 12);
  if (WiFi.status() == WL_CONNECTED)
    display.print(WiFi.localIP().toString());
  else
    display.print("Sin red WiFi");
  display.display();
  delay(1500);
}


// ════════════════════════════════════════════════════════════════
//  LOOP PRINCIPAL — Ciclo de control del sistema
// ════════════════════════════════════════════════════════════════

void loop() {
  // ── Atender peticiones HTTP (no bloqueante) ────────────────
  server.handleClient();

  unsigned long ahora = millis();

  // ── Lectura de sensores ────────────────────────────────────
  if (ahora - g_t_lectura >= INTERVALO_LECTURA) {
    g_t_lectura = ahora;
    actualizarSensores();
    Serial.printf("[LM35]  ADC=%4d Vout=%.4fV T=%.4f°C %.4f°F\n",
                  g_lm35_adc, g_lm35_vout, g_lm35_tempC, g_lm35_tempF);
    Serial.printf("[DIODO] ADC=%4d Vf=%.6fV T_exp=%.4f°C Pts=%d Cal=%s\n",
                  g_diodo_adc, g_diodo_vf, g_diodo_tempC,
                  g_n_puntos, g_reg_lista ? "SI" : "NO");
  }

  // ── Cambio de página OLED ──────────────────────────────────
  if (ahora - g_t_pagina >= INTERVALO_PAGINA) {
    g_t_pagina = ahora;
    g_oled_pagina = (g_oled_pagina + 1) % 4;
  }

  // ── Refresco del OLED ──────────────────────────────────────
  if (ahora - g_t_oled >= INTERVALO_OLED) {
    g_t_oled = ahora;
    actualizarOLED();
  }
}

