#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"

// Configuración del encoder magnético (AS5600)
#define ENCODER_ADDRESS 0x36    // Dirección del AS5600
#define RAW_ANGLE_H 0x0C        // Registro de ángulo alto
#define RAW_ANGLE_L 0x0D        // Registro de ángulo bajo

// Configuración de buses I2C para múltiples encoders
#define I2C_TIMEOUT_MS 1000

// Bus I2C 0 - Encoder Eje Y
#define I2C_BUS_0 I2C_NUM_0
#define I2C_BUS_0_SCL 22        // GPIO22 para SCL
#define I2C_BUS_0_SDA 21        // GPIO21 para SDA
#define I2C_BUS_0_FREQ 400000   // 400kHz

// Bus I2C 1 - Encoder Eje X (o segundo encoder)
#define I2C_BUS_1 I2C_NUM_1
#define I2C_BUS_1_SCL 25        // GPIO25 para SCL
#define I2C_BUS_1_SDA 26        // GPIO26 para SDA
#define I2C_BUS_1_FREQ 400000   // 400kHz

// Configuración del eje Y - Creality Ender 3 V2
#define Y_AXIS_MM_PER_REVOLUTION 40.0f  // Polea GT2 de 20 dientes (2mm × 20 = 40mm)
#define X_AXIS_MM_PER_REVOLUTION 40.0f  // Polea GT2 de 20 dientes (2mm × 20 = 40mm)
#define ENCODER_RESOLUTION 4096         // Resolución de 12 bits del AS5600
#define ENCODER_HALF_RANGE 2048         // Mitad del rango para detectar cruces
#define REVOLUTION_THRESHOLD 3000       // Umbral para detectar cruce de vuelta

// Valores raw iniciales de los encoders en posición de referencia
#define Y_AXIS_INITIAL_RAW 1077         // Valor raw inicial del encoder Eje Y
#define X_AXIS_INITIAL_RAW 3194         // Valor raw inicial del encoder Eje X

// Configuración de muestreo
#define SAMPLING_PERIOD_MS 10           // Muestreo cada 10ms (100Hz) para detección rápida

static const char *TAG = "ENCODER_SYSTEM";

// Enumeración de encoders disponibles
typedef enum {
    ENCODER_Y_AXIS = 0,    // Encoder del eje Y
    ENCODER_X_AXIS = 1,    // Encoder del eje X (o segundo encoder)
    ENCODER_MAX_COUNT = 2
} encoder_id_t;

// Estructura de configuración de cada encoder
typedef struct {
    i2c_port_t i2c_port;          // Puerto I2C (I2C_NUM_0 o I2C_NUM_1)
    uint8_t address;              // Dirección I2C del encoder
    const char* name;             // Nombre descriptivo del encoder
    float mm_per_revolution;      // Milímetros de avance por vuelta
    uint16_t expected_initial_raw; // Valor raw esperado al inicio
    bool enabled;                 // Si el encoder está habilitado
} encoder_config_t;

// Variables globales para el seguimiento de vueltas de cada encoder
typedef struct {
    int32_t revolution_count;     // Contador de vueltas completas
    uint16_t last_raw_angle;      // Último ángulo raw leído
    uint16_t current_raw_angle;   // Ángulo raw actual
    uint16_t initial_raw_angle;   // Ángulo raw inicial de referencia
    float total_degrees;          // Grados totales acumulados desde referencia
    float position_mm;            // Posición en milímetros desde referencia
    bool initialized;             // Flag de inicialización
} encoder_state_t;

// Configuración de encoders
static encoder_config_t encoder_configs[ENCODER_MAX_COUNT] = {
    {
        .i2c_port = I2C_BUS_0,
        .address = ENCODER_ADDRESS,
        .name = "Eje Y",
        .mm_per_revolution = Y_AXIS_MM_PER_REVOLUTION,
        .expected_initial_raw = Y_AXIS_INITIAL_RAW,
        .enabled = true
    },
    {
        .i2c_port = I2C_BUS_1,
        .address = ENCODER_ADDRESS,
        .name = "Eje X",
        .mm_per_revolution = X_AXIS_MM_PER_REVOLUTION,
        .expected_initial_raw = X_AXIS_INITIAL_RAW,
        .enabled = true
    }
};

// Estados de los encoders
static encoder_state_t encoder_states[ENCODER_MAX_COUNT] = {0};

