#ifndef OFFLINE_MANAGER_H
#define OFFLINE_MANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>

// DECLARACIÓN: Informa al compilador que esta variable existe en alguna parte.
extern const char* BACKLOG_FILE;
extern const char* BACKLOG_PROC_FILE;

#define MAX_BATCH 5 // Máximo de registros por llamada a processBacklog()

// Guarda el JSON actual en un archivo de texto en SPIFFS
void saveToBacklog(JsonDocument& doc);

// Revisa si hay datos guardados y, si hay MQTT, los envía
void processBacklog();

// ¿Queda algo pendiente en el backlog? (un fichero por registro)
bool hayBacklogPendiente();

// Número de registros pendientes de enviar
uint32_t backlogPendientes();

#endif