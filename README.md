# 📟 BioSensor-Labs — Bioinstrumentación y sensores con ESP32-S3

![ESP32-S3](https://img.shields.io/badge/ESP32--S3-E7352C?style=flat&logo=espressif&logoColor=white) ![Arduino C++](https://img.shields.io/badge/Arduino%20C++-00979D?style=flat&logo=arduino&logoColor=white) ![BLE](https://img.shields.io/badge/BLE-0082FC?style=flat&logo=bluetooth&logoColor=white)

Laboratorios de **Introducción a la Bioinstrumentación** y del **Laboratorio de Sensores** (Bioingeniería UdeA).

## 🧪 Sensores
| Carpeta | Descripción |
|---|---|
| `sensores_P1_temperatura` | Medición de temperatura con análisis de **resolución**: servidor web, registro en LittleFS y OLED |
| `sensores_P2_fotointerruptores` | **Fotointerruptores** para conteo de repeticiones en rehabilitación (flexión), con perfiles de paciente guardados y comunicación **BLE** con una app móvil |

## 🔌 Introducción a la bioinstrumentación
| Carpeta | Descripción |
|---|---|
| `lab1_esp32`, `lab_primer_programa` | Primeros programas con el ESP32 |
| `ejemplo01_adc` | Lectura del **ADC de 12 bits** |
| `lab7_pwm`, `lab7_2_neopixel` | **PWM** y LED RGB direccionable |
| `lab8_oled_adc` | Adquisición con ADC, interrupciones y **OLED** |
| `lab8_remotexy`, `app_remotexy` | Control desde el celular con **RemoteXY** por WiFi |

## 🚀 Uso
Cada carpeta es un sketch de Arduino. En los que usan WiFi, reemplaza `TU_SSID`/`CAMBIAR` por los datos de tu red.

---

Hecho por [Juan Esteban Artunduaga](https://github.com/JuanEstebanAG) · Bioingeniería, Universidad de Antioquia.
