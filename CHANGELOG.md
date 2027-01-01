# Changelog

All notable changes to this project are documented in this file.

## v5.3.21-MQTT - 2026-12-31

- **Agregado: secuencia de luces de fin de año en todas las estaciones.** Del 31-dic 23:59:55 al 1-ene 00:05:00 (5 min, hora de NTP) el LED destella solo: 600 ms de arcoíris + 600 ms de 4 destellos blancos en el NeoPixel, y el mismo ritmo en el LED integrado de la placa por si el equipo no lleva NeoPixel. Respeta las prioridades de siempre (lámpara de emergencia sin red y azul de OTA).
- **Cambiado: version** a `v5.3.21-MQTT`.

## v5.3.20-MQTT - 2026-12-16

- **Corregido: la alerta `Broker MQTT inaccesible (WiFi OK)` saltaba con cortes minimos.** El umbral sube de 15 s a 60 s y `brokerDownAlerted` se reinicia al reconectar MQTT.
- **Corregido: el log rotaba cada ~15 min y se perdian los eventos.** El volcado de heap pasa de cada 30 s a cada 10 min.
- **Cambiado: watchdog de MQTT zombie** de 95 KB a 60 KB (el heap normal ronda 131 KB y el minimo 62 KB; el umbral anterior desconectaba MQTT a proposito).
- **Cambiado: version** a `v5.3.20-MQTT`.

## v5.3.19-MQTT - 2026-12-10

- **Corregido: al agotarse la bateria se perdia TODO el backlog.** Un solo fichero con append (`/backlog.txt`) quedaba inconsistente si la energia se cortaba a mitad de escritura: en la prueba del 9-10 dic se descartaron 78 registros (unas 13 h) y tambien se perdio `/error.log`. Ahora cada lectura es un **fichero propio** `/bl_NNNNNN.txt`: un corte solo puede perder el ultimo, y los registros corruptos se descartan de uno en uno.
- **Agregado: guarda de bajo voltaje.** Por debajo de **3,4 V** el firmware deja de escribir en SPIFFS (con aviso en el log) para que la placa pueda morir con el sistema de ficheros consistente.
- **Agregado:** `hayBacklogPendiente()` y `backlogPendientes()` en `OfflineManager`.
- **Cambiado: version** a `v5.3.19-MQTT`.

## v5.3.18-MQTT - 2026-12-09

- **Cambiado: la web muestra la batería en porcentaje** (`85 % (4.06 V)`) en lugar de solo el voltaje, con tabla de descarga típica de Li-ion 18650 e interpolación por tramos. En `undervoltage` se añade `Baja` y se mantiene el color de error; `absent` sigue como «Ausente».
- **Cambiado: versión** a `v5.3.18-MQTT`.

## v5.3.17-MQTT - 2026-12-09

- **Cambiado: el respaldo offline pasa de 1 lectura/hora a 1 cada 10 minutos** (`OFFLINE_SAVE_INTERVAL_MS` 3600000 → 600000). En SPIFFS caben ~1.100 registros de ~700 B (~800 KB), así que a 10 min hay cobertura para ~7 días, más que la autonomía real de la batería (~5 días a 20-25 mA): el backlog no se llena antes de que se agote la energía.
- **Cambiado: versión** a `v5.3.17-MQTT`.

## v5.3.16-MQTT - 2026-12-09

- **Cambiado: en un corte de energía el WiFi ya no se enciende cada hora.** No tiene sentido: si falta la corriente, el router también está apagado, así que las ventanas de 90 s por hora solo gastaban batería sin poder publicar ni consultar nada. Ahora el WiFi se apaga hasta que vuelva la corriente y solo el backlog guarda lecturas; al restablecerse `isMainsOk()`, `processBacklog()` vuelca todo lo acumulado.
- Se eliminan `VENTANA_MS`, `PERIODO_MS`, `proximaVentana` y `ventanaFin`.
- **Cambiado: versión** a `v5.3.16-MQTT`.

## v5.3.15-MQTT - 2026-12-09

- **Corregido: el modo batería no sincronizaba nunca porque intentaba primero una red WiFi que ya no existe.** Las redes guardadas que no aparecen en el escaneo se añadían con `rssi = 0`, y al ordenar de mayor a menor señal quedaban las primeras (0 dBm parece mejor que -58). El firmware gastaba ~100 s (5 intentos) en `INFINITUM181E_EXT` antes de probar la red real, y la ventana de sincronización en modo batería dura 90 s: se cerraba antes de conectar. Ahora esas redes se marcan con RSSI -127, se ordenan al final y las descarta el filtro de -85 dBm.
- Incluye la corrección de `battery_voltage: 0` / `absent` de v5.3.14 (el ADC de respaldo de `vbatPin` sin divisor).
- **Cambiado: versión** a `v5.3.15-MQTT`.

## v5.3.14-MQTT - 2026-12-09

- **Corregido: `battery_voltage: 0` y `battery_status: "absent"` con la célula a 4,2 V.** Cuando una lectura del INA219 fallaba (NAN), `checkVoltage()` caía al ADC de respaldo de `vbatPin`, pero en esta placa el divisor se quitó y el pin flota en 0 V, así que publicaba "batería ausente" durante un minuto. Ahora, si el INA ya ha dado lecturas válidas, un fallo puntual de I2C se ignora y se conserva la última tensión buena; sólo tras 10 chequeos seguidos sin lectura se vuelve al ADC.
- **Cambiado: versión** a `v5.3.14-MQTT`.

## v5.3.13-MQTT - 2026-12-09

- **Corregido: `GET /api/wifi/scan` devolvía siempre `[]`.** El handler leía `WiFi.scanComplete()` en vez de la lista que ya rellena `wifiScanTask` (`wifiNetworks`, desde `WiFiManager::scanNetworks()`); con `-1` (`WIFI_SCAN_RUNNING`) no encajaba en ninguna rama. Ahora sirve esa caché y, si está vacía, pide un escaneo a la tarea.
- **Cambiado: versión** a `v5.3.13-MQTT`.

## v5.3.12-MQTT - 2026-12-09

- **Corregido: el actualizador automático se autodesactualizaba a la versión anterior en cada arranque.** `claveVersion()` sumaba los dígitos de cada campo en vez de acumularlos (`factor[]` + `clave +=`), así que `v5.3.11` producía la clave `50302`, menor que la de `v5.3.8` (`50308`): al arrancar, GitHub devolvía v5.3.8 («última») y la placa la instalaba sola, perdiendo cualquier versión con parche de dos cifras. Ahora cada campo se acumula (`"11"` → 11) y la clave es `mayor*1000000 + menor*1000 + parche`.
- Incluye los arreglos de escaneo WiFi de v5.3.9/v5.3.11 (modo STA antes de escanear, `WIFI_SCAN_RUNNING` ya no se trata como error).
- **Cambiado: versión** a `v5.3.12-MQTT`.

