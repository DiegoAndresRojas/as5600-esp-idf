#include "encoder_task.h"
#include "encoder_driver.h"
#include "encoder_position.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <stdio.h>

// Incluir MQTT
#include "../mqtt/mqtt_manager.h"
#include "../mqtt/mqtt_config.h"

static const char *TAG = "ENCODER_TASK";

// Declaración externa
extern const encoder_config_t* encoder_get_config(encoder_id_t encoder_id);

static void encoder_read_task(void *arg)
{
    encoder_id_t encoder_id = (encoder_id_t)(int)arg;
    const encoder_config_t *config = encoder_get_config(encoder_id);
    
    if (!config || !config->enabled) {
        ESP_LOGE(TAG, "Encoder ID inválido o deshabilitado: %d", encoder_id);
        vTaskDelete(NULL);
        return;
    }
    
    uint16_t raw_angle;
    uint32_t sample_count = 0;
    const uint32_t display_interval = 100; // Cada 1 segundo a 100Hz
    
    ESP_LOGI(TAG, "[%s] Iniciando lectura continua a %d Hz", 
             config->name, 1000 / SAMPLING_PERIOD_MS);
    
    while (1) {
        esp_err_t ret = encoder_read_raw_angle(encoder_id, &raw_angle);
        
        if (ret == ESP_OK) {
            encoder_position_update(encoder_id, raw_angle);
            sample_count++;
            
            // Mostrar información periódicamente
            if (sample_count % display_interval == 0) {
                const encoder_state_t *state = encoder_position_get_state(encoder_id);
                if (state && state->initialized) {
                    float current_degrees = encoder_raw_to_degrees(raw_angle);
                    int32_t raw_offset = (int32_t)raw_angle - (int32_t)state->initial_raw_angle;
                    
                    ESP_LOGI(TAG, "┌─────────────── [%s] ───────────────┐", config->name);
                    ESP_LOGI(TAG, "│ Raw: %4d | Offset: %+5ld | Ángulo: %6.2f° │", 
                             raw_angle, (long)raw_offset, current_degrees);
                    ESP_LOGI(TAG, "│ Vueltas: %3ld | Desplazamiento: %7.2f°   │", 
                             (long)state->revolution_count, state->total_degrees);
                    ESP_LOGI(TAG, "│ Posición: %+8.2f mm                  │", 
                             state->position_mm);
                    ESP_LOGI(TAG, "└────────────────────────────────────────┘\n");
                    
                    // Publicar posición por MQTT
                    if (mqtt_is_connected()) {
                        char mqtt_msg[64];
                        snprintf(mqtt_msg, sizeof(mqtt_msg), 
                                "{\"value\":%.2f}", 
                                state->position_mm);
                        
                        // Seleccionar topic según el encoder
                        const char *topic = (encoder_id == ENCODER_Y_AXIS) ? 
                                          MQTT_TOPIC_ENCODER_Y : MQTT_TOPIC_ENCODER_X;
                        mqtt_publish(topic, mqtt_msg, MQTT_QOS_0);
                    }
                }
            }
        } else {
            ESP_LOGE(TAG, "[%s] Error de lectura: %s", config->name, esp_err_to_name(ret));
        }
        
        vTaskDelay(pdMS_TO_TICKS(SAMPLING_PERIOD_MS));
    }
}

bool encoder_task_create(encoder_id_t encoder_id)
{
    const encoder_config_t *config = encoder_get_config(encoder_id);
    
    if (!config || !config->enabled) {
        return false;
    }
    
    if (!encoder_is_connected(encoder_id)) {
        ESP_LOGW(TAG, "[%s] Encoder no detectado", config->name);
        return false;
    }
    
    char task_name[32];
    snprintf(task_name, sizeof(task_name), "encoder_%d_task", encoder_id);
    
    BaseType_t result = xTaskCreate(
        encoder_read_task,
        task_name,
        4096,
        (void*)encoder_id,
        10,
        NULL
    );
    
    if (result == pdPASS) {
        ESP_LOGI(TAG, "✓ [%s] Tarea creada exitosamente", config->name);
        return true;
    } else {
        ESP_LOGE(TAG, "✗ [%s] Error creando tarea", config->name);
        return false;
    }
}

uint8_t encoder_task_init_all(void)
{
    uint8_t count = 0;
    
    ESP_LOGI(TAG, "Detectando y creando tareas de encoders...");
    
    for (encoder_id_t i = 0; i < ENCODER_MAX_COUNT; i++) {
        const encoder_config_t *config = encoder_get_config(i);
        
        if (!config || !config->enabled) {
            continue;
        }
        
        if (encoder_is_connected(i)) {
            ESP_LOGI(TAG, "✓ [%s] Encoder AS5600 detectado", config->name);
            
            if (encoder_task_create(i)) {
                count++;
            }
        } else {
            ESP_LOGW(TAG, "⚠ [%s] Encoder NO detectado", config->name);
        }
    }
    
    return count;
}