// Inicializar un bus I2C específico
static esp_err_t i2c_bus_init(i2c_port_t i2c_port, int sda_pin, int scl_pin, uint32_t freq)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = sda_pin,
        .scl_io_num = scl_pin,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = freq,
    };
    
    esp_err_t err = i2c_param_config(i2c_port, &conf);
    if (err != ESP_OK) {
        return err;
    }
    
    return i2c_driver_install(i2c_port, conf.mode, 0, 0, 0);
}

// Inicializar todos los buses I2C
static esp_err_t i2c_master_init_all(void)
{
    esp_err_t ret;
    
    // Inicializar Bus 0 (Eje Y)
    ret = i2c_bus_init(I2C_BUS_0, I2C_BUS_0_SDA, I2C_BUS_0_SCL, I2C_BUS_0_FREQ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando I2C Bus 0: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C Bus 0: SDA=GPIO%d, SCL=GPIO%d @ %dkHz", 
             I2C_BUS_0_SDA, I2C_BUS_0_SCL, I2C_BUS_0_FREQ/1000);
    
    // Inicializar Bus 1 (Eje X)
    ret = i2c_bus_init(I2C_BUS_1, I2C_BUS_1_SDA, I2C_BUS_1_SCL, I2C_BUS_1_FREQ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando I2C Bus 1: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C Bus 1: SDA=GPIO%d, SCL=GPIO%d @ %dkHz", 
             I2C_BUS_1_SDA, I2C_BUS_1_SCL, I2C_BUS_1_FREQ/1000);
    
    return ESP_OK;
}

// Función para leer el ángulo de un encoder específico
static esp_err_t read_encoder_angle(encoder_id_t encoder_id, uint16_t *angle)
{
    if (encoder_id >= ENCODER_MAX_COUNT || !encoder_configs[encoder_id].enabled) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t data[2];
    esp_err_t ret;
    i2c_port_t port = encoder_configs[encoder_id].i2c_port;
    uint8_t addr = encoder_configs[encoder_id].address;
    
    // Crear comando I2C para escribir el registro a leer
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, RAW_ANGLE_H, true);
    i2c_master_stop(cmd);
    
    ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        return ret;
    }
    
    // Leer 2 bytes del registro
    cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, &data[0], I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &data[1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    
    ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret == ESP_OK) {
        *angle = (data[0] << 8) | data[1];
    }
    
    return ret;
}

// Función para convertir ángulo a grados
static float angle_to_degrees(uint16_t angle)
{
    return (angle * 360.0f) / 4096.0f;
}

// Función para detectar vueltas completas con robustez para un encoder específico
static void update_revolution_count(encoder_id_t encoder_id, uint16_t new_angle)
{
    if (encoder_id >= ENCODER_MAX_COUNT) return;
    
    encoder_state_t *state = &encoder_states[encoder_id];
    const char *name = encoder_configs[encoder_id].name;
    
    if (!state->initialized) {
        // Inicializar con el valor de referencia
        state->current_raw_angle = new_angle;
        state->last_raw_angle = new_angle;
        state->initial_raw_angle = new_angle;
        state->revolution_count = 0;
        state->total_degrees = 0.0f;
        state->position_mm = 0.0f;
        state->initialized = true;
        
        uint16_t expected_raw = encoder_configs[encoder_id].expected_initial_raw;
        int32_t deviation = (int32_t)new_angle - (int32_t)expected_raw;
        
        ESP_LOGI(TAG, "[%s] ✓ Referencia inicial: raw=%d (%.2f°)", 
                 name, new_angle, angle_to_degrees(new_angle));
        
        if (abs(deviation) > 100) {
            ESP_LOGW(TAG, "[%s] ⚠ Desviación del esperado: %d (esperado: %d, diferencia: %+ld)", 
                     name, new_angle, expected_raw, (long)deviation);
        } else {
            ESP_LOGI(TAG, "[%s] ✓ Valor cercano al esperado (%d)", name, expected_raw);
        }
        
        return;
    }
    
    state->current_raw_angle = new_angle;
    int32_t delta = (int32_t)new_angle - (int32_t)state->last_raw_angle;
    
    // Detectar cruce de 0 (sentido horario: 4095 -> 0)
    if (delta < -REVOLUTION_THRESHOLD) {
        state->revolution_count++;
        ESP_LOGI(TAG, "[%s] → Vuelta completa (horario): %ld vueltas", 
                 name, (long)state->revolution_count);
    }
    // Detectar cruce de 4095 (sentido antihorario: 0 -> 4095)
    else if (delta > REVOLUTION_THRESHOLD) {
        state->revolution_count--;
        ESP_LOGI(TAG, "[%s] ← Vuelta completa (antihorario): %ld vueltas", 
                 name, (long)state->revolution_count);
    }
    
    // Calcular el ángulo relativo desde la posición inicial
    int32_t angle_diff = (int32_t)new_angle - (int32_t)state->initial_raw_angle;
    
    // Ajustar por cruces de vuelta
    float relative_angle_degrees = angle_to_degrees(
        (uint16_t)((angle_diff + ENCODER_RESOLUTION) % ENCODER_RESOLUTION)
    );
    
    // Si hubo cruces negativos, ajustar
    if (angle_diff < 0 && state->revolution_count == 0) {
        relative_angle_degrees = angle_diff * 360.0f / ENCODER_RESOLUTION;
    }
    
    // Calcular posición total en grados desde la referencia inicial
    state->total_degrees = (state->revolution_count * 360.0f) + relative_angle_degrees;
    
    // Convertir a milímetros desde la posición inicial
    state->position_mm = (state->total_degrees / 360.0f) * encoder_configs[encoder_id].mm_per_revolution;
    
    state->last_raw_angle = new_angle;
}