## v5.3.11-MQTT - 2026-12-09

- **Corregido: los OTA anteriores se revertían solos a los ~2 minutos.** La app nueva arrancaba en estado `PENDING_VERIFY` y, al no llamar a `esp_ota_mark_app_valid_cancel_rollback()`, el bootloader devolvía la placa al firmware anterior en el siguiente reinicio. Por eso los parches de v5.3.9/v5.3.10 solo se veían durante dos minutos. Ahora `setup()` marca la app como válida al arrancar.
- **Cambiado: versión** a `v5.3.11-MQTT`.

## v5.3.10-MQTT - 2026-12-09

- **Corregido: el escaneo de redes daba error aunque funcionaba.** El código trataba `-1` (`WIFI_SCAN_RUNNING`, escaneo en curso) como fallo: lanzaba el fallback síncrono encima del asíncrono y abortaba el bucle de espera al primer tick. Ahora solo `WIFI_SCAN_FAILED` (-2) se considera fallo y el bucle espera mientras el escaneo siga en curso.
- **Cambiado: versión** a `v5.3.10-MQTT`.

## v5.3.9-MQTT - 2026-12-09

- **Corregido: el escaneo de redes WiFi fallaba siempre** (`❌ Error al escanear redes WiFi (síncrono)`) y la web se quedaba sin lista de redes, imposibilitando añadir una red nueva. Causa: `WiFiManager::scanNetworks()` se llamaba antes de fijar el modo, con la radio en `WIFI_OFF`, y `esp_wifi_scan_start` devolvía `-2`. Ahora se fija `WiFi.mode(WIFI_STA)` (con `setSleep(false)` y TX 8,5 dBm) antes de escanear.
- **Agregado: el fallo de escaneo registra el código numérico** devuelto por el driver, para distinguir un problema de estado de uno de radio.
- **Cambiado: versión** a `v5.3.9-MQTT`.

## v5.3.8-MQTT - 2026-12-09

- **Cambiado: potencia de transmisión WiFi de 19,5 dBm a 8,5 dBm** (`WiFi.setTxPower(WIFI_POWER_8_5dBm)` en `connectWithRetries` y en `startAPMode`). A 19,5 dBm el pico de la radio (~240 mA) tumbaba la alimentación de la placa al arrancar y entraba en bucle de reinicios con motivo `POWERON` justo al escanear/conectar. Se pierde algo de alcance.
- **Cambiado: versión** a `v5.3.8-MQTT`.

## v5.3.7-MQTT - 2026-12-08

- **Corregido: la causa real de los reinicios por `Panic/Crash`.** `prepareCORSResponse()` creaba un objeto `AsyncWebServerResponse` (con tres cabeceras CORS) que en `/sensor_data` y `/esp_status` **nunca se enviaba ni se liberaba**: cada consulta del panel filtraba ~1-2 KB. Con la web abierta (`/sensor_data` cada 5 s y `/esp_status` cada 10 s) el heap caía ~10 KB cada 30 s y el ESP32 acababa en panic a los ~15 minutos. Ahora la respuesta se crea **con el cuerpo** y se envía, así que el framework la libera; las cabeceras CORS se mantienen.
- **Cambiado: versión** a `v5.3.7-MQTT`.

## v5.3.6-MQTT - 2026-12-08

- **Corregido: fuga de heap que acababa en `Panic/Crash` (~10 KB cada 30 s).** El temporizador SSE publicaba el JSON del sensor cada 5 s aunque la pestaña del panel estuviera en segundo plano; `AsyncEventSource` encolaba los mensajes que el cliente no drenaba (~1,7 KB por envío) hasta agotar el heap. El SSE queda desactivado: `data/index.html` ya consulta `/sensor_data` cada 5 s por `fetch`, así que el panel no pierde ninguna función.
- **Cambiado: versión** a `v5.3.6-MQTT`.

## v5.3.5-MQTT - 2026-12-08

- **Corregido: reinicios por `Panic/Crash` cuando el heap se agotaba.** Con RSSI en el límite (-68/-70 dBm) el umbral `MIN_RSSI` de -70 dBm desconectaba un enlace que funciona perfectamente, y los paquetes MQTT se acumulaban en la cola de salida (~1 KB cada uno). Se baja el umbral a **-80 dBm**.
- **Agregado: watchdog de cola MQTT.** Si con MQTT "conectado" el heap cae por debajo de 95 KB, se vacía la cola y se reconecta (hasta una vez cada 2 min): una conexión zombie mantenía `connected()` en true y la cola crecía sin límite.
- **Cambiado: el reinicio por heap crítico pasa de 45 KB a 55 KB**, para reiniciar de forma controlada antes de que falle una reserva de memoria (el panic ocurría cerca de los 40 KB).
- **Agregado: diagnóstico en el log cada 20 publicaciones** (`📤 MQTT id=… heap A→B`) para ver si la cola de salida está reteniendo paquetes.
- **Cambiado: versión** a `v5.3.5-MQTT`.

## v5.3.4-MQTT - 2026-12-08

- **Agregado: modo batería.** Con la red eléctrica cortada (detectada por el INA219) y tras 3 min de gracia, se desconecta el MQTT y se apaga el WiFi (`WiFi.mode(WIFI_OFF)`), que es lo que más consume. Cada hora se enciende 90 s para vaciar el backlog y volver a apagarlo; al volver la red se reactiva al instante. Con la placa a batería se pasa de ~279 mA a ~80 mA.
- **Agregado: la hora exacta del corte queda en el log**, en formato `🔋 Corte de energía a las 12:34:56 — funcionando a batería`, y la del restablecimiento. Visible en `/logview` y en `/downloadLog`.
- **Agregado: corriente y potencia del INA219 en el panel web** (`/sensor_data` → `battery_current`, `battery_power`, `mains_power`), con dos tarjetas nuevas junto a la de batería.
- **Cambiado: el NeoPixel ya no queda encendido.** Da un latido de 3 s cada 30 s con el color de estado (rojo sin WiFi, ámbar sin MQTT, naranja batería baja, verde OK) y se apaga el resto del tiempo. Con corte de red sigue siendo lámpara blanca fija.
- **Agregado: aviso de OTA en el NeoPixel**, azul pulsante mientras se escribe el firmware.
- **Cambiado: versión** a `v5.3.4-MQTT`.

## v5.3.3-MQTT - 2026-12-08

