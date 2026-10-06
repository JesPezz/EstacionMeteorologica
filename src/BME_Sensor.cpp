#include "BME_Sensor.h"
#include "config.h"
#include <Preferences.h>
#include <EEPROM.h>
#include "led_task.h"
#include <bsec.h>

#define STATE_SAVE_PERIOD 360  // Intervalo en minutos (360 = 6 horas)
byte lastStoredAccuracy = 0xFF; // Valor inicial inválido
Preferences bsecPrefs;

// Implementa checkIaqSensorStatus, loadState, updateState, etc. (copiar código original)

// ⚠️ CRÍTICO: checkIaqSensorStatus() se llama en CADA vuelta de loop() mientras el
// BSEC no entregue medida nueva (SensorManager.cpp), y writeLog() escribe en SPIFFS.
// Antes, cada aviso repetido provocaba una escritura de flash por iteración.
// Solo se escribe cuando el código cambia.
static void reportarEstadoSensor(const char* prefijo, int estado) {
  output = prefijo + String(estado);
  Serial.println();
  Serial.println(output);
  Serial.println();
  writeLog(output);
}

void checkIaqSensorStatus(void)
{
  // Último código registrado; 0 = BSEC_OK/BME68X_OK = nada que avisar.
  static int ultimoBsEc = 0, ultimoBme68x = 0;

  if (iaqSensor.bsecStatus != BSEC_OK) {
    // Antes, todo código < BSEC_OK caía en un bucle infinito (for(;;)) que
    // congelaba loop() para siempre: morían en silencio el sensor y el MQTT
    // (solo el web server seguía respondiendo, porque corre en otra tarea).
    // El -2 (BSEC_E_DOSTEPS_VALUELIMITS) es hardware: el sensor de gas no da
    // señal válida. Reiniciar NO lo arregla (ya se reinició y volvió a -2),
    // así que reiniciar aquí solo convertiría el cuelgue en un bucle de boot.
    // Se avisa y se sigue operando con el resto de datos.
    if (iaqSensor.bsecStatus != ultimoBsEc) {
      ultimoBsEc = iaqSensor.bsecStatus;
      reportarEstadoSensor(iaqSensor.bsecStatus < BSEC_OK ? "BSEC error code : " : "BSEC warning code : ",
                           iaqSensor.bsecStatus);
    }
    if (iaqSensor.bsecStatus < BSEC_OK) signalLed(LED_ERROR);
  } else {
    ultimoBsEc = 0;
  }

  if (iaqSensor.bme68xStatus != BME68X_OK) {
    if (iaqSensor.bme68xStatus != ultimoBme68x) {
      ultimoBme68x = iaqSensor.bme68xStatus;
      reportarEstadoSensor(iaqSensor.bme68xStatus < BME68X_OK ? "BME68X error code : " : "BME68X warning code : ",
                           iaqSensor.bme68xStatus);
    }
    if (iaqSensor.bme68xStatus < BME68X_OK) signalLed(LED_ERROR);
  } else {
    ultimoBme68x = 0;
  }
}

void printHexDump(const uint8_t* data, size_t size, uint8_t bytesPerLine = 16) {
  for (size_t i = 0; i < size; i += bytesPerLine) {
    // Dirección
    Serial.printf("%04X: ", i);
    
    // Bytes en HEX
    for (size_t j = 0; j < bytesPerLine; j++) {
      if (i + j < size) {
        Serial.printf("%02X ", data[i + j]);
      } else {
        Serial.print("   ");
      }
    }
    
    // Caracteres ASCII (si son imprimibles)
    Serial.print(" ");
    for (size_t j = 0; j < bytesPerLine; j++) {
      if (i + j < size) {
        uint8_t c = data[i + j];
        Serial.write((c >= 32 && c <= 126) ? c : '.');
      }
    }
    Serial.println();
    if (i + bytesPerLine >= size) break;
  }
}

void loadState() {
  Serial.printf("🧠 Heap ANTES de loadState (NVS): %u bytes\n", ESP.getFreeHeap());
  bsecPrefs.begin("bsec_data", true); // Modo lectura
  
  if (bsecPrefs.isKey("state")) {
      size_t stateSize = bsecPrefs.getBytes("state", bsecState, BSEC_MAX_STATE_BLOB_SIZE);
      if (stateSize == BSEC_MAX_STATE_BLOB_SIZE) {
          Serial.println("\n✅ Estado de calibración cargado desde NVS");
          Serial.printf("📦 Tamaño: %d bytes\n", stateSize);
          Serial.println("📝 Primeros 32 bytes (hexdump):");
          printHexDump(bsecState, 32); // Muestra solo los primeros 32 bytes
          writeLog("✅ Estado de calibración cargado desde NVS, tamaño: " + String(stateSize) + " bytes");
          iaqSensor.setState(bsecState);  // Aplica el estado directamente
          Serial.println("✅ Estado aplicado al sensor BSEC");
          writeLog("✅ Estado aplicado al sensor BSEC");
          checkIaqSensorStatus();
      } else {
          Serial.printf("⚠ Tamaño incorrecto: %d (esperado %d)\n", stateSize, BSEC_MAX_STATE_BLOB_SIZE);
          writeLog("⚠ Tamaño incorrecto al cargar estado de NVS: " + String(stateSize));
      }
  } else {
      Serial.println("⚠ No hay estado guardado en NVS. Iniciando calibración desde cero.");
      writeLog("⚠ No hay estado guardado en NVS. Iniciando calibración desde cero.");
  }
  
  bsecPrefs.end();
  Serial.printf("🧠 Heap DESPUÉS de loadState (NVS): %u bytes\n", ESP.getFreeHeap());
}