// Función para resetear el contador de posición de un encoder específico
static void reset_position(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) return;
    
    encoder_state_t *state = &encoder_states[encoder_id];
    state->initial_raw_angle = state->current_raw_angle;
    state->revolution_count = 0;
    state->total_degrees = 0.0f;
    state->position_mm = 0.0f;
    
    ESP_LOGI(TAG, "[%s] ✓ Posición reseteada a 0mm en raw: %d", 
             encoder_configs[encoder_id].name, state->initial_raw_angle);
}

// Función para escanear un bus I2C específico
static uint8_t scan_i2c_bus(i2c_port_t port, const char* bus_name)
{
    ESP_LOGI(TAG, "\n=== Escaneando %s ===", bus_name);
    uint8_t count = 0;
    
    for (uint8_t address = 1; address < 127; address++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (address << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        
        esp_err_t ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "  ✓ Dispositivo en 0x%02X%s", 
                    address, (address == 0x36) ? " (AS5600 Encoder)" : "");
            count++;
        }
    }
    
    if (count == 0) {
        ESP_LOGW(TAG, "  ⚠ No se encontraron dispositivos");
    } else {
        ESP_LOGI(TAG, "  ✓ Total: %d dispositivo(s)", count);
    }
    ESP_LOGI(TAG, "===========================");
    
    return count;
}

// Verificar si un encoder está conectado
static bool check_encoder_connected(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT || !encoder_configs[encoder_id].enabled) {
        return false;
    }
    
    i2c_port_t port = encoder_configs[encoder_id].i2c_port;
    uint8_t addr = encoder_configs[encoder_id].address;
    
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    return (ret == ESP_OK);
}

