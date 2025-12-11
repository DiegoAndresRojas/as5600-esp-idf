#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

// Módulos del sistema de encoders
#include "encoder/encoder_config.h"
#include "encoder/encoder_driver.h"
#include "encoder/encoder_position.h"
#include "encoder/encoder_task.h"

// Módulo WiFi
#include "wifi/wifi_manager.h"

// Módulo MQTT
#include "mqtt/mqtt_manager.h"

static const char *TAG = "MAIN";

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
    ESP_LOGI(TAG, "════════════════════════════════════════\n");
    
    // Conectar a WiFi
    ESP_LOGI(TAG, "Inicializando WiFi...");
    if (wifi_manager_init() == ESP_OK) {
        ESP_LOGI(TAG, "✓ WiFi listo para usar\n");
        
        // Conectar a MQTT
        ESP_LOGI(TAG, "Inicializando MQTT...");
        if (mqtt_manager_init() == ESP_OK) {
            ESP_LOGI(TAG, "✓ MQTT listo para usar\n");
        } else {
            ESP_LOGW(TAG, "⚠ MQTT no disponible, continuando sin broker\n");
        }
    } else {
        ESP_LOGW(TAG, "⚠ WiFi no disponible, continuando sin conexión\n");
    }
    
    // Inicializar módulo de posicionamiento
    encoder_position_init();
    
    // Inicializar buses I2C
    ESP_LOGI(TAG, "Inicializando buses I2C...");
    ESP_ERROR_CHECK(encoder_i2c_init_all());
    
    vTaskDelay(pdMS_TO_TICKS(500));
    
    // Escanear buses I2C
    ESP_LOGI(TAG, "\nEscaneando dispositivos I2C...");
    encoder_scan_i2c_bus(I2C_BUS_0, "I2C Bus 0 (Eje Y)");
    encoder_scan_i2c_bus(I2C_BUS_1, "I2C Bus 1 (Eje X)");
    
    ESP_LOGI(TAG, "\n════ Inicializando encoders ════");
    
    // Inicializar todas las tareas de encoders
    uint8_t active_encoders = encoder_task_init_all();
    
    if (active_encoders == 0) {
        ESP_LOGE(TAG, "\n❌ No se detectaron encoders activos");
        ESP_LOGI(TAG, "\nVerifica las conexiones:");
        ESP_LOGI(TAG, "Bus 0 (Eje Y): SDA=GPIO%d, SCL=GPIO%d", I2C_BUS_0_SDA, I2C_BUS_0_SCL);
        ESP_LOGI(TAG, "Bus 1 (Eje X): SDA=GPIO%d, SCL=GPIO%d", I2C_BUS_1_SDA, I2C_BUS_1_SCL);
        ESP_LOGI(TAG, "- VCC → 3.3V o 5V");
        ESP_LOGI(TAG, "- GND → GND");
        ESP_LOGI(TAG, "- Pull-ups 4.7kΩ en SDA y SCL");
    } else {
        ESP_LOGI(TAG, "\n✓ Sistema iniciado con %d encoder(s) activo(s)", active_encoders);
        ESP_LOGI(TAG, "✓ Sistema operacional\n");
    }
}