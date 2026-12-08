#include "PowerMonitor.h"
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_NeoPixel.h>
#include "MQTTManager.h"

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

static bool inaRead(uint8_t reg, uint16_t &val) {
    Wire.beginTransmission(INA219_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)INA219_ADDR, (uint8_t)2) != 2) return false;
    val = ((uint16_t)Wire.read() << 8) | (uint16_t)Wire.read();
    return true;
}

static void setColor(uint8_t r, uint8_t g, uint8_t b) {
    uint32_t c = pixel.Color(r, g, b);
    if (c == lastColor) return;
    lastColor = c;
    pixel.setPixelColor(0, c);
    pixel.show();
}

void setupPowerMonitor() {
    pixel.begin();
    pixel.setBrightness(60);   // no deslumbar de noche
    pixel.clear();
    pixel.show();

    Wire.beginTransmission(INA219_ADDR);
    Wire.write((uint8_t)0x00);            // registro de configuración
    Wire.write((uint8_t)(INA219_CONFIG >> 8));
    Wire.write((uint8_t)(INA219_CONFIG & 0xFF));
    inaOk = (Wire.endTransmission() == 0);

    if (!inaOk) {
        Serial.println("⚠️ INA219 no detectado en 0x40 (sin lectura de batería).");
    } else {
        Serial.println("✅ INA219 detectado en 0x40.");
        uint16_t bus;
        if (inaRead(INA219_REG_BUS, bus)) {
            Serial.printf("🔋 Voltaje de batería: %.2f V\n", (bus >> 3) * 0.004f);
        }
    }
}

void loopPowerMonitor() {
    static unsigned long lastRead = 0;
    if (millis() - lastRead < 500) return;
    lastRead = millis();

    if (inaOk) {
        uint16_t bus, shunt;
        if (inaRead(INA219_REG_BUS, bus) && inaRead(INA219_REG_SHUNT, shunt)) {
            batVolts = (bus >> 3) * 0.004f;                 // LSB 4 mV
            batAmps  = (int16_t)shunt * (10e-6f / SHUNT_OHMS); // LSB 10 µV
        } else {
            inaOk = false;   // se reintenta en el siguiente arranque
            Serial.println("⚠️ INA219 dejó de responder.");
        }
    }

    // Color: rojo sin WiFi, ámbar sin MQTT, naranja batería baja, verde todo OK
    if (WiFi.status() != WL_CONNECTED)            setColor(120, 0, 0);
    else if (!mqttClient.connected())             setColor(120, 90, 0);
    else if (!isnan(batVolts) && batVolts < 3.4f) setColor(120, 45, 0);
    else                                          setColor(0, 120, 0);
}

bool getBatterySnapshot(float &volts, float &amps) {
    if (!inaOk || isnan(batVolts)) return false;
    volts = batVolts;
    amps = batAmps;
    return true;
}
