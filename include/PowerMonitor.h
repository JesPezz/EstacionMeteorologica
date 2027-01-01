#ifndef POWER_MONITOR_H
#define POWER_MONITOR_H

// INA219 (0x40) + NeoPixel en un solo módulo de alimentación.
void setupPowerMonitor();
void loopPowerMonitor();
// Último valor leído (del bucle, sin tocar el bus). false si no hay INA219.
bool getBatterySnapshot(float &volts, float &amps);
// true = hay red eléctrica (cargando o en flotación). false = tirando de batería.
bool isMainsOk();
// Aviso de OTA en curso: azul pulsante mientras se escribe el firmware.
void ledAvisoOta(bool activo);
// Fin de año: ms transcurridos de la secuencia de destellos, o -1 si no toca.
long msFiesta();

#endif