- **Agregado: detección de corte de energía eléctrica sin hardware extra**, deducida del signo de la corriente del INA219 (corriente negativa = el cargador está metiendo; positiva = la célula alimenta la placa). El estado se publica como `mainsPower` en la telemetría y cada cambio se registra en `/logview` y se avisa por Telegram.
- **Agregado: modo ahorro automático a batería.** Sin red, la telemetría pasa de publicar cada 3 s a cada 60 s y se activa el *modem sleep* del WiFi; al volver la red se restaura el ritmo normal.
- **Agregado: el NeoPixel se pone en blanco a plena potencia mientras no hay red** (lámpara de emergencia). Al volver la red recupera el brillo 60 y los colores de estado.
- **Cambiado: versión** a `v5.3.3-MQTT`.

## v5.3.2-MQTT - 2026-12-08

- **Corregido: la interfaz mostraba "Batería ausente" aunque la célula estuviera puesta.** El estado lo decidía solo el ADC de `vbatPin` (divisor 2:1); si el divisor no está conectado (por ejemplo al llevar el positivo de la célula al INA219), lee 0 V y lo interpreta como ausente. Ahora `checkVoltage()` usa la lectura del **INA219 cuando está presente** y solo cae al ADC si no hay INA.
- **Cambiado: la evaluación de estado y sus logs se extraen a `evaluarVoltaje()`**, compartida por ambas fuentes (mismos umbrales `minDetectVoltage` / `voltageThreshold`).
- **Cambiado: versión** a `v5.3.2-MQTT`.

## v5.3.1-MQTT - 2026-12-07

- **Corregido: el INA219 solo se detectaba al arrancar.** Si no respondía en `setup()`, quedaba desactivado hasta el siguiente reinicio. Ahora `loopPowerMonitor()` reintenta la inicialización cada 5 s y, al recuperarse, vuelve a publicar `batteryVoltage`/`batteryCurrent`/`batteryPower` sin reiniciar.
- **Corregido: al perder el INA219 se conservaba la última lectura.** Ahora `batVolts` pasa a `NAN` y `getBatterySnapshot()` devuelve `false`, así que no se publican datos de batería obsoletos ni el LED se pone naranja por un voltaje viejo.
- **Cambiado: los eventos del INA219 se escriben en el log del panel** (`writeLog`), visibles en `/logview`: detectado, no detectado, reconectado y dejó de responder.
- **Cambiado: versión** a `v5.3.1-MQTT`.

## v5.3.0-MQTT - 2026-12-07

- **Agregado: monitoreo de batería con INA219 (I2C 0x40)** en el módulo nuevo `src/PowerMonitor.cpp`. Lee el shunt (0,1 Ω en el positivo de la célula, LSB 10 µV) y el voltaje de bus (LSB 4 mV) y publica `batteryVoltage`, `batteryCurrent` y `batteryPower` en la telemetría MQTT. Si el INA219 no responde, los campos se omiten y la estación sigue normal.
- **Agregado: NeoPixel de estado en GPIO27** (`Adafruit_NeoPixel`, 1 LED, brillo 60). Colores: rojo = sin WiFi, ámbar = WiFi sin MQTT, naranja = batería baja (<3,4 V), verde = todo OK.
- **Cambiado: versión** a `v5.3.0-MQTT` para publicar por canal BETA (prerelease).

## v5.2.9-MQTT - 2026-10-06

- **Corregido: el chequeo horario de OTA volvía a aplicar `loadState()` sobre el BSEC en marcha.** En `src/main.cpp`, cuando `checkForUpdates()` no encontraba nueva versión, el bloque horario ejecutaba `loadState()` cada `config.updateOta`. Aplicar el estado de calibración NVS mientras el sensor BSEC ya está inicializado y funcionando provoca, en algunos sensores (caso de PlantaBaja), `BSEC_E_DOSTEPS_VALUELIMITS (-2)` persistente. Ahora `loadState()` solo se invoca en `setup()` (arranque) y **nunca** en los chequeos periódicos; solo se llama tras una OTA exitosa (`downloadAndUpdate()` reinicia el dispositivo). Esto evita que cada 6h el sensor se "reinicialice" desde NVS.
- **Cambiado: intervalo de chequeo OTA por defecto a 6 horas para todos los dispositivos.** `config.updateOta` pasa de 1h (3600000) a 6h (21600000) en los defaults de carga/guardado (`src/config.cpp`). El valor de configuración existente (si el dispositivo lo tiene guardado) no cambia, pero los nuevos dispositivos/fábrica usan 6h. The value stored in config.json on each device remains unchanged unless rewritten via `/config`. 

## v5.2.8-MQTT - 2026-10-05

Diagnóstico de los problemas de comunicación entre Plantas Baja y Alta (el broker Mosquitto de `192.168.1.107` es la máquina de este repo).

