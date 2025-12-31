#include <U8glib.h>
#include <SPI.h>
#include <SD.h>
#include "ZMPT101B.h"

#define Z_PIN A0
#define CS_PIN 10
#define LOG_FILE "t.csv"

// Display (U8glib - modo antigo com buffer) 
U8GLIB_SSD1306_128X64 u8g(U8G_I2C_OPT_NONE);

//  Sensor 
ZMPT101B voltageSensor(Z_PIN);

// Configurações 
const float SENSOR_SENSITIVITY = 220.0;

// Número de amostras mantidas em RAM (ajuste se quiser mais; 50 é seguro no UNO)
#define MAX_SAMPLES 50

// Armazenamento em RAM das últimas medições
// Para economizar memória opcionalmente podemos usar 'int' com Vrms*100.
// Aqui usamos int para reduzir footprint (int = 2 bytes no AVR).
int measurements[MAX_SAMPLES];          // Vrms * 100
unsigned long timestamps[MAX_SAMPLES];  // millis()
int sampleCount = 0;

bool sdConnected = false;
bool oledConnected = false;

void setup() {
  Serial.begin(9600);
  delay(200);
  Serial.println(F("=== INICIALIZANDO SISTEMA ==="));

  // Sensor
  voltageSensor.setSensitivity(SENSOR_SENSITIVITY);

  // Inicializa SPI e SD
  SPI.begin();
  Serial.println(F("Iniciando SD..."));
  if (!SD.begin(CS_PIN)) {
    Serial.println(F("SD NAO CONECTADO"));
    sdConnected = false;
  } else {
    sdConnected = true;
    Serial.println(F("SD CONECTADO"));
    // Cria arquivo com cabeçalho se não existir
    if (!SD.exists(LOG_FILE)) {
      File f = SD.open(LOG_FILE, FILE_WRITE);
      if (f) {
        f.println(F("t(ms);Vrms"));
        f.close();
      }
    }
  }

  // Inicializa OLED (U8glib)
  u8g.firstPage();
  do {
    u8g.setFont(u8g_font_helvB12);
    u8g.drawStr(0, 30, "OLED TESTE");
  } while (u8g.nextPage());
  oledConnected = true;
  Serial.println(F("OLED OK"));

  Serial.println(F("=== SETUP CONCLUIDO ==="));
}

void loop() {
  // Mede Vrms (biblioteca)
  float Vrms = voltageSensor.getRmsVoltage(1);
  unsigned long t = millis();

  Serial.print(F("Vrms: "));
  Serial.print(Vrms, 2);
  Serial.println(F(" V"));

  // Armazena na memória circular (mantém últimas MAX_SAMPLES)
  if (sampleCount < MAX_SAMPLES) {
    measurements[sampleCount] = (int)(Vrms * 100.0); // salva como int *100
    timestamps[sampleCount] = t;
    sampleCount++;
  } else {
    // desloca para trás (descarta o mais antigo)
    for (int i = 0; i < MAX_SAMPLES - 1; i++) {
      measurements[i] = measurements[i + 1];
      timestamps[i] = timestamps[i + 1];
    }
    measurements[MAX_SAMPLES - 1] = (int)(Vrms * 100.0);
    timestamps[MAX_SAMPLES - 1] = t;
  }

  // Atualiza arquivo no SD regravando com as últimas amostras
  if (sdConnected) {
    // Remove e re-cria — simples e robusto para poucos registros
    SD.remove(LOG_FILE);
    File f = SD.open(LOG_FILE, FILE_WRITE);
    if (f) {
      f.println(F("t(ms);Vrms"));
      for (int i = 0; i < sampleCount; i++) {
        f.print(timestamps[i]);
        f.print(';');
        // escreve como float com 2 casas, reconvertendo
        float v = measurements[i] / 100.0;
        f.println(v, 2);
      }
      f.close();
    } else {
      Serial.println(F("Erro ao escrever no SD"));
      sdConnected = false;
    }
  }

  // Exibe no OLED usando U8glib (modo de página)
  if (oledConnected) {
    u8g.firstPage();
    do {
      u8g.setFont(u8g_font_helvB12);
      if (Vrms > 0.1) {
        char buf[16];
        dtostrf(Vrms, 5, 2, buf); // converte float para string
        u8g.setPrintPos(0, 30);
        u8g.print("Vrms: ");
        u8g.print(buf);
        u8g.print(" V");
      } else {
        u8g.drawStr(0, 30, "SEM SINAL");
      }
    } while (u8g.nextPage());
  }

  delay(1000);
}
