#ifndef POWER_MONITOR_H
#define POWER_MONITOR_H

// INA219 (0x40) + NeoPixel en un solo módulo de alimentación.
void setupPowerMonitor();
void loopPowerMonitor();
// Último valor leído (del bucle, sin tocar el bus). false si no hay INA219.
bool getBatterySnapshot(float &volts, float &amps);

#endif
