#include "OfflineManager.h"
#include "config.h"
#include "SPIFFS.h"
#include "MQTTManager.h"
#include "MQTTCommands.h"

// 🛡️ Un fichero por registro. Con un solo fichero en append, un corte de energia a
// mitad de escritura dejaba SPIFFS inconsistente y se perdia TODO el backlog (paso
// la noche del 2026-12-10: 78 registros descartados al arrancar). Asi, un corte
// solo puede perder el registro que se estaba escribiendo.
const char* BACKLOG_PREFIX   = "/bl_";
const char* BACKLOG_FILE     = "/backlog.txt";       // legado: se importa al arrancar
const char* BACKLOG_PROC_FILE= "/backlog_proc.txt";  // legado
const char* BACKLOG_REST_FILE= "/backlog_rest.txt";  // legado


static uint32_t backlogSeq = 0;      // ultimo indice usado en disco
static uint32_t backlogCuenta = 0;   // registros pendientes
static bool backlogIndexado = false;

static bool parsearNombre(const String& n, uint32_t& seq) {
    int p = n.indexOf("bl_");
    if (p < 0) return false;
    int dot = n.indexOf('.', p);
    if (dot < 0) return false;
    String num = n.substring(p + 3, dot);
    if (num.length() == 0) return false;
    seq = strtoul(num.c_str(), nullptr, 10);
    return seq > 0;
}

static void indexarBacklog(bool forzar = false) {
    if (backlogIndexado && !forzar) return;
    backlogSeq = 0;
    backlogCuenta = 0;
    File root = SPIFFS.open("/");
    if (!root) { backlogIndexado = true; return; }
    File f = root.openNextFile();
    while (f) {
        uint32_t s = 0;
        if (!f.isDirectory() && parsearNombre(f.name(), s)) {
            if (s > backlogSeq) backlogSeq = s;
            backlogCuenta++;
        }
        f = root.openNextFile();
    }
    backlogIndexado = true;
}

uint32_t backlogPendientes() {
    indexarBacklog(true);
    return backlogCuenta;
}

bool hayBacklogPendiente() {
    indexarBacklog();
    return backlogCuenta > 0 || SPIFFS.exists(BACKLOG_PROC_FILE);
}

void saveToBacklog(JsonDocument& doc) {
    indexarBacklog();

    doc["offline_flag"] = true;

    String linea;
    serializeJson(doc, linea);
    if (linea.length() < 20) return;

    backlogSeq++;
    char ruta[24];
    snprintf(ruta, sizeof(ruta), "/bl_%06lu.txt", (unsigned long)backlogSeq);

    File f = SPIFFS.open(ruta, "w");
    if (!f) {
        Serial.println("❌ Error crítico: no se pudo crear el registro de backlog");
        writeLog("❌ Error crítico: no se pudo crear el registro de backlog");
        return;
    }
    f.print(linea);
    f.print('\n');
    f.close();
    backlogCuenta++;

    Serial.printf("💾 Dato guardado en SPIFFS (%s, %lu pendientes)\n", ruta, (unsigned long)backlogCuenta);
}

void processBacklog() {
    if (!mqttClient.connected()) return;

    indexarBacklog();

    static JsonDocument validateDoc;
    static char lineBuffer[600];
    int sentCount = 0;

    while (sentCount < MAX_BATCH) {
        // Buscar el registro mas antiguo (indice menor)
        uint32_t menor = 0;
        File root = SPIFFS.open("/");
        if (!root) return;
        File f = root.openNextFile();
        while (f) {
            uint32_t s = 0;
            if (!f.isDirectory() && parsearNombre(f.name(), s) && (menor == 0 || s < menor)) menor = s;
            f = root.openNextFile();
        }
        if (menor == 0) return;

        char ruta[24];
        snprintf(ruta, sizeof(ruta), "/bl_%06lu.txt", (unsigned long)menor);

        File bf = SPIFFS.open(ruta, "r");
        if (!bf) { SPIFFS.remove(ruta); if (backlogCuenta) backlogCuenta--; continue; }
        size_t len = bf.readBytesUntil('\n', lineBuffer, sizeof(lineBuffer) - 1);
        bf.close();
        lineBuffer[len] = '\0';
        while (len > 0 && (lineBuffer[len - 1] == '\r' || lineBuffer[len - 1] == ' ')) {
            lineBuffer[--len] = '\0';
        }

        if (len < 20) {
            Serial.printf("⚠️ Registro vacio o truncado, descartado: %s\n", ruta);
            writeLog("⚠️ Descartando un registro vacio del backlog");
            SPIFFS.remove(ruta);
            if (backlogCuenta) backlogCuenta--;
            continue;
        }

        validateDoc.clear();
        DeserializationError vErr = deserializeJson(validateDoc, lineBuffer);
        bool valid = (vErr == DeserializationError::Ok)
                     && validateDoc["location"].is<const char*>()
                     && validateDoc["fechaHora"].is<const char*>()
                     && validateDoc["temperature"].is<float>();
        if (!valid) {
            Serial.printf("⚠️ Descartando registro corrupto de backlog: %s\n", ruta);
            writeLog("⚠️ Descartando un registro corrupto del backlog (solo ese, los demas se conservan)");
            SPIFFS.remove(ruta);
            if (backlogCuenta) backlogCuenta--;
            continue;
        }

        mqttClient.publish(getTelemetryTopic().c_str(), 1, false, lineBuffer);
        sentCount++;
        SPIFFS.remove(ruta);
        if (backlogCuenta) backlogCuenta--;
        delay(100);
        yield();
    }

    Serial.printf("📤 Backlog: %d enviados, quedan %lu\n", sentCount, (unsigned long)backlogCuenta);
}
