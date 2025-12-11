#include "encoder_position.h"
#include "encoder_driver.h"
#include "esp_log.h"
#include <stdlib.h>

static const char *TAG = "ENCODER_POS";

// Estados de todos los encoders
static encoder_state_t encoder_states[ENCODER_MAX_COUNT] = {0};

// Declaración externa para acceder a las configuraciones
extern const encoder_config_t* encoder_get_config(encoder_id_t encoder_id);

void encoder_position_init(void)
{
    for (int i = 0; i < ENCODER_MAX_COUNT; i++) {
        encoder_states[i].initialized = false;
        encoder_states[i].revolution_count = 0;
        encoder_states[i].total_degrees = 0.0f;
        encoder_states[i].position_mm = 0.0f;
    }
    ESP_LOGI(TAG, "Sistema de posicionamiento inicializado");
}

void encoder_position_update(encoder_id_t encoder_id, uint16_t new_raw_angle)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return;
    }
    
    encoder_state_t *state = &encoder_states[encoder_id];
    const encoder_config_t *config = encoder_get_config(encoder_id);
    
    if (!config) {
        return;
    }
    
    // Inicialización en primera lectura
    if (!state->initialized) {
        state->current_raw_angle = new_raw_angle;
        state->last_raw_angle = new_raw_angle;
        state->initial_raw_angle = new_raw_angle;
        state->revolution_count = 0;
        state->total_degrees = 0.0f;
        state->position_mm = 0.0f;
        state->initialized = true;
        
        uint16_t expected = config->expected_initial_raw;
        int32_t deviation = (int32_t)new_raw_angle - (int32_t)expected;
        
        ESP_LOGI(TAG, "[%s] ✓ Referencia inicial: raw=%d (%.2f°)", 
                 config->name, new_raw_angle, encoder_raw_to_degrees(new_raw_angle));
        
        if (abs(deviation) > 100) {
            ESP_LOGW(TAG, "[%s] ⚠ Desviación: esperado=%d, leído=%d, diff=%+ld", 
                     config->name, expected, new_raw_angle, (long)deviation);
        } else {
            ESP_LOGI(TAG, "[%s] ✓ Valor cercano al esperado (%d)", config->name, expected);
        }
        
        return;
    }
    
    // Actualizar ángulo actual
    state->current_raw_angle = new_raw_angle;
    int32_t delta = (int32_t)new_raw_angle - (int32_t)state->last_raw_angle;
    
    // Detectar cruce de vuelta (horario: 4095 -> 0)
    if (delta < -REVOLUTION_THRESHOLD) {
        state->revolution_count++;
        ESP_LOGI(TAG, "[%s] → Vuelta completa (horario): %ld vueltas", 
                 config->name, (long)state->revolution_count);
    }
    // Detectar cruce de vuelta (antihorario: 0 -> 4095)
    else if (delta > REVOLUTION_THRESHOLD) {
        state->revolution_count--;
        ESP_LOGI(TAG, "[%s] ← Vuelta completa (antihorario): %ld vueltas", 
                 config->name, (long)state->revolution_count);
    }
    
    // Calcular ángulo relativo desde posición inicial
    int32_t angle_diff = (int32_t)new_raw_angle - (int32_t)state->initial_raw_angle;
    float relative_angle_degrees = encoder_raw_to_degrees(
        (uint16_t)((angle_diff + ENCODER_RESOLUTION) % ENCODER_RESOLUTION)
    );
    
    // Ajustar para movimientos negativos sin cruce de vuelta
    if (angle_diff < 0 && state->revolution_count == 0) {
        relative_angle_degrees = angle_diff * 360.0f / ENCODER_RESOLUTION;
    }
    
    // Calcular posición total
    state->total_degrees = (state->revolution_count * 360.0f) + relative_angle_degrees;
    state->position_mm = (state->total_degrees / 360.0f) * config->mm_per_revolution;
    state->last_raw_angle = new_raw_angle;
}

void encoder_position_reset(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return;
    }
    
    encoder_state_t *state = &encoder_states[encoder_id];
    const encoder_config_t *config = encoder_get_config(encoder_id);
    
    if (!config) {
        return;
    }
    
    state->initial_raw_angle = state->current_raw_angle;
    state->revolution_count = 0;
    state->total_degrees = 0.0f;
    state->position_mm = 0.0f;
    
    ESP_LOGI(TAG, "[%s] ✓ Posición reseteada a 0mm (raw: %d)", 
             config->name, state->initial_raw_angle);
}

const encoder_state_t* encoder_position_get_state(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return NULL;
    }
    return &encoder_states[encoder_id];
}

float encoder_position_get_mm(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return 0.0f;
    }
    return encoder_states[encoder_id].position_mm;
}

int32_t encoder_position_get_revolutions(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return 0;
    }
    return encoder_states[encoder_id].revolution_count;
}

float encoder_position_get_total_degrees(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return 0.0f;
    }
    return encoder_states[encoder_id].total_degrees;
}
