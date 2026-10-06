#ifndef MQTT_COMMANDS_H
#define MQTT_COMMANDS_H

#include <Arduino.h>
#include <espMqttClient.h>

// Configura el Last Will (LWT) offline en: estacion/reporte/<ubicacion>
void setupMQTTWill(espMqttClient& client);

// Suscribe a los topics de comandos (individual y broadcast)
void subscribeMQTTCommands(espMqttClient& client);

// Despachador de mensajes MQTT entrantes (llamado desde onMessageCallback)
void handleMqttMessage(const char* topic, char* payload,
                       const espMqttClientTypes::MessageProperties& properties,
                       size_t len, size_t index, size_t total);

// Procesa acciones pendientes no bloqueantes (reiniciar / actualizar) desde loop()
void processPendingMqttActions();

// Normaliza la ubicación como tag de tópico (minúsculas, espacios a "_").
String getLocationTag();

// Tópico de reporte de esta estación: estacion/reporte/<ubicacion>
String getReportTopic();

// Tópico de telemetría de esta estación: <mqttTopic>/<ubicacion>
// (p.ej. "casa/plantabaja"). Antes todas las estaciones publicaban al mismo
// "casa" y solo se distinguían por el campo location del JSON.
String getTelemetryTopic();

#endif // MQTT_COMMANDS_H