void updateState() { // <--- SIN "BME_Sensor::"
    // Si el algoritmo BSEC falló, el blob de estado que devuelve getState() es basura:
    // guardarlo envenena la calibración al volver a cargarlo en el próximo arranque.
    // Con un sensor de gas roto (-2) la Regla 1 de abajo (precisión 0) dispara un guardado
    // en cada vuelta, y era justo ahí donde el dispositivo se quedaba colgado sin
    // volver a registrar ni el heap-log de 30 s ni un solo paquete MQTT.
    // No se toca la máquina de estados del BSEC mientras esté en error.
    if (iaqSensor.bsecStatus != BSEC_OK) {
        static bool avisado = false;
        if (!avisado) {
            avisado = true;
            Serial.printf("⚠️ BSEC en error (%d): no se guarda el estado.\n", iaqSensor.bsecStatus);
            writeLog("⚠️ BSEC en error (" + String(iaqSensor.bsecStatus) + "): estado no guardado");
        }
        return;
    }

    bool shouldUpdate = false;
    byte currentAccuracy = iaqSensor.iaqAccuracy;
    unsigned long now = millis();

    // Variables estáticas para recordar tiempos entre guardados
    static unsigned long lastPeriodicSave = 0; 
    static unsigned long lastSuccessfulSave = 0; // NEW: timestamp of last successful NVS write
    const unsigned long SAVE_COOLDOWN_MS = 15UL * 60UL * 1000UL; // 15 minutos

    unsigned long intervalMs = STATE_SAVE_PERIOD * 60000UL; // Periodic save interval

    // --- Regla 1: Si la precisión cae a 0 => guardar inmediatamente (critico)
    if (currentAccuracy == 0 && currentAccuracy != lastStoredAccuracy) {
        shouldUpdate = true;
        Serial.printf("\n🔻 Precisión caída a 0 (de %d). Forzando guardado inmediato.\n", lastStoredAccuracy);
    }

    // --- Regla 2: Guardar al cambiar precisión, pero respetando cooldown de 15 minutos
    else if (currentAccuracy != lastStoredAccuracy && (now - lastSuccessfulSave >= SAVE_COOLDOWN_MS)) {
        // Evitar guardar solo por fluctuaciones rápidas (por ejemplo 2<->3) gracias al cooldown
        shouldUpdate = true;
        Serial.printf("\n🔄 Cambio de precisión %d -> %d (cooldown OK).\n", lastStoredAccuracy, currentAccuracy);
    }

    // --- Regla 3: Guardado periódico (ej. cada 6 horas) si no hemos guardado recientemente
    else if (currentAccuracy >= 3 && (intervalMs > 0) && (now - lastPeriodicSave >= intervalMs)) {
        // Además aseguramos no escribir más de lo razonable: respetar cooldown
        if (now - lastSuccessfulSave >= SAVE_COOLDOWN_MS) {
            shouldUpdate = true;
            Serial.println("\n⏰ Guardado periódico programado (Intervalo cumplido y cooldown OK)");
        } else {
            Serial.println("\n⏰ Guardado periódico pendiente, pero en cooldown. Se pospone para evitar escrituras repetitivas.");
        }
    }

    // Ejecutar el guardado si es necesario
    if (shouldUpdate) {
      Serial.printf("🧠 Heap ANTES de updateState (NVS): %u bytes\n", ESP.getFreeHeap());
      iaqSensor.getState(bsecState);
      checkIaqSensorStatus();

      Serial.println("💾 Guardando estado actual:");
      Serial.printf("🔢 Precisión: %d\n", currentAccuracy);
      Serial.println("📝 Primeros 32 bytes a guardar:");
      printHexDump(bsecState, 32);
      writeLog("💾 Guardando estado actual, precisión: " + String(currentAccuracy));

      bsecPrefs.begin("bsec_data", false);
      bool saveResult = bsecPrefs.putBytes("state", bsecState, BSEC_MAX_STATE_BLOB_SIZE);
      bsecPrefs.end();

      if (saveResult) {
          Serial.println("✅ Guardado en NVS exitoso");
          writeLog("✅ Guardado en NVS exitoso, tamaño: " + String(BSEC_MAX_STATE_BLOB_SIZE) + " bytes");
          lastSuccessfulSave = now;           // Actualizamos tiempo del último guardado exitoso
          lastPeriodicSave = now;            // Reiniciamos contador periódico
          lastStoredAccuracy = currentAccuracy; // Actualizamos estado conocido solo tras guardado exitoso
      } else {
          Serial.println("❌ Error al guardar en NVS");
          writeLog("❌ Error al guardar estado en NVS");
      }
  }
  Serial.printf("🧠 Heap DESPUÉS de updateState (NVS): %u bytes\n", ESP.getFreeHeap());
}
