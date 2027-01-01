#include "PowerMonitor.h"
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_NeoPixel.h>
#include "MQTTManager.h"
#include "config.h"
#include "notifications.h"
#include "TimeManager.h"

// INA219 con shunt de 0,1 Ω en el positivo de la célula.
#define INA219_ADDR   0x40
#define INA219_REG_SHUNT 0x01
#define INA219_REG_BUS   0x02
#define INA219_CONFIG 0x399F   // 32 V, PGA/8, 12 bit, shunt+bus continuo
#define SHUNT_OHMS    0.1f

#define NEOPIXEL_PIN  27
#define NEOPIXEL_COUNT 1

static Adafruit_NeoPixel pixel(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
static bool inaOk = false;
static float batVolts = NAN;
static float batAmps = NAN;
static uint32_t lastColor = 0xFFFFFFFF;
static uint8_t brilloActual = 0;
static bool otaAviso = false;

// Corte de red deducido del signo de la corriente del shunt.
// shortcut: con la célula llena y el USB puesto la corriente es ~0; se resuelve por
// el voltaje de flotación (>4,12 V) y, si sigue sin decidir, se mantiene el último estado.
static bool mainsOk = true;
static bool mainsInicializado = false;

static void fijarRed(bool ok) {
    if (!mainsInicializado) {          // primera medida tras arrancar: sin avisar
        mainsInicializado = true;
        mainsOk = ok;
        return;
    }
    if (ok == mainsOk) return;
    mainsOk = ok;
    WiFi.setSleep(!ok);   // ahorro: modem sleep mientras se tira de batería
    String hora = getFormattedDateTime();
    if (ok) {
        Serial.println("🔌 Red eléctrica restablecida.");
        writeLog("🔌 Red eléctrica restablecida a las " + hora);
        sendTelegramMessage("🔌 Recamara: red eléctrica restablecida.", config);
    } else {
        Serial.println("🔋 Corte de energía: funcionando a batería.");
        writeLog("🔋 Corte de energía a las " + hora + " — funcionando a batería");
        sendTelegramMessage("🔋 Recamara: corte de energía, funcionando a batería.", config);
    }
}

static bool inaRead(uint8_t reg, uint16_t &val) {
    Wire.beginTransmission(INA219_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)INA219_ADDR, (uint8_t)2) != 2) return false;
    val = ((uint16_t)Wire.read() << 8) | (uint16_t)Wire.read();
    return true;
}

// El LED ya no queda encendido: da un latido suave de 3 s cada 30 s con el color
// de estado. Fijo molestaba de noche y gastaba ~5 mA de forma permanente.
#define LATIDO_MS      3000
#define LATIDO_PERIODO 30000
#define LATIDO_BRILLO  60

static void pintar(uint8_t r, uint8_t g, uint8_t b, uint8_t brillo) {
    uint32_t c = pixel.Color(r, g, b);
    if (c == lastColor && brillo == brilloActual) return;
    lastColor = c;
    brilloActual = brillo;
    pixel.setBrightness(brillo);
    pixel.setPixelColor(0, c);
    pixel.show();
}

// --- Fin de año: cinco minutos de destellos --------------------------------
// Ventana 31-dic 23:59:55 → 1-ene 00:05:00. La hora viene de NTP, así que las
// cinco estaciones arrancan solas y a la vez, sin comando por MQTT.
#define FIESTA_DURACION_S 305
#define FIESTA_BRILLO     220
#define FIESTA_PASO_MS    1200   // un ciclo: arcoíris + ráfaga de destellos
#define FIESTA_ARCO_MS    600

static time_t fiestaT0 = 0;