- **Corregido (CRÍTICO): la estación se quedaba MUERTA en silencio ante un error de sensor BSEC.** `checkIaqSensorStatus()` (`src/BME_Sensor.cpp`) caía en un bucle infinito `for(;;)` ante cualquier `bsecStatus < BSEC_OK`, congelando `loop()` para siempre: morían la lectura del sensor, el heap-log y el MQTT, mientras el servidor web seguía respondiendo (corre en su propia tarea) y hacía creer que la estación estaba viva. **PlantaBaja (`.75`) llevaba ~4 h congelada así**: su última línea de log era `BSEC error code : -2`. Ese `-2` es `BSEC_E_DOSTEPS_VALUELIMITS`, que en este equipo aparece **durante la calibración inicial** del BSEC (señal de gas fuera de rango) y es transitorio. Ahora se registra el error **una sola vez por código** (antes `writeLog()` escribía en SPIFFS en cada vuelta de `loop()`), se enciende el LED de error y **la estación sigue operando** con el resto de datos.
- **Corregido: Mosquitto expulsaba a las estaciones por timeout de keepalive** (15 desconexiones seguidas solo de PlantaAlta en el log del broker). `setKeepAlive()` no se llamaba nunca y el default de `espMqttClient` es 15 s, mientras Mosquitto expulsa a 1,5× (22,5 s): con los bloqueos de `loop()` (drenado de backlog, acciones MQTT) el PINGREQ se retrasaba y se caía la sesión. Ahora `mqttClient.setKeepAlive(30)` (`src/MQTTManager.cpp`).
- **Corregido: las 5 estaciones aparecían "offline" para siempre** en `estacion/reporte/<ubicacion>`. El LWT se guardaba retenido (`{"status":"offline"}`) y nunca se publicaba un "online" retenido que lo sustituyese; además `resetMQTTClient()` corta la conexión a lo bruto (`disconnect(true)`), disparando el LWT en cada transición de WiFi. Ahora `onMqttConnect()` publica `{"ubicacion","status":"online","firmware"}` con `retain=true`.
- **Corregido: las 5 estaciones publicaban telemetría al mismo tópico `casa`**, distinguibles solo por el campo `location` del JSON (cualquier consumidor que no discrimine mezcla las estaciones). Nuevo helper `getTelemetryTopic()` → `casa/plantabaja`, `casa/plantaalta`, etc. Lo usan **tanto la publicación en tiempo real como el reenvío del backlog**, para que los datos históricos no acaben en otro tópico. Los consumidores con comodín (`#`) no se ven afectados.
- **Corregido: la estación se autodesactualizaba a una versión más antigua en cada arranque** (`src/ota_update.cpp`). `checkForUpdates()` comparaba por **igualdad** (`newVersion == version`): cualquier versión distinta de la local se consideraba "nueva", así que una estación con una imagen más reciente (instalada a mano o venida del canal BETA) se descargaba y regrababa el firmware del canal ESTABLE en cada boot, en medio segundo. Fue lo que hizo que PlantaBaja volviera a v5.2.7 tres veces seguidas durante el diagnóstico y pareciera que los arreglos "no se aplicaban" (era la v5.2.7 congelada reinstaleándose). Ahora la comparación es **numérica** (`claveVersion()`: `v5.2.8-MQTT` → 50208) y solo actualiza si lo remoto es **mayor**; si GitHub va por detrás, lo dice y no degrada.
- **Corregido (protección del sensor BSEC): `updateState()` ya no guarda estado en NVS cuando el BSEC está en error.** Con precisión 0 la regla de guardado se cumplía en cada vuelta y `getState()` sobre una señal de gas fuera de rango envenenaba la calibración (`src/BME_Sensor.cpp`).
- **Corregido: desbordamiento de 1 byte y lectura fuera de rango** al ensamblar payloads MQTT fragmentados (`src/MQTTCommands.cpp`). El guard era `index + len <= sizeof(incomingPayload)` (1024) y después se escribía `incomingPayload[total] = '\0'`: con `total == 1024` escribía fuera del array, y con `total > 1024` el `memcpy` se saltaba pero `String(incomingPayload, total)` leía fuera de rango. Ahora el guard es estricto y un payload que no cabe se descarta con aviso.
- **Nota de diagnóstico:** el `BSEC error code : -2` de PlantaBaja **no era un sensor muerto**: es `BSEC_E_DOSTEPS_VALUELIMITS` mientras la señal de gas está fuera de rango durante la calibración inicial. Con el cuelgue eliminado la estación publica con normalidad (28,2 °C / 97993 hPa / IAQ 113) y su precisión de IAQ subió a 3.

## v5.2.6-MQTT - 2026-09-11

- **Corregido:** Rollback OTA descartaba imágenes buenas (v5.2.4/v5.2.5) en todas las unidades al reiniciar. La confirmación de la imagen (`PENDING_VERIFY`) estaba después de llamadas de red colgables (`sendTelegramMessage` HTTPS, `checkForUpdates`, `syncClock`) en `setup()`; si la imagen sin confirmar se colgaba ahí, el bootloader la revertía a v5.2.3. Ahora la imagen se confirma de inmediato al inicio de `setup()`, justo tras `loadConfig()` y ANTES de cualquier llamada de red/sensor (`esp_ota_mark_app_valid_cancel_rollback` incondicional cuando el estado es PENDING). El failsafe del bootloader por crash repetido queda intacto.

## v5.2.5-MQTT - 2026-09-11

- **Corregido:** Auto-rollback OTA descartaba imágenes buenas en unidades con asociación WiFi lenta (repetidores INFINITUM de plantabaja/exterior). El check `PENDING_VERIFY` de `setup()` ejecutaba rollback si el WiFi no estaba conectado en ese instante del arranque. Ahora NO se hace rollback por falta de WiFi al boot: la imagen se confirma en `loop()` (`esp_ota_mark_app_valid_cancel_rollback`) en cuanto WiFi conecta. El failsafe del bootloader por crash repetido queda intacto.
- **Corregido:** Versión sincronizada (`src/config.cpp`, `README.md`) tras el despliegue de v5.2.4-MQTT.

## v5.2.7-MQTT - 2026-09-23

- **Corregido:** Conexión WiFi con repetidores INFINITUM (PlantaBaja/Exterior). `connectToBestWiFi()` ahora escanea redes por RSSI y prioriza la mejor señal; salta redes con RSSI < -85 dBm; `WiFi.setSleep(false)` desactiva modem sleep para evitar desconexiones; monitoreo proactivo de RSSI cada 60s con reconexión automática si señal < -70 dBm. Timeout de conexión aumentado a 15s y 5 intentos. Endpoint `/esp_status` y `/sensor_data` incluyen `rssi` para diagnóstico remoto. Timeout del monitoreo aumentado a 15s.

## Unreleased - 2026-09-06

- **Cambiado:** Cooldown del envío a **ThingSpeak** en Node-RED (`nodered_flow.json`, nodo «Limitador por Dispositivo») de **20 s a 5 min (300000 ms)** para no agotar la cuota gratuita (3M mensajes/año) antes de su renovación (2027-02-06). Con 4 dispositivos el consumo proyectado baja de ~12.000 a **~1.150 msgs/día** (~176K hasta la renovación, frente a ~539K disponibles).
  - Se despliega editando `~/.node-red/flows.json` en el servidor (192.168.1.107) y reiniciando `nodered.service`; respaldo en `flows.json.bak`.
- **Agregado:** Automatización para recuperar resolución tras la renovación: script idempotente `/usr/local/bin/thingspeak_bajar_a_60s.py` + cron `0 3 6 2 *` que el 2027-02-06 baja el cooldown a **60 s** (cubre el año con margen con 4 dispositivos: ~2,1M/3M).
- **Documentado:** Límites de la cuenta gratuita de ThingSpeak (FAQ oficial): **3M mensajes/año**, **4 canales** máximo, intervalo mínimo de actualización de **15 s**. Un 5º dispositivo requiere plan de pago (Home: 33M msgs/año y 10 canales).
- **Nota histórica (por qué no se agotaba antes):** hasta 2025-11 el ESP32 publicaba por MQTT cada 60 s; `src/main.cpp` pasó a 3 s (commit `34f215a`) y se añadió el modo multi-dispositivo con limitador de 20 s por dispositivo (commit `a7d9952`), disparando el consumo a ~11-12K msgs/día en el ciclo actual.

## v5.2.4-MQTT - 2026-09-10

- **Corregido:** Timeouts de keepalive en MQTT: los ESP32 conectaban al broker pero Mosquitto los expulsaba con `has exceeded timeout, disconnecting` (se quedaban mudos por el *modem sleep* del WiFi, que retrasaba los PINGREQ de la tarea síncrona de espMqttClient).
  - `src/MQTTManager.cpp`: `WiFi.setSleep(false)` añadido en `setupMQTT()` para desactivar el ahorro de energía del modem Wi-Fi y mantener el flujo de PINGREQ dentro del keepalive de 15 s.
  - Elimina las falsas alertas «🚨 Broker MQTT inaccesible (WiFi OK)» del watchdog de broker.
