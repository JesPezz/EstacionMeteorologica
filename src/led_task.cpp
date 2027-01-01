#include "led_task.h"
#include "PowerMonitor.h"
#include "config.h"

QueueHandle_t ledQueue;

// Fin de año: mismo ritmo que el NeoPixel, pero el LED integrado es de un color.
// 600 ms de parpadeo rápido + 600 ms de 4 destellos.
static void animarLedIntegrado(long fase) {
    uint32_t t = (uint32_t)fase % 1200;
    bool encendido;
    if (t < 600) encendido = (t % 100) < 50;
    else         encendido = ((t - 600) % 150) < 75;
    digitalWrite(LED_BUILTIN, encendido ? HIGH : LOW);
}

void ledTask(void *parameter) {
    LedState currentState;
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    bool enFiesta = false;

    for (;;) {
        // Espera un comando de la cola; 20 ms de plazo para animar la fiesta
        if (xQueueReceive(ledQueue, &currentState, pdMS_TO_TICKS(20))) {
            enFiesta = false;
            switch (currentState) {
                case LED_SUCCESS:
                    // Flasheo corto: 100 ms ON
                    digitalWrite(LED_BUILTIN, HIGH);
                    vTaskDelay(100 / portTICK_PERIOD_MS);
                    digitalWrite(LED_BUILTIN, LOW);
                    break;

                case LED_PROGRESS:
                    for (int i = 0; i < 5; i++) {
                        digitalWrite(LED_BUILTIN, HIGH);
                        vTaskDelay(100 / portTICK_PERIOD_MS);
                        digitalWrite(LED_BUILTIN, LOW);
                        vTaskDelay(100 / portTICK_PERIOD_MS);
                    }
                    break;

                case LED_ERROR:
                    for (int i = 0; i < 3; i++) {
                        digitalWrite(LED_BUILTIN, HIGH);
                        vTaskDelay(400 / portTICK_PERIOD_MS);
                        digitalWrite(LED_BUILTIN, LOW);
                        vTaskDelay(400 / portTICK_PERIOD_MS);
                    }
                    break;
                
                default:
                    digitalWrite(LED_BUILTIN, LOW);
                    break;
            }
            continue;
        }

        // Sin comando: si toca fin de año, destella en el LED integrado
        long fase = msFiesta();
        if (fase >= 0 && isMainsOk() && !otaInProgress) {
            animarLedIntegrado(fase);
            enFiesta = true;
        } else if (enFiesta) {
            enFiesta = false;
            digitalWrite(LED_BUILTIN, LOW);
        }
    }
}

void setupLedTask() {
    ledQueue = xQueueCreate(5, sizeof(LedState)); // Cola de 5 comandos
    xTaskCreate(ledTask, "LedTask", 2048, NULL, 1, NULL);
}

void signalLed(LedState state) {
    if (ledQueue != NULL) {
        xQueueSend(ledQueue, &state, 0);
    }
}