static void pintarColor(uint32_t c, uint8_t brillo) {
    pintar((uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c, brillo);
}

static bool enFiesta() {
    static time_t ultimo = 0;
    static bool dentro = false;
    time_t ahora = time(nullptr);
    if (ahora == ultimo) return dentro;      // el chequeo es por segundo
    ultimo = ahora;
    fiestaT0 = 0;

    if (ahora < 1700000000) return dentro = false;   // reloj aún sin NTP

    struct tm t;
    localtime_r(&ahora, &t);
    if (!((t.tm_mon == 11 && t.tm_mday == 31) || (t.tm_mon == 0 && t.tm_mday == 1)))
        return dentro = false;

    struct tm ini = t;
    ini.tm_mon = 11; ini.tm_mday = 31;
    if (t.tm_mon == 0) ini.tm_year--;         // 1-ene: el 31-dic es del año anterior
    ini.tm_hour = 23; ini.tm_min = 59; ini.tm_sec = 55;
    ini.tm_isdst = -1;                        // que mktime decida el horario de verano
    time_t t0 = mktime(&ini);
    dentro = (ahora >= t0 && ahora < t0 + FIESTA_DURACION_S);
    if (dentro) fiestaT0 = t0;
    return dentro;
}

static void pintarFiesta(long faseMs) {
    uint32_t t = (uint32_t)faseMs % FIESTA_PASO_MS;
    if (t < FIESTA_ARCO_MS) {
        uint16_t tono = (uint16_t)(t * 1536 / FIESTA_ARCO_MS);   // vuelta completa
        pintarColor(Adafruit_NeoPixel::ColorHSV(tono), FIESTA_BRILLO);
    } else {
        bool encendido = ((t - FIESTA_ARCO_MS) % 150) < 75;      // 4 destellos
        pintarColor(encendido ? 0xFFFFFF : 0x000000, encendido ? 255 : 0);
    }
}

// Para el LED integrado (que no tiene color): ms desde el inicio de la fiesta,
// o -1 si no toca. Ambas salidas comparten fase para destellar a la vez.
long msFiesta() {
    if (!enFiesta()) return -1;
    return (long)(time(nullptr) - fiestaT0) * 1000L + millis() % 1000;
}

static void animarLed() {
    static unsigned long ultimoTick = 0;
    static unsigned long latidoInicio = 0;
    if (millis() - ultimoTick < 40) return;   // ~25 fps, sin bloquear el bucle
    ultimoTick = millis();

    // Sin red eléctrica: lámpara de emergencia, blanco fijo a plena potencia.
    if (!mainsOk) {
        pintar(255, 255, 255, 255);
        return;
    }

    // OTA: azul pulsante rápido mientras se escribe el firmware.
    if (otaAviso) {
        uint32_t fase = millis() % 800;
        uint8_t b = (fase < 400) ? (uint8_t)(255 - fase * 255 / 400)
                                 : (uint8_t)((fase - 400) * 255 / 400);
        pintar(0, 80, 255, b);
        return;
    }

    // Fin de año: fiesta (después de OTA y del modo lámpara).
    long faseFiesta = msFiesta();
    if (faseFiesta >= 0) {
        pintarFiesta(faseFiesta);
        return;
    }

    // Color de estado: rojo sin WiFi, ámbar sin MQTT, naranja batería baja, verde OK.
    uint8_t r = 0, g = 0, b = 0;
    if (WiFi.status() != WL_CONNECTED)            r = 255;
    else if (!mqttClient.connected())             { r = 255; g = 160; }
    else if (!isnan(batVolts) && batVolts < 3.4f) { r = 255; g = 90; }
    else                                          g = 255;

    if (latidoInicio == 0) latidoInicio = millis();
    uint32_t fase = millis() - latidoInicio;
    if (fase >= LATIDO_PERIODO) { latidoInicio = millis(); fase = 0; }

    if (fase < LATIDO_MS) {
        float t = (float)fase / LATIDO_MS;                  // 0→1 dentro del latido
        uint8_t brillo = (uint8_t)(LATIDO_BRILLO * (1.0f - fabsf(2.0f * t - 1.0f)));
        pintar(r, g, b, brillo);
    } else {
        pintar(0, 0, 0, 0);                                 // apagado el resto del periodo
    }
}

void ledAvisoOta(bool activo) {
    otaAviso = activo;
    if (!activo) lastColor = 0xFFFFFFFF;   // fuerza repintar al volver al latido
}

static bool inaInit() {
    Wire.beginTransmission(INA219_ADDR);
    Wire.write((uint8_t)0x00);            // registro de configuración
    Wire.write((uint8_t)(INA219_CONFIG >> 8));
    Wire.write((uint8_t)(INA219_CONFIG & 0xFF));
    return Wire.endTransmission() == 0;
}

void setupPowerMonitor() {
    pixel.begin();
    pixel.clear();
    pixel.show();

    inaOk = inaInit();

    if (!inaOk) {
        Serial.println("⚠️ INA219 no detectado en 0x40 (sin lectura de batería).");
        writeLog("⚠️ INA219 no detectado en 0x40");
    } else {
        Serial.println("✅ INA219 detectado en 0x40.");
        writeLog("✅ INA219 detectado en 0x40");
        uint16_t bus;
        if (inaRead(INA219_REG_BUS, bus)) {
            Serial.printf("🔋 Voltaje de batería: %.2f V\n", (bus >> 3) * 0.004f);
        }
    }
}

void loopPowerMonitor() {
    animarLed();

    static unsigned long lastRead = 0;
    static unsigned long lastRetry = 0;
    if (millis() - lastRead < 500) return;
    lastRead = millis();

    if (!inaOk) {
        // reintento cada 5 s: el módulo puede aparecer después de arrancar
        if (millis() - lastRetry > 5000) {
            lastRetry = millis();
            if (inaInit()) {
                inaOk = true;
                Serial.println("✅ INA219 reconectado en 0x40.");
                writeLog("✅ INA219 reconectado en 0x40");
            }
        }
    }

    if (inaOk) {
        uint16_t bus, shunt;
        if (inaRead(INA219_REG_BUS, bus) && inaRead(INA219_REG_SHUNT, shunt)) {
            batVolts = (bus >> 3) * 0.004f;                 // LSB 4 mV
            batAmps  = (int16_t)shunt * (10e-6f / SHUNT_OHMS); // LSB 10 µV

            // Corriente negativa = cargando (hay red); positiva = tira de la célula.
            if (batAmps < -0.02f)      fijarRed(true);
            else if (batAmps > 0.02f)  fijarRed(false);
            else if (batVolts > 4.12f) fijarRed(true);   // célula llena: cargador en flotación
        } else {
            inaOk = false;
            batVolts = NAN;
            Serial.println("⚠️ INA219 dejó de responder.");
            writeLog("⚠️ INA219 dejó de responder");
        }
    }
}

bool getBatterySnapshot(float &volts, float &amps) {
    if (!inaOk || isnan(batVolts)) return false;
    volts = batVolts;
    amps = batAmps;
    return true;
}

bool isMainsOk() {
    return mainsOk;
}
