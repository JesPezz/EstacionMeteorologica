#include "SensorManager.h"
#include "config.h" 
#include "TimeManager.h"
#include "WiFiManager.h"
#include "BME_Sensor.h"
#include "PowerMonitor.h"

// Variables estáticas para el control de tiempo
static unsigned long lastSyncTime = 0;
const unsigned long MONTH_IN_SECONDS = 30 * 24 * 60 * 60; 

// Array de configuración externa (la llave binaria)
extern const uint8_t bsec_config_iaq[];

void setupBsecSensor() {
  Wire.beginTransmission(BME68X_I2C_ADDR_LOW);
  if (Wire.endTransmission() != 0) {
      Serial.println("🔄 Reiniciando I2C...");
      Wire.end();
      Wire.begin(21, 22);
  } else {
      Serial.println("✅ I2C ya estaba iniciado.");
  }

  // 1. Configurar BSEC antes de iniciar el sensor físico
  Serial.println("\n⏳ Cargando configuración BSEC...");
  iaqSensor.setConfig(bsec_config_iaq);

  // 2. Iniciar el sensor
  iaqSensor.begin(BME68X_I2C_ADDR_LOW, Wire);
  checkIaqSensorStatus();

  // 3. Gestión de memoria (NVS)
  bsecPrefs.begin("bsec_data", false);
  
  // ⚠️ IMPORTANTE: Mantener comentada la línea de borrado para no reiniciar el aprendizaje
  // bsecPrefs.clear(); 
  bsecPrefs.end(); // Cerrar NVS inmediatamente para evitar fuga de manejadores
  
  delay(1000);
  Serial.println();
  loadState(); // Cargar historial previo de calibración
  delay(1000);
  
  if (iaqSensor.iaqAccuracy == 0) {
    Serial.println("⚠ Aún no hay precisión. El sensor puede estar calibrando...");
  }
}

void checkClockSync() {
    unsigned long currentTime = millis() / 1000;
    if (currentTime - lastSyncTime >= MONTH_IN_SECONDS) {
      syncClock();
      lastSyncTime = currentTime;
    }
}

// 🟢 CAMBIO PRINCIPAL: Ahora devuelve bool para sincronizar MQTT
// En SensorManager.cpp

bool readSensorData() {
  // Solo verificamos si la librería BSEC completó un ciclo de medición
  if (iaqSensor.run()) {
      
      // Construimos el string de salida para Serial (Igual que antes)
      output = String(iaqSensor.iaq);
      output += ", " + String(iaqSensor.iaqAccuracy);
      output += ", " + String(iaqSensor.staticIaq);
      output += ", " + String(iaqSensor.co2Equivalent);
      output += ", " + String(iaqSensor.breathVocEquivalent);
      output += ", " + String(iaqSensor.rawTemperature);
      output += ", " + String(iaqSensor.pressure);
      output += ", " + String(iaqSensor.rawHumidity);
      output += ", " + String(iaqSensor.gasResistance);
      output += ", " + String(iaqSensor.stabStatus);
      output += ", " + String(iaqSensor.runInStatus);
      output += ", " + String(iaqSensor.temperature);
      output += ", " + String(iaqSensor.humidity);
      output += ", " + String(iaqSensor.gasPercentage);
      
      Serial.println(output); // Ver datos en monitor serie
      
      updateState(); // Guardar estado en NVS si corresponde

      // ✅ RETORNAMOS TRUE SIEMPRE QUE HAYA DATOS
      // No importa si accuracy es 0, 1 o 3.
      return true;
  } 
  
  // Si no hubo medición nueva
  else {
      checkIaqSensorStatus();
      return false;
  }
}

void populateSensorJson(JsonDocument& doc) {
    // 1. Datos de Identificación
    doc["location"] = config.location;
    doc["device_id"] = WiFi.macAddress();
    doc["ts_api_key"] = config.thingSpeakAPIKey;
    doc["ts_channel"] = config.channelID;
    
    // Timestamp
    doc["fechaHora"] = getFormattedDateTime();

    // 2. CÁLCULO DE PRESIÓN (CORRECCIÓN POR ALTITUD)
    // Obtenemos la presión absoluta (la real del sitio) en hPa
    float presionAbsoluta = iaqSensor.pressure / 100.0;
    
    // Leemos la altitud configurada
    float altitud = config.altitude;
    
    // Aplicamos la fórmula barométrica estándar
    float presionNivelMar = presionAbsoluta;
    if (altitud > 0) {
        presionNivelMar = presionAbsoluta / pow(1.0 - (altitud / 44330.0), 5.255);
    }

    // 3. Llenado del JSON
    doc["temperature"] = iaqSensor.temperature;
    doc["humidity"] = iaqSensor.humidity;
    
    // Enviamos la presión calculada (Nivel del Mar) en lugar de la directa
    doc["pressure"] = presionNivelMar;       
    
    // Opcional: Si quieres monitorear también la absoluta para comparar, descomenta esta línea:
    // doc["pressure_abs"] = presionAbsoluta; 

    doc["iaq"] = iaqSensor.iaq;
    
    // Diagnósticos
    doc["iaqAccuracy"] = iaqSensor.iaqAccuracy;
    doc["staticIaq"] = iaqSensor.staticIaq;
    doc["co2Equivalent"] = iaqSensor.co2Equivalent;
    doc["breathVocEquivalent"] = iaqSensor.breathVocEquivalent;
    
    // Datos crudos
    doc["rawTemperature"] = iaqSensor.rawTemperature;
    doc["rawHumidity"] = iaqSensor.rawHumidity;
    doc["gasResistance"] = iaqSensor.gasResistance;
    doc["gasPercentage"] = iaqSensor.gasPercentage;
    doc["stabilizationStatus"] = iaqSensor.stabStatus; // Ojo con el nombre que decidiste usar aquí vs Google Sheets
    doc["runInStatus"] = iaqSensor.runInStatus;

    // 4. Batería (INA219, opcional: si no está, los campos van a null)
    float batV, batA;
    if (getBatterySnapshot(batV, batA)) {
        doc["batteryVoltage"] = serialized(String(batV, 2));
        doc["batteryCurrent"] = serialized(String(batA, 3));
        doc["batteryPower"]   = serialized(String(batV * batA, 2));
    }
    doc["mainsPower"] = isMainsOk();
}