- `src/config.cpp`: versión sincronizada a `v5.2.4-MQTT` (precaución OTA: el módulo compara `version` con el `tag_name` del release).

## v5.2.3-MQTT - 2026-08-21

- **Agregado:** Watchdog de broker MQTT en `src/main.cpp` que detecta la caída del broker (Raspberry/Mosquitto) aunque el WiFi siga operativo — reconfiguración de red, cambio de IP del broker o Mosquitto detenido:
  - Si hay WiFi pero MQTT no logra mantener la conexión durante 15 s, se registra en el log, se notifica por Telegram una única vez por evento y se activa el backlog.
  - Diferencia explícitamente "caída del broker" de "caída del WiFi", cerrando el hueco donde los datos se perdían sin respaldo.
- **Cambiado:** Intervalo de respaldo offline mantenido en **1 hora** (`OFFLINE_SAVE_INTERVAL_MS = 3600000`) en `src/main.cpp` para no saturar la memoria SPIFFS; la primera escritura al entrar en el modo offline es **inmediata**, evitando perder datos al inicio de una caída del broker.
- **Corregido:** `publishSensorData()` en `src/MQTTManager.cpp` ahora respalda a backlog inmediatamente cuando `mqttClient.connected()` es `false` (broker inaccesible aunque el WiFi esté OK), en lugar de descartar los datos durante la ventana previa a la desconexión TCP.
- `src/config.cpp`: versión sincronizada a `v5.2.3-MQTT` (precaución OTA: el módulo compara `version` con el `tag_name` del release).

## v5.2.2-MQTT - 2026-08-10

- **Cambiado:** Migración de la capa MQTT de `AsyncMqttClient` (con su pila `AsyncTCP-esphome`) a **`espMqttClient`** (v1.7.3, síncrono sobre `WiFiClient`), eliminando la fuga de memoria de fondo que persistía incluso con QoS 0 (~230 B/s ≈ ~700 B por publicación cada 3 s, acumulables a ~220 KB/hora con QoS 1).
  - `lib/espMqttClient/`: librería vendida en el repositorio (patrón del proyecto), sin dependencias (`library.json`) para evitar traer `ESP32Async/AsyncTCP` v3.x, API-incompatible con `AsyncTCP-esphome`.
  - `AsyncTCP-esphome@^2.1.3` se mantiene únicamente para `ESPAsyncWebServer-esphome` (servidor web); el camino MQTT ya no usa AsyncTCP.
  - `src/MQTTManager.cpp` / `include/MQTTManager.h`: `espMqttClient mqttClient;`, callbacks adaptados (`onConnect(bool)`, `onDisconnect(espMqttClientTypes::DisconnectReason)`, `onMessage(...)` con `const uint8_t*`); `resetMQTTClient()` ya no usa *placement new*: `disconnect(true)` + `clearQueue()` + `setupMQTT()` + `connectToMqtt()`.
  - `src/MQTTCommands.cpp` / `include/MQTTCommands.h`: `setupMQTTWill`, `subscribeMQTTCommands` y `handleMqttMessage` adaptados a la nueva API; publicaciones y Will con `const uint8_t*` + longitud.
  - `src/main.cpp` y `src/OfflineManager.cpp`: comentarios de integración actualizados (sin cambios funcionales).
- **Corregido:** El bucle de procesamiento del backlog en `src/main.cpp` (envío por lotes con `MAX_BATCH=5`) se disparaba con demasiada frecuencia al reanudar la conexión MQTT.
  - Se reduce la carga procesando el backlog por lotes cada `OFFLINE_SAVE_INTERVAL_MS` (1 hora) en lugar de hacerlo continuamente, preservando memoria durante la recuperación.
- `src/config.cpp`: versión sincronizada a `v5.2.2-MQTT` (precaución OTA: el módulo compara `version` con el `tag_name` del release).

## v5.2.1-MQTT - 2026-08-10

- **Corregido:** Fuga de memoria en la capa de red MQTT que agotaba el heap tras horas de operación y dejaba el dispositivo sin red (WiFi no podía reinicializar: `esp_wifi_init` → `ESP_ERR_NO_MEM`).
  - `src/MQTTManager.cpp`: las publicaciones de telemetría en tiempo real (`publishSensorData()`) pasan de QoS 1 a **QoS 0**. Cada mensaje QoS 1 generaba un PUBACK entrante del broker que el flujo RX de `AsyncTCP-esphome` retenía (~184 B por publicación, liberados solo al caer la conexión TCP). Al publicar cada 3 s, la fuga era de ~220 KB/hora. Con QoS 0 desaparecen los PUBACK entrantes; es apropiado para telemetría periódica donde la pérdida puntual de un dato es tolerable.
  - `src/main.cpp`: añadido **watchdog de heap** como red de seguridad: si el heap libre baja de 45 KB, se registra en `/error.log` y el dispositivo se reinicia para recuperar memoria antes del punto de no retorno.

## v5.2-MQTT - 2026-08-10

- **Corregido:** `processBacklog()` publicaba en el broker cualquier línea del archivo de respaldo, incluyendo registros corruptos/basura (p.ej. `{}` residuales de sesiones v5.0.x), contaminando MQTT, Node-RED e InfluxDB con datos vacíos.
  - `src/OfflineManager.cpp`: cada registro se valida con `deserializeJson()` antes de publicarlo, exigiendo los campos `location`, `fechaHora` y `temperature` (todo registro legítimo generado por `populateSensorJson()` los incluye).
  - Los registros inválidos se descartan (no cuentan en el lote `MAX_BATCH`), se registran en `/error.log` y quedan eliminados del archivo, evitando que se reenvíen en llamadas posteriores.

## v5.1-MQTT - 2026-08-10

- **Corregido:** El Auto-Rollback OTA se disparaba también durante caídas de WiFi en tiempo de ejecución: al agotar los reintentos de conexión, `connectToBestWiFi()` marcaba la imagen como inválida (`esp_ota_mark_app_invalid_rollback_and_reboot()`) y el dispositivo arrancaba con la versión anterior en lugar de ejecutar la lógica de backlog.
  - `src/WiFiManager.cpp`: `connectToBestWiFi()` ya no ejecuta rollback ni reinicio al agotar los reintentos; devuelve `false` y se activa el modo AP, manteniendo la lógica offline/backlog.
  - `src/main.cpp`: el rollback de OTA ahora solo se evalúa al arrancar para imágenes recién instaladas, comprobando el estado `ESP_OTA_IMG_PENDING_VERIFY` de la partición en ejecución mediante `esp_ota_get_state_partition()`:
    - Si la imagen nueva arranca con WiFi conectado → `esp_ota_mark_app_valid_cancel_rollback()` (se confirma la actualización).
    - Si la imagen nueva arranca sin WiFi → rollback a la partición anterior (fail-safe OTA real).
    - Si la imagen ya fue confirmada (no `PENDING_VERIFY`), **nunca** se hace rollback, solo modo AP/backlog.

## v5.0.11-MQTT - 2026-08-08

- **Agregado:** Comandos MQTT duales para operar la estación de forma remota (individual + broadcast), con respuestas JSON por MQTT.
  - Nuevos `include/MQTTCommands.h` y `src/MQTTCommands.cpp`:
    - `getLocationTag()` normaliza la ubicación (`config.location`) a minúsculas y guiones bajos para usar como tag en tópicos.
    - Suscripción dual en `subscribeMQTTCommands()`: `estacion/<ubicacion>/comando` (individual) y `estacion/all/comando` (broadcast).
    - `handleMqttMessage()` reconstruye payloads fragmentados y despacha al manejador.
    - Comandos soportados: `ip`, `estado`, `clima`, `metricas`, `reiniciar` (reinicio no bloqueante tras 1s) y `actualizar` (programa la OTA con jitter aleatorio de 1–10 s en broadcast; 1 s en individual).
    - `publishReport()` envía la respuesta JSON en `estacion/reporte/<location>`.
  - LWT (Last Will) configurado en `setupMQTTWill()`: al caer el dispositivo publica `{"ubicacion":..., "status":"offline"}` con retain en el tópico de reporte, de modo que cualquier suscriptor (p.ej. Node-RED) detecta la desconexión al instante.
  - Integración en `src/MQTTManager.cpp`: `onMqttConnect()` suscribe los comandos y `onMessage` registrado; `setupMQTT()` configura el Will.
  - `src/main.cpp`: `processPendingMqttActions()` en el `loop()` procesa reinicios/OTAs programados sin bloquear.
  - Consolidado con el flujo Node-RED (agregación de respuestas en ventana de 3 s y alertas por Telegram).

## v5.0.10-MQTT - 2026-08-08

- **Corregido:** Panic/Crash al descargar el log desde la interfaz web (`/downloadLog` y `/logview`).
  - El acceso concurrente a SPIFFS desde la tarea del loop (`writeLog()` cada ~30 s, más SSE/exención) mientras el servidor AsyncWebServer leía el mismo `/error.log` podía corromper la FS interna y provocar el panic.
  - Añadido `spiffsMutex` global (`SemaphoreHandle_t`) en `src/config.cpp` que serializa todo acceso a SPIFFS.
  - `writeLog()`, `handleDownloadLog()` y `/logview` ahora toman el mutex antes de abrir/leer/escribir y lo liberan al terminar.
  - Invés de `request->send(SPIFFS, ...)` (streaming asíncrono que reabre el archivo fuera del mutex), `/downloadLog` lee el archivo completo →String bajo el mutex y lo envía como respuesta en memoria (el log está limitado a `MAX_LOG_SIZE=10 KB`).

## v5.0.9-MQTT - 2026-08-08

- **Corregido:** Panic de stack (`Stack canary watchpoint triggered (loopTask)`) durante la OTA al arrancar, que entraba en bucle infinito (OTA → crash → reboot). El algoritmo de descarga anidaba hasta 4 objetos `WiFiClientSecure`+`HTTPClient`+JSON en el stack del loopTask.
  - `checkForUpdates()` ahora **retorna** la URL de descarga (`String`) y cierra su HTTP antes de liberar el stack, eliminando las funciones redundantes `getFirmwareURL()` y `getFinalURL()`.
  - `downloadAndUpdate(const String &firmwareURL)` recibe la URL directamente y gestiona el redirect 302 de GitHub con `setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)`.
  - El búfer de descarga se movió al heap (`malloc(2048)` en lugar de stack) para no consumir stack del loop `loopTask`.
  - Stack del loop aumentado de 16384 a 32768 bytes (`platformio.ini`).

## v5.0.8-MQTT - 2026-08-08

- **Corregido:** El MQTT ya no queda incapaz de reconectarse tras una caída/reconexión WiFi. El `AsyncClient` TCP interno de `AsyncMqttClient` queda con estado corrupto después de una desconexión WiFi y `connect()` repetido (guard de 15s) reintentaba infinitamente con motivo `TCP_DISCONNECTED`.
  - Nueva función `resetMQTTClient()` en `src/MQTTManager.cpp` que **reconstruye el objeto** `AsyncMqttClient` con placement-new (método recomendado para la librería), pone `lastMqttRetry = 0` para permitir reconexión inmediata y vuelve a configurar credenciales/servidor.
  - En `src/main.cpp` `loop()` se detecta la **transición de WiFi de off→online**: al reconectar, se llama `resetMQTTClient()` exactamente una vez.
  - `setupMQTT()` ahora solo crea `mqttReconnectTimer` si aún no existe (evita fugas de timers al reconstruir repetidamente).

## v5.0.7-MQTT - 2026-08-08

- **Corregido:** La descarga OTA ya no se cuelga ni falla permanentemente si la conexión TLS con el CDN de GitHub se corta a mitad de descarga (error `(-76)` en `ssl_client.cpp`).
  - `downloadAndUpdate()` en `src/ota_update.cpp` ahora reintenta hasta **3 veces** la descarga completa (nueva conexión HTTP+TLS por intento).
  - Se añadió **timeout de estancamiento** (`STALL_TIMEOUT_MS = 30000`): si no llegan datos durante 30s se aborta el intento y se reintenta en lugar de quedarse en `while (written < contentLength)` indefinidamente.
  - Búfer de lectura ampliado de `1024` a `2048` bytes para reducir número de llamadas de red.
  - Se hace `Update.abort()` al fallar cada intento para dejar la partición OTA lista para el siguiente, y solo se notifica por Telegram el fallo total (3 intentos agotados).

## v5.0.6-MQTT - 2026-08-08

- **Corregido:** Ráfaga de logs al conectar/reconectar MQTT. Se eliminaron los mensajes de depuración del cabecera de `connectToMqtt()` (`********` y `📡 Intentando conectar a MQTT...`) que se imprimían en cada vuelta del `loop()` (CASO B) a pesar del guard de 15 s. `connectToMqtt()` queda silencioso salvo cuando de verdad ejecuta `mqttClient.connect()`.
- **Corregido:** `abort()` (`bad_alloc` → `std::terminate`) durante la descarga OTA. El crash provenía del poll del frontend (`/esp_status` cada 10s y SSE `/events` cada 5s) que con el heap drenado por la OTA lanzaba una excepción C++ no capturada en `request->send`. Ahora:
  - `handleESPStatus()` en `src/web_server.cpp` responde `202/503 {"ota":true}` sin asignar `String`/JSON cuando `otaInProgress`.
  - `sendSSEData()` y el callback del `sseTimer` devuelven temprano si `otaInProgress` (no construyen `getSensorJson()`).

## v5.0.5-MQTT - 2026-08-08

- **Agregado:** Temporizador de reintento MQTT no bloqueante en `src/MQTTManager.cpp` — variable global `unsigned long lastMqttRetry = 0;` y constante `MQTT_RETRY_INTERVAL_MS = 15000`. `connectToMqtt()` ahora solo ejecuta `mqttClient.connect()` si `WiFi.status() == WL_CONNECTED`, el cliente no está conectado y han transcurrido al menos **15 segundos** desde el último intento, evitando `churn` en la pila de sockets TCP/IP. Todas las vías de reconexión (el timer de 10s de `mqttReconnectTimer` y el bucle principal) pasan por este guard.
- **Cambiado:** En `src/main.cpp`, el bloque CASO B de reconexión MQTT ahora delega en `connectToMqtt()` (que aplica el intervalo de 15 s), eliminando el temporizador local `lastMqttAttempt` de 10 s.

## v5.0.4-MQTT - 2026-08-08

- **Agregado:** Reducción del intervalo de guardado offline en `src/main.cpp` de 1 hora a **30 segundos** (`OFFLINE_SAVE_INTERVAL_MS = 30000`) para generar rápidamente múltiples registros durante simulaciones de desconexión Wi-Fi.
- **Refactorizado:** `src/OfflineManager.cpp` — `processBacklog()`:
  - Al iniciar la sincronización, renombra `/backlog.txt` a `/backlog_proc.txt` (`SPIFFS.rename`) para separar la escritura de nuevos registros de la lectura de históricos.
  - Lee los registros con un búfer estático `char lineBuffer[512]` usando `file.readBytesUntil('\n')`, eliminando asignaciones dinámicas de `String` (cero fragmentación de Heap).
  - Envío limitado a un máximo de **5 registros por llamada** (`MAX_BATCH = 5`) con `delay(100)` entre publicaciones para no saturar la cola en RAM de `AsyncMqttClient`; los registros no enviados se conservan en `/backlog_rest.txt` y se renombran para la próxima llamada.
  - Elimina `/backlog_proc.txt` al vaciar todo el archivo.

## v5.0.3-MQTT - 2026-08-08

- **Agregado (diagnóstico):** Impresiones temporales de `ESP.getFreeHeap()` ANTES y DESPUÉS de las rutinas de armado/publicación MQTT (`publishSensorData`), de lectura/escritura NVS (`loadState`/`updateState`) y de la tarea de fondo SSE (timer de 5 s) para identificar qué función provoca la bajada de Heap.
- **Corregido:** Cierre estricto de NVS (`Preferences`) en `setupBsecSensor()` (`src/SensorManager.cpp`): la apertura `bsecPrefs.begin("bsec_data", false)` ahora se cierra inmediatamente con `bsecPrefs.end()`, evitando manejadores NVS abiertos que acumulaban memoria.
- **Verificado:** `populateSensorJson()` arma la trama MQTT únicamente con `JsonDocument&` (sin concatenaciones masivas de `String`); `handleDownloadLog` ya sirve `error.log` por stream directo desde SPIFFS (`request->send(SPIFFS, ...)`) sin cargar el archivo en RAM.

## v5.0.2-MQTT - 2026-08-08

- **Corregido:** Crash por `abort()` en Core 1 tras ~7 minutos de ejecución continua, causado por agotamiento de Stack de la tarea `loopTask` combinado con `JsonDocument` locales pesados en el Stack.
- **Agregado:** Monitoreo de memoria Heap en `loop()` (cada 30 s): se registra en el log `ESP.getFreeHeap()` y `ESP.getMinFreeHeap()`, con alerta en Serial cuando quedan menos de 40 KB libres.
- **Optimizado:** `publishSensorData()` en `src/MQTTManager.cpp` ahora usa un `JsonDocument` estático (`static`) y serializa sobre un búfer estático (`char payloadBuffer[1024]`), eliminando el `DynamicJsonDocument` y las asignaciones de `String` en cada publicación MQTT.
- **Configuración:** Aumentado el Stack de la tarea Arduino a 16 KB mediante `-DCONFIG_ARDUINO_LOOP_STACK_SIZE=16384` en `build_flags` de `platformio.ini`.

## v5.0.1-MQTT - 2026-08-08

- **Corregido:** Error de descarga SSL en OTA: el cliente HTTPS (`WiFiClientSecure`) de `downloadAndUpdate()` ahora usa `client.setInsecure()` (omite validación estricta de certificados y ahorra RAM SSL) y aumenta el timeout del socket a 30 segundos (`client.setTimeout(30)`) en `src/ota_update.cpp`.
- **Corregido:** Durante el bucle de descarga del firmware se añaden llamadas periódicas `yield()`/`vTaskDelay(1)` para alimentar el Watchdog y evitar cierres de socket MbedTLS durante la escritura a flash.
- **Optimizado:** Eliminadas las lecturas repetitivas de `config.json` desde SPIFFS durante `loop()` y reintentos de reconexión. `loadSavedNetworks()` y `printWiFiNetwork()` (en `src/WiFiManager.cpp`) ahora usan la configuración y redes Wi-Fi ya cargadas en RAM desde `setup()`; `loadConfig()` solo se ejecuta una vez al arrancar.

## v5.0-MQTT - 2026-08-08

- **Agregado:** Mecanismo de Auto-Rollback OTA (Fail-Safe) para recuperación automática ante fallos tras una actualización:
  - Validación de firmware: Al confirmar la conexión Wi-Fi y el funcionamiento inicial del sistema, `setup()` ejecuta `esp_ota_mark_app_valid_cancel_rollback()` (en `src/main.cpp`) confirmando la imagen como válida y cancelando el rollback pendiente.
  - Recuperación ante fallo: Si la secuencia de conexión Wi-Fi agota todos sus reintentos, `connectToBestWiFi()` (en `src/WiFiManager.cpp`) marca la imagen como inválida con `esp_ota_mark_app_invalid_rollback_and_reboot()` para volver a la partición funcional anterior. Si el arranque no proviene de OTA, se reinicia el sistema normalmente.
  - Requiere el esquema de particiones duales OTA (`otadata` + `ota_0`/`ota_1`) ya presente en `partitions.csv`.