// Tarea de lectura de un encoder específico
static void encoder_read_task(void *arg)
{
    encoder_id_t encoder_id = (encoder_id_t)(int)arg;
    
    if (encoder_id >= ENCODER_MAX_COUNT || !encoder_configs[encoder_id].enabled) {
        ESP_LOGE(TAG, "Encoder ID inválido o deshabilitado: %d", encoder_id);
        vTaskDelete(NULL);
        return;
    }
    
    const char *name = encoder_configs[encoder_id].name;
    uint16_t raw_angle;
    uint32_t sample_count = 0;
    const uint32_t display_interval = 100; // Mostrar cada 100 muestras (1 seg a 100Hz)
    
    ESP_LOGI(TAG, "[%s] Iniciando lectura continua...", name);
    ESP_LOGI(TAG, "[%s] Frecuencia: %d Hz\n", name, 1000 / SAMPLING_PERIOD_MS);
    
    while (1) {
        esp_err_t ret = read_encoder_angle(encoder_id, &raw_angle);
        
        if (ret == ESP_OK) {
            // Actualizar contador de vueltas y posición
            update_revolution_count(encoder_id, raw_angle);
            
            sample_count++;
            
            // Mostrar información detallada periódicamente
            if (sample_count % display_interval == 0) {
                encoder_state_t *state = &encoder_states[encoder_id];
                float current_degrees = angle_to_degrees(raw_angle);
                int32_t raw_offset = (int32_t)raw_angle - (int32_t)state->initial_raw_angle;
                
                ESP_LOGI(TAG, "┌─────────────── [%s] ───────────────┐", name);
                ESP_LOGI(TAG, "│ Raw: %4d | Offset: %+5ld | Ángulo: %6.2f° │", 
                         raw_angle, (long)raw_offset, current_degrees);
                ESP_LOGI(TAG, "│ Vueltas: %3ld | Desplazamiento: %7.2f°   │", 
                         (long)state->revolution_count, state->total_degrees);
                ESP_LOGI(TAG, "│ Posición: %+8.2f mm                  │", 
                         state->position_mm);
                ESP_LOGI(TAG, "└────────────────────────────────────────┘\n");
            }
        } else {
            ESP_LOGE(TAG, "[%s] Error de lectura: %s", name, esp_err_to_name(ret));
        }
        
        vTaskDelay(pdMS_TO_TICKS(SAMPLING_PERIOD_MS));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "\n╔════════════════════════════════════════╗");
    ESP_LOGI(TAG, "║  SISTEMA MULTI-ENCODER MAGNÉTICO      ║");
    ESP_LOGI(TAG, "║     Creality Ender 3 V2               ║");
    ESP_LOGI(TAG, "╚════════════════════════════════════════╝");
    ESP_LOGI(TAG, "Configuración General:");
    ESP_LOGI(TAG, "- Resolución: 12 bits (0-4095)");
    ESP_LOGI(TAG, "- Frecuencia: %d Hz", 1000 / SAMPLING_PERIOD_MS);
    ESP_LOGI(TAG, "- Polea GT2: 20 dientes (40mm/vuelta)");
    
    // Mostrar configuración de encoders
    ESP_LOGI(TAG, "\nEncoders configurados:");
    for (int i = 0; i < ENCODER_MAX_COUNT; i++) {
        if (encoder_configs[i].enabled) {
            ESP_LOGI(TAG, "  %d. %s - Bus I2C_%d (Addr: 0x%02X) [Raw inicial esperado: %d]", 
                     i, encoder_configs[i].name, 
                     encoder_configs[i].i2c_port,
                     encoder_configs[i].address,
                     encoder_configs[i].expected_initial_raw);
        }
    }
    ESP_LOGI(TAG, "════════════════════════════════════════\n");
    
    // Inicializar todos los buses I2C
    ESP_ERROR_CHECK(i2c_master_init_all());
    
    vTaskDelay(pdMS_TO_TICKS(500));
    
    // Escanear todos los buses I2C
    scan_i2c_bus(I2C_BUS_0, "I2C Bus 0 (Eje Y)");
    scan_i2c_bus(I2C_BUS_1, "I2C Bus 1 (Eje X)");
    
    ESP_LOGI(TAG, "\n════ Detectando encoders ════");
    
    // Verificar y crear tareas para cada encoder
    uint8_t encoders_activos = 0;
    for (encoder_id_t i = 0; i < ENCODER_MAX_COUNT; i++) {
        if (!encoder_configs[i].enabled) continue;
        
        if (check_encoder_connected(i)) {
            ESP_LOGI(TAG, "✓ [%s] Encoder AS5600 detectado", encoder_configs[i].name);
            
            // Crear tarea de lectura para este encoder
            char task_name[32];
            snprintf(task_name, sizeof(task_name), "encoder_%d_task", i);
            xTaskCreate(encoder_read_task, task_name, 4096, (void*)i, 10, NULL);
            encoders_activos++;
        } else {
            ESP_LOGW(TAG, "⚠ [%s] Encoder NO detectado", encoder_configs[i].name);
        }
    }
    
    if (encoders_activos == 0) {
        ESP_LOGE(TAG, "\n❌ No se detectaron encoders");
        ESP_LOGI(TAG, "\nVerifica las conexiones:");
        ESP_LOGI(TAG, "Bus 0 (Eje Y): SDA=GPIO%d, SCL=GPIO%d", I2C_BUS_0_SDA, I2C_BUS_0_SCL);
        ESP_LOGI(TAG, "Bus 1 (Eje X): SDA=GPIO%d, SCL=GPIO%d", I2C_BUS_1_SDA, I2C_BUS_1_SCL);
        ESP_LOGI(TAG, "- VCC → 3.3V o 5V");
        ESP_LOGI(TAG, "- GND → GND");
        ESP_LOGI(TAG, "- Pull-ups 4.7kΩ en SDA y SCL");
    } else {
        ESP_LOGI(TAG, "\n✓ Sistema iniciado con %d encoder(s) activo(s)\n", encoders_activos);
    }
}