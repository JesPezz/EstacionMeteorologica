# 🔴 TAREA PENDIENTE — v5.3.0-MQTT: el panel web filtra credenciales sin autenticación

**Detectado:** 2026-11-02, durante la auditoría de seguridad de la Raspberry Pi.
**Estado:** **PENDIENTE** — no corregido. Debe entrar en la próxima versión (`v5.3.0-MQTT`).
**Versión afectada:** todas las que incluyen este `web_server.cpp` (comprobado en `v5.2.9-MQTT`).
**Afecta a:** las 3 estaciones desplegadas (PlantaBaja `192.168.1.73`, Exterior `192.168.1.104`, PlantaAlta `192.168.1.151`).

---

## 1. El fallo

`GET /getConfig` **no comprueba autenticación** y devuelve, en JSON plano, todos los secretos del dispositivo:

```bash
curl http://192.168.1.73/getConfig
```

```json
{
  "webUsername": "admin",
  "webPassword": "admin123",
  "telegramToken": "<46 caracteres>",
  "thingSpeakAPIKey": "<16 caracteres>",
  "chatId": "6921079409",
  "mqttUser": "iot",
  "mqttPassword": "<20 caracteres>",
  "location": "PlantaBaja"
}
```

En `src/web_server.cpp` el handler se registra sin ninguna guarda:

```cpp
server.on("/getConfig", HTTP_GET, [](AsyncWebServerRequest *request) {
    JsonDocument doc;
    ...
    doc["webUsername"] = webUsername;
    doc["webPassword"] = webPassword;   // ← la contraseña del panel, en claro
    doc["telegramToken"] = config.telegramToken;
    doc["mqttPassword"] = config.mqttPassword;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
});
```

Comparado con `/config`, que sí la exige (`if(!isAuthenticated(request)) → 401`), la lectura queda abierta.

## 2. Por qué es grave

- **Cualquier equipo de la red** (invitado con el WiFi, un móvil, una cámara IP comprometida) lee el token de Telegram y la API key de ThingSpeak.
- Con el token de Telegram, cualquiera **envía mensajes como si fuera la estación**: los avisos de temperatura, alertas y comandos llegan a tu chat con la identidad del sensor.
- Con la API key de ThingSpeak, cualquiera **escribe datos falsos** en el canal público del proyecto.
- Y la contraseña del panel es `admin123` (hardcodeada en `src/config.cpp:17-18`), así que la autenticación que sí existe (`POST /config`, `/downloadLog`) **se salta en un intento**: se lee de `/getConfig` y se usa.

### Extra: `/restart` tampoco pide autenticación

```cpp
void handleRestart(AsyncWebServerRequest *request) {
    request->send(200, "text/plain", "ESP32 reiniciándose...");
    shouldRestart = true;
}
```

Cualquiera en la LAN puede reiniciar la estación en bucle. No es tan grave como el filtrado, pero entra en la misma corrección.

## 3. Corrección propuesta para v5.3.0-MQTT

1. **`/getConfig` con autenticación.** Añadir al inicio del handler:
   ```cpp
   if (webUsername.length() > 0 && !isAuthenticated(request)) return;
   ```
   (mismo patrón que ya usa `/config`).

2. **No devolver secretos nunca.** En la respuesta, sustituir los valores sensibles por indicadores de presencia — el frontend solo necesita saber si están puestos para pintar el campo:
   ```cpp
   doc["telegramTokenSet"] = config.telegramToken.length() > 0;
   doc["thingSpeakAPIKeySet"] = config.thingSpeakAPIKey.length() > 0;
   doc["mqttPasswordSet"] = config.mqttPassword.length() > 0;
   doc["webPasswordSet"] = webPassword.length() > 0;
   ```
   En `saveConfig()` del frontend, un campo vacío debe significar «no cambiar» (igual que ya hace `/proxy/set` en el servidor WPlace), no «borrar».

3. **`/restart` con autenticación**, igual que `/downloadLog`.

4. **Contraseña inicial no adivinable.** Generar `webPassword` aleatoria en el primer arranque (o usar el PIN/MAC como semilla) en lugar de `admin123`, y dejar que el usuario la cambie desde el panel.

5. **Documentar el cambio en `README.md` y `CHANGELOG.md`** como corrección de seguridad.

## 4. Mitigación aplicada mientras tanto (2026-11-02)

No se ha tocado el firmware. Lo único hecho en la red fue cerrar el broker MQTT anónimo (`1883` ahora exige usuario `iot` + contraseña; `1884` queda anónimo solo en `127.0.0.1` para Node-RED). El panel web sigue expuesto en la LAN como se describe arriba.

## 5. Cómo verificar el arreglo

```bash
curl -s -o /dev/null -w '%{http_code}\n' http://<ip>/getConfig          # debe dar 401
curl -s -u admin:<clave> http://<ip>/getConfig | grep -i password      # no debe devolver valores
curl -s -X POST -o /dev/null -w '%{http_code}\n' http://<ip>/restart    # debe dar 401
```
