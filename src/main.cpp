#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <time.h>
#include <EEPROM.h>
#include <esp_ota_ops.h>
#include <vector>
#include <ThingSpeak.h>
#include "config.h"
#include "BME_Sensor.h"
#include "WiFiManager.h"
#include "TimeManager.h"
//#include <bme68xLibrary.h>
#include "web_server.h"

#include <bsec.h>
#include "SensorManager.h"
#include "ota_update.h"
#include "esp_ota_ops.h"
#include "led_task.h"
#include "notifications.h"
#include "web_server.h"
#include <freertos/timers.h>
#include "MQTTManager.h"
#include "MQTTCommands.h"
#include "led_task.h"
#include "OfflineManager.h"
#include "VoltageMonitor.h"
#include "esp_system.h" // Para diagnosticar motivo de reinicio
#include "VoltageMonitor.h"
#include "PowerMonitor.h"

// En main.cpp (variables globales o estáticas)
int lastProcessedHour = -1; 
unsigned long backlogWaitTime = 0;
bool backlogReady = false;
int lastProcessedMinute = -1; // Variable auxiliar para pruebas


void setup() {
  
  EEPROM.begin(BSEC_MAX_STATE_BLOB_SIZE + 1);
  Serial.begin(115200);

  // 🛡️ Sin esto el bootloader devuelve la placa al firmware anterior en el primer
  // reinicio tras un OTA (la app queda en PENDING_VERIFY) y los parches no se aplican.
  esp_ota_mark_app_valid_cancel_rollback();

  // Inicializaciones RTOS críticas: asegurar mutex/colas antes de cualquier tarea/callback
  initSensorMutex();
  setupLedTask();
  initSSETimer();

  // --- Diagnóstico de motivo del último reinicio (nuevo)
  esp_reset_reason_t reset_reason = esp_reset_reason();
  String reasonStr = "unknown";
  switch (reset_reason) {
    case ESP_RST_PANIC: reasonStr = "Panic/Crash"; break;
    case ESP_RST_WDT: reasonStr = "Watchdog Timer"; break;
    case ESP_RST_BROWNOUT: reasonStr = "Brownout (caída de voltaje)"; break;
    case ESP_RST_EXT: reasonStr = "Reset externo"; break;
    case ESP_RST_SW: reasonStr = "Reset por software"; break;
    case ESP_RST_DEEPSLEEP: reasonStr = "Wake from deep sleep"; break;
    default: reasonStr = String((int)reset_reason);
  }
  Serial.printf("🔁 Motivo del último reinicio: %s\n", reasonStr.c_str());
  writeLog("🔁 Motivo del último reinicio: " + reasonStr);

  if(!SPIFFS.begin(true)) {
    Serial.println("Error al montar SPIFFS");
    writeLog("❌ Error al montar SPIFFS");
    delay(1000);
    ESP.restart();
  }
  Serial.println();
  Serial.println("SPIFFS montado correctamente");

  // Test de escritura SPIFFS
File testFile = SPIFFS.open("/test.txt", FILE_WRITE);
if (!testFile) {
  Serial.println("¡Error crítico! SPIFFS no permite escritura");
  writeLog("❌ ¡Error crítico! SPIFFS no permite escritura");
} else {
  testFile.println("Prueba");
  testFile.close();
  SPIFFS.remove("/test.txt");
}

  testFlash();


// // Prueba de logging con marca de tiempo
//     writeLog("=================================");
//     writeLog("    Prueba de sistema de logs    ");
//     writeLog("Fecha: " + getDateTimeString());
//     writeLog("=================================");

//     // Verificar si se escribió correctamente
//     if(SPIFFS.exists(LOG_FILE)) {
//         File logFile = SPIFFS.open(LOG_FILE, "r");
//         Serial.println("Contenido del log:");
//         while(logFile.available()) {
//             Serial.write(logFile.read());
//         }
//         logFile.close();
//     } else {
//         Serial.println("No se creó el archivo de log");
//     }

//     Serial.println("=== Prueba de SPIFFS ===");
// File file = SPIFFS.open(LOG_FILE, "r");
// if(file){
//     Serial.printf("Tamaño del log: %d bytes\n", file.size());
//     file.close();
// } else {
//     Serial.println("¡No se pudo abrir el archivo!");
// }


   // Verifica espacio libre
   size_t total = SPIFFS.totalBytes();
   size_t used = SPIFFS.usedBytes();
   Serial.printf("SPIFFS: %d/%d bytes usados\n", used, total);
  writeLog("SPIFFS: " + String(used) + "/" + String(total) + " bytes usados");
   
   if (total - used < 250000) { // 250KB mínimo recomendado
    Serial.println("Espacio insuficiente en SPIFFS");
    writeLog("❌ Espacio insuficiente en SPIFFS");
    return;
  }
  
  loadConfig();

  // ✅ Confirmación temprana OTA (Fail-Safe): si se arrancó una imagen recién
  // instalada (PENDING_VERIFY), confirmarla de inmediato, ANTES de cualquier
  // llamada de red/sensor (sendTelegramMessage, checkForUpdates...) que pueda
  // colgar la imagen sin confirmar y hacer que el bootloader la revierta.
  const esp_partition_t* runningPart = esp_ota_get_running_partition();
  esp_ota_img_states_t otaState;
  if (esp_ota_get_state_partition(runningPart, &otaState) == ESP_OK && otaState == ESP_OTA_IMG_PENDING_VERIFY) {
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.println("✅ Firmware verificado: imagen OTA confirmada como válida (confirmación temprana).");
      writeLog("✅ Firmware verificado: imagen OTA confirmada como válida (confirmación temprana).");
  }

  // Cargar Modo Prueba (Canal Beta) al iniciar el sistema
  bool modoPruebaActivo = getTestMode();
  Serial.printf("⚙️ Canal de actualización cargado: %s\n", modoPruebaActivo ? "BETA (Pre-releases)" : "ESTABLE (Latest)");

  setupMQTT();
   // Inicializar control de cheques de actualización
  lastUpdateCheck = millis();

  // Definir el nombre del código y la ubicación
  Serial.println();
  Serial.print("Version: ");
  Serial.print(nombreCodigo);
  Serial.print(" ");
  Serial.println(version);
  Serial.println("Ubicacion: " + config.location);
   
   
  printWiFiNetwork();
  Serial.println();
   
  esp_partition_t *runningPartition = (esp_partition_t *)esp_ota_get_running_partition();
  Serial.printf("🔍 Ejecutando desde la partición: %s\n", runningPartition->label);
  
  // Obtener el tamaño total de la Flash
  Serial.printf("📦 Tamaño total de la Flash: %u bytes (%.2f MB)\n", ESP.getFlashChipSize(), ESP.getFlashChipSize() / (1024.0 * 1024.0));
  
  // Obtener el tamaño de la partición OTA
  Serial.printf("📦 Tamaño de la partición actual: %u bytes (%.2f MB)\n", ESP.getSketchSize(), ESP.getSketchSize() / (1024.0 * 1024.0));
  Serial.printf("📦 Espacio libre para OTA: %u bytes (%.2f MB)\n", ESP.getFreeSketchSpace(), ESP.getFreeSketchSpace() / (1024.0 * 1024.0));
  startAPMode();
  startWebServer();
  Serial.println();
  iaqSensor.begin(BME68X_I2C_ADDR_LOW, Wire);
  setupBsecSensor();
  setupPowerMonitor();
  Serial.println();

  output = "\nBSEC library version " + String(iaqSensor.version.major) + "." + String(iaqSensor.version.minor) + "." + String(iaqSensor.version.major_bugfix) + "." + String(iaqSensor.version.minor_bugfix);
  Serial.println(output);
  Serial.println();

initWiFiScanner();
Serial.println();
printConfig();  // ✅ Ver los valores actuales de configuración
  
  pinMode(LED_BUILTIN, OUTPUT);
  
  
// Inicializar monitor de voltaje (nuevo)
initVoltageMonitor();
  
// Sincronizar el reloj una vez al mes
syncClock();
  
  
// Configurar sensores
  bsec_virtual_sensor_t sensorList[13] = {
    BSEC_OUTPUT_IAQ,
    BSEC_OUTPUT_STATIC_IAQ,
    BSEC_OUTPUT_CO2_EQUIVALENT,
    BSEC_OUTPUT_BREATH_VOC_EQUIVALENT,
    BSEC_OUTPUT_RAW_TEMPERATURE,
    BSEC_OUTPUT_RAW_PRESSURE,
    BSEC_OUTPUT_RAW_HUMIDITY,
    BSEC_OUTPUT_RAW_GAS,
    BSEC_OUTPUT_STABILIZATION_STATUS,
    BSEC_OUTPUT_RUN_IN_STATUS,
    BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE,
    BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY,
    BSEC_OUTPUT_GAS_PERCENTAGE
  };
  
  iaqSensor.updateSubscription(sensorList, 13, BSEC_SAMPLE_RATE_LP);
  checkIaqSensorStatus();
  String fwURL = checkForUpdates();
  if (fwURL.length() > 0) downloadAndUpdate(fwURL);
  Serial.println("📜 ARCHIVOS DEL SISTEMA");
  listSPIFFS();
  Serial.println();
  sendTelegramMessage("ℹ️ Estado del ESP32", config);
  Serial.println();
  // Imprimir el encabezado
  output = "Timestamp [ms], IAQ, IAQ accuracy, Static IAQ, CO2 equivalent, breath VOC equivalent, raw temp[°C], pressure [hPa], raw relative humidity [%], gas [Ohm], Stab Status, run in status, comp temp[°C], comp humidity [%], gas percentage";
  Serial.println(output);
  Serial.println();
  xTaskCreatePinnedToCore(
    wifiScanTask,    // Función
    "WiFiScanner",   // Nombre
    4096,           // Stack size (suficiente para JSON)
    NULL,           // Parámetros
    1,              // Prioridad (1 = baja, debajo de WiFi/HTTP)
    NULL,           // Handle
    0               // Núcleo (evitar core donde corre AsyncTCP)
);
  
  // SSE desactivado a propósito: index.html ya consulta /sensor_data cada 5 s.
  // La cola de AsyncEventSource retenía ~1,7 KB cada 5 s mientras el cliente no
  // drenaba (pestaña en segundo plano), y eso agotaba el heap hasta el panic.
  // xTimerStart(sseTimer, 0);
            
}

// ── Modo batería ─────────────────────────────────────────────────────────────
// Sin red eléctrica no hay nada que transmitir: se apaga el WiFi (lo que más
// consume) y se enciende 90 s cada hora para vaciar el backlog acumulado.
static bool wifiModoBateria = false;
static unsigned long corteDesde = 0;        // 0 = sin corte en curso
static String ssidBateria, passBateria;

static void guardarCredencialesBateria() {
    String actual = WiFi.SSID();
    for (const auto& net : config.savedNetworks) {
        if (actual.length() && actual == net.ssid) {
            ssidBateria = net.ssid;
            passBateria = net.password;
            return;
        }
    }
    if (!config.savedNetworks.empty()) {          // aún no conectado: usar la primera
        ssidBateria = config.savedNetworks[0].ssid;
        passBateria = config.savedNetworks[0].password;
    }
}

static void gestionarModoBateria() {
    const unsigned long GRACIA_MS = 180000UL;   // 3 min: un desenchufe rápido no cuenta

    if (isMainsOk()) {
        if (wifiModoBateria) {
            WiFi.mode(WIFI_STA);
            if (ssidBateria.length()) WiFi.begin(ssidBateria.c_str(), passBateria.c_str());
            wifiModoBateria = false;
            corteDesde = 0;
            writeLog("🔌 Red restablecida: WiFi reactivado.");
        }
        return;
    }

    if (corteDesde == 0) { corteDesde = millis(); return; }
    if (wifiModoBateria) return;
    if (millis() - corteDesde < GRACIA_MS) return;

    // 🔋 Sin corriente no hay router: encender el WiFi cada hora solo gastaba batería
    // sin poder publicar nada. Se apaga hasta que vuelva la luz; mientras, el backlog
    // guarda las lecturas y processBacklog() las vuelca al reconectar.
    guardarCredencialesBateria();
    mqttClient.disconnect();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiModoBateria = true;
    Serial.println("🔋 Modo batería: WiFi apagado.");
    writeLog("🔋 Modo batería: WiFi apagado hasta que vuelva la corriente.");
}

void loop() {
  // 1. MANTENIMIENTO DEL SISTEMA
  // En modo batería el WiFi está apagado a propósito: no intentar reconectar.
  if (!wifiModoBateria) checkWiFiConnection();

  // ✅ Confirmar imagen OTA pendiente en cuanto haya WiFi (unidades con asociación WiFi lenta)
  static bool otaConfirmed = false;
  if (!otaConfirmed) {
      const esp_partition_t* runPart = esp_ota_get_running_partition();
      esp_ota_img_states_t otaState;
      if (esp_ota_get_state_partition(runPart, &otaState) == ESP_OK && otaState == ESP_OTA_IMG_PENDING_VERIFY) {
          if (WiFi.status() == WL_CONNECTED) {
              esp_ota_mark_app_valid_cancel_rollback();
              Serial.println("✅ Firmware verificado: imagen OTA confirmada al conectar WiFi.");
              writeLog("✅ Firmware verificado: imagen OTA confirmada al conectar WiFi.");
              otaConfirmed = true;
          }
      } else {
          otaConfirmed = true;
      }
  } 

  // ⚙️ Procesar acciones pendientes de comandos MQTT (reiniciar / OTA) no bloqueantes
  processPendingMqttActions(); 

  // 🔄 Detectar transición WiFi off→online y resetear el cliente MQTT:
  // tras una caída de WiFi conviene vaciar la cola y reconectar desde un estado limpio.
  static bool wifiWasConnected = (WiFi.status() == WL_CONNECTED);
  bool wifiNowConnected = (WiFi.status() == WL_CONNECTED);
  if (wifiNowConnected && !wifiWasConnected) {
      Serial.println("📶 WiFi (re)conectado. Reiniciando cliente MQTT...");
      resetMQTTClient();
  }
  wifiWasConnected = wifiNowConnected; 
  
  // Chequeo de voltaje periódicamente (nuevo)
  checkVoltage();
  loopPowerMonitor();
  gestionarModoBateria();
  
  // 🧠 Monitoreo periódico de memoria para diagnosticar fugas/fragmentación (cada ~30 seg)
  static unsigned long lastHeapLog = 0;
  if (millis() - lastHeapLog >= 600000) {
      lastHeapLog = millis();
      writeLog("🧠 Heap Libre: " + String(ESP.getFreeHeap()) + " bytes | Min Heap: " + String(ESP.getMinFreeHeap()) + " bytes");
      if (ESP.getFreeHeap() < 40000) {
          Serial.printf("⚠️ HEAP BAJO: %u bytes libres\n", ESP.getFreeHeap());
      }
  }

  // 🛡️ Watchdog de heap: si cae bajo el umbral crítico, el WiFi ya no puede reinicializarse
  // (esp_wifi_init falla con ESP_ERR_NO_MEM) y el dispositivo quedaría atrapado sin red.
  // Reinicio preventivo para recuperar memoria antes del punto de no retorno.
  const size_t HEAP_CRITICAL_THRESHOLD = 55000;
  if (ESP.getFreeHeap() < HEAP_CRITICAL_THRESHOLD) {
      Serial.printf("🛡️ HEAP CRÍTICO (%u bytes). Reiniciando para recuperar memoria...\n", ESP.getFreeHeap());
      writeLog("🛡️ HEAP CRÍTICO: " + String(ESP.getFreeHeap()) + " bytes. Reiniciando dispositivo.");
      delay(1000);
      ESP.restart();
  }
  
  if (otaInProgress) {
      yield(); 
      return; 
  }
  
  // Actualizaciones OTA y reinicio
  // Ejecutar chequeo de actualizaciones solo si updateOta está habilitado (>= 1 hora)
  if (config.updateOta >= 3600000 && (millis() - lastUpdateCheck >= config.updateOta)) {
      stateUpdateCounter = 0;
      updateState();
      String fwURL = checkForUpdates();
      if (fwURL.length() > 0) {
          downloadAndUpdate(fwURL);
          // NO llamar loadState(): downloadAndUpdate() reinicia la estación tras OTA
      } else {
          // Solo si NO hubo OTA, restaurar el estado desde NVS puede ser peligroso
          // si se hace sobre un BSEC ya corriendo (dispara -2 en algunos sensores).
          // Mantenerlo SOLO si alguna vez fue necesario; pero tras 6h repetido mata el sensor.
          // Optamos por NO cargarlo en chequeos periódicos.
      }
      lastUpdateCheck = millis();
  }

  if (shouldRestart) {
      Serial.println("🔄 Reiniciando sistema...");
      delay(1000);
      ESP.restart();
  }


  // 2. GESTIÓN DEL SENSOR (BSEC)
  bool nuevosDatos = readSensorData(); 

  // 3. LÓGICA PRINCIPAL
  
  // 🔍 Watchdog de Broker: detecta fallo del broker (Raspberry/Mosquitto) con WiFi OK.
  // No confunde la caída del broker con la caída del WiFi: aquí interesa el caso en que
  // el WiFi sigue arriba pero MQTT no logra mantener la conexión → se activa el backlog.
  static unsigned long brokerDownSince = 0;
  static bool brokerDownAlerted = false;

  // CASO A: ONLINE (WiFi + MQTT) ✅
  if (WiFi.status() == WL_CONNECTED && mqttClient.connected()) {
      // Broker vivo: reiniciar el contador del watchdog de broker
      brokerDownSince = 0;
      brokerDownAlerted = false;

      // ♻️ MQTT zombie: connected() sigue en true pero el socket está muerto y los
      // paquetes se acumulan en la cola de salida (~1 KB cada uno) hasta agotar el
      // heap. Con la conexión "viva" el ping nunca vence, así que se detecta por heap.
      if (ESP.getFreeHeap() < 60000) {
          static unsigned long lastQueueReset = 0;
          if (millis() - lastQueueReset > 120000) {
              lastQueueReset = millis();
              writeLog("♻️ Heap bajo (" + String(ESP.getFreeHeap()) + "): vaciando cola MQTT y reconectando.");
              mqttClient.disconnect(true);
              mqttClient.clearQueue();
          }
      }
      
      // A1. Envío en Tiempo Real
      if (nuevosDatos) {
          static unsigned long lastPublish = 0;
          // A batería se publica cada 60 s (el WiFi es lo que más gasta); con red, cada 3 s.
          if (millis() - lastPublish >= (isMainsOk() ? 3000UL : 60000UL)) {
              publishSensorData(); 
              lastPublish = millis();
              Serial.println("✅ Datos enviados en tiempo real.");
          }
      }

      // A2. Recuperación de Backlog (por lotes, hasta vaciarlo por completo)
      // Se dispara si hay un /backlog.txt nuevo (post-caída) o un lote pendiente
      // sin terminar en /backlog_proc.txt (resto de una llamada anterior).
      if (hayBacklogPendiente()) {
          // Espera aleatoria solo la primera vez tras detectar el backlog
          if (!backlogReady && backlogWaitTime == 0) {
              long wait = random(5000, 20000);
              backlogWaitTime = millis() + wait;
              Serial.printf("⏳ Backlog detectado. Esperando %d ms...\n", wait);
              backlogReady = true;
          }

          if (backlogReady && millis() > backlogWaitTime) {
              writeLog("🚀 Iniciando recuperación de Backlog. Conexión restablecida.");
              processBacklog();
              // Si quedó un lote pendiente (resto en /backlog_proc.txt), reprogramar la
              // próxima llamada en 2 s para seguir drenando el backlog hasta vaciarlo.
              // Al terminar, processBacklog() borra /backlog_proc.txt y se resetea.
              if (hayBacklogPendiente()) {
                  backlogWaitTime = millis() + 2000;
                  backlogReady = true;
              } else {
                  backlogWaitTime = 0;
                  backlogReady = false;
                  writeLog("✅ Backlog vaciado.");
              }
          }
      }
  } 
  
  // CASO B: OFFLINE ❌
  else {
      // Intentar reconectar MQTT si hay WiFi (guard global de 15s en connectToMqtt)
      if (WiFi.status() == WL_CONNECTED && !mqttClient.connected()) {
          connectToMqtt();
      }

      // 🚨 Watchdog de broker (no depende del WiFi): si hay WiFi pero MQTT no responde,
      // el problema es del broker (Raspberry/Mosquitto caído, IP cambiada, etc.). Se
      // detecta la caída explícitamente, se notifica y se garantiza el backlog.
      if (WiFi.status() == WL_CONNECTED) {
          if (brokerDownSince == 0) {
              brokerDownSince = millis();
              brokerDownAlerted = false;
          }
          if (!brokerDownAlerted && (millis() - brokerDownSince >= 60000)) {
              brokerDownAlerted = true;
              Serial.println("🚨 Broker MQTT inaccesible con WiFi OK. Activando backlog.");
              writeLog("🚨 Broker MQTT inaccesible con WiFi OK. Activando backlog.");
              sendTelegramMessage("🚨 Broker MQTT inaccesible (WiFi OK). Backlog activo.", config);
          }
      } else {
          brokerDownSince = 0; // Sin WiFi: el problema es del WiFi, no del broker
      }

      // B1. Guardar Respaldo
      // 🏭 Cadencia de respaldo de 1 hora para no saturar la memoria SPIFFS; la primera
      // escritura se realiza inmediatamente al entrar en offline.
      // 10 min: ~1.100 registros caben en SPIFFS (~800 KB) y la batería dura ~5 días,
      // así que el backlog nunca se llena antes de quedarse sin energía.
      // 🛡️ Si la célula está muy baja dejamos de escribir: un corte a mitad de
      // escritura corrompía SPIFFS y se perdía TODO el backlog (2026-12-10).
      float vbatAhora = getMeasuredVoltage();
      static bool avisoBateriaBaja = false;
      bool bateriaBaja = (vbatAhora > 0.5f && vbatAhora < 3.4f);
      if (bateriaBaja && !avisoBateriaBaja) {
          avisoBateriaBaja = true;
          writeLog("🔋 Batería baja (" + String(vbatAhora, 2) + " V): dejo de escribir en SPIFFS para no corromperlo.");
      } else if (!bateriaBaja) {
          avisoBateriaBaja = false;
      }
      const unsigned long OFFLINE_SAVE_INTERVAL_MS = 600000; // 10 min
      static unsigned long lastOfflineSave = 0;

      if (nuevosDatos && !bateriaBaja && ((lastOfflineSave == 0) || (millis() - lastOfflineSave >= OFFLINE_SAVE_INTERVAL_MS))) {
          lastOfflineSave = millis();

          Serial.println("⏱️ Intervalo offline cumplido. Guardando respaldo...");
          writeLog("⚠️ Offline: Guardando respaldo en SPIFFS. Hora: " + getFormattedDateTime());

          JsonDocument doc; 
          populateSensorJson(doc); 
          saveToBacklog(doc); 
      }
  }

  checkClockSync(); 
  yield(); 
}