## v4.4.0-MQTT - 2026-08-08

- **Eliminado:** Removido completamente el sistema obsoleto de actualización automática de `index.html` desde GitHub (`checkForIndexUpdate()` y `updateFileFromURL()`), incluyendo las variables globales asociadas (`host`, `url`, `etagFilePath`, `indexURL`). La interfaz web se embebe en el firmware desde el binario (PROGMEM) desde la v4.3.9, por lo que este mecanismo era dead code que consumía recursos y generaba ruido de notificaciones.
- **Optimizado:** El canal Beta (Modo Prueba) ahora consulta la API de GitHub con `?per_page=1` (`/releases?per_page=1`) tanto en `getFirmwareURL()` como en `checkForUpdates()`, reduciendo la respuesta JSON y el tiempo de las llamadas OTA.
- **Cambiado:** El Modo Prueba (canal Beta/Estable) se carga de `Preferences` al inicio de `setup()`, registrando en el log el canal seleccionado para facilitar el diagnóstico de bucles de actualización.

## v4.3.10-MQTT - 2026-08-07

- **Corregido:** Fuga de memoria (`ESP_ERR_NO_MEM` / error 257) durante la reconexión Wi-Fi agregando desconexión limpia (`WiFi.disconnect(true); delay(100);`) antes de cada reintento, límite global de rondas (3 rondas completas), y reinicio controlado (`ESP.restart()`) en caso de fallo crítico para liberar memoria RAM.

## v4.3.9-MQTT - 2026-08-07

- **Agregado/Optimizado:** Embebido nativo del archivo HTML (`data/index.html`) mediante PlatformIO (`board_build.embed_txtfiles = data/index.html`) y servicio directo desde PROGMEM (`send_P`) para unificar firmware e interfaz web en un solo binario.
- **Corregido:** Endpoint `POST /api/test-mode` y función `toggleTestMode` en frontend usando `URLSearchParams` con `application/x-www-form-urlencoded` y optimización de guardado en `Preferences` solo cuando hay cambios reales.

## v4.3.8-MQTT - 2026-08-07

- **Corregido:** El switch del canal OTA (Beta/Estable) no se mantenía activo debido a discrepancias en el parseo del cuerpo de la petición POST en `web_server.cpp` (ahora soporta `application/x-www-form-urlencoded` con `plain=`) y al procesamiento de la respuesta JSON `{"status":"ok", "test_mode": true}` en `Data/index.html`. El switch ahora actualiza correctamente su estado con la confirmación real del ESP32 y revierte en caso de error.

## v4.3.7-MQTT - 2026-08-07

- **Corregido:** Fallo crítico de renderizado en la interfaz web donde se mostraba código JavaScript como texto plano en pantalla; se configuró la ruta raíz `/` y `/index.html` en `web_server.cpp` para forzar el Content-Type `"text/html"` y servir con respaldo embebido en PROGMEM (`send_P`) cuando SPIFFS no esté inicializado.

## v4.3.6-MQTT - 2026-08-07

- **Agregado:** Funcionalidad de "Modo Prueba / Canal Beta" para actualizaciones OTA con persistencia en `Preferences`, endpoints API (`GET/POST /api/test-mode`), interruptor en la interfaz web y soporte dinámico para pre-releases en GitHub Releases (`/releases`).

## v4.3.5-MQTT - 2026-08-07

- **Corregido:** Fallos en la lógica de respaldo y restauración (`/api/backup` y `/api/restore`), agregando autenticación requerida y resolviendo colisiones de rutas.
- **Corregido:** Error `ERR_RESPONSE_HEADERS_MULTIPLE_CONTENT_DISPOSITION` en descargas (`/api/backup` y `/downloadLog`) usando el manejo nativo `isDownload=true` de `beginResponse`.
- **Cambiado:** Limpieza del repositorio excluyendo archivos sensibles/auxiliares (`wifi.json`, `.github/instructions`) del control de versiones mediante `.gitignore`.
- Corregido borrado accidental de claves en `/config.json` durante migración desde `/wifi.json`.
- Valores por defecto seguros para `updateOta` y `vbatPin`.
- Prevención de bucles OTA y conflictos ADC2/WiFi.



Released: https://github.com/JesPezz/EstacionMeteorologica/releases/tag/v4.3.4.1-MQTT

Summary
- Bumped firmware version to `v4.3.4.1-MQTT` and published updated firmware binary.
- Refactored LED control module to use FreeRTOS task-based signaling via `led_task.cpp` and removed obsolete `led.cpp`.
- Replaced legacy LED helper calls with `signalLed(...)` and migrated include references to `led_task.h`.
- Preserved original LED timing semantics for success, progress, and error states.

Notes
- Binary firmware attached to the release: .pio/build/esp32doit-devkit-v1/firmware.bin
- Devices must be flashed with the attached firmware to prevent OTA loops and ensure the version tag matches the code.

## v4.3.4-MQTT - 2026-08-06

Released: https://github.com/JesPezz/EstacionMeteorologica/releases/tag/v4.3.2-MQTT

Summary
- Re-enabled live SSE updates from the ESP32 frontend with `EventSource('/events')` and reliable event listeners.
- Ensured `/sensor_data` always returns `battery_voltage` and `battery_status` for correct battery UI rendering.
- Added automatic dashboard startup on page load and resilient JSON parse handling in the frontend.
- Updated Wi-Fi scan endpoint to use asynchronous scanning and avoid blocking HTTP request handlers.

Notes
- Binary firmware attached to the release: .pio/build/esp32doit-devkit-v1/firmware.bin
- Devices must be flashed with the attached firmware for live sensor updates and battery state support.
- Related PR: https://github.com/JesPezz/EstacionMeteorologica/pull/5 (draft)

## v4.3.1-MQTT - 2026-08-05

Released: https://github.com/JesPezz/EstacionMeteorologica/releases/tag/v4.3.1-MQTT

Summary
- Embeded critical CSS into the frontend (data/index.html) so the UI renders correctly offline and no longer depends on external CDN for layout.
- Hardened frontend JavaScript JSON parsing and SSE handling to avoid the UI freezing when device responses are malformed.
- Fixed /events registration in the web server so AsyncEventSource keeps connections open (prevents SSE disconnects).
- Added battery monitoring fields (battery_voltage, battery_status) to the sensor API and displayed them in the UI.
- Improved logging for resets and voltage diagnostics.
- Reduced redundant NVS/spiffs writes to extend flash life.

Notes
- Binary firmware attached to the release: .pio/build/esp32doit-devkit-v1/firmware.bin
- Devices must be flashed with the attached firmware for server-side (web_server.cpp) fixes to take effect.
- Related PR: https://github.com/JesPezz/EstacionMeteorologica/pull/5 (draft)

