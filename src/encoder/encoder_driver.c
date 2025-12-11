#include "encoder_driver.h"
#include "esp_log.h"
#include "driver/i2c.h"

static const char *TAG = "ENCODER_DRV";

// Configuraciones globales de encoders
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

esp_err_t encoder_i2c_init(i2c_port_t i2c_port, int sda_pin, int scl_pin, uint32_t freq)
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

esp_err_t encoder_i2c_init_all(void)
{
    esp_err_t ret;
    
    // Inicializar Bus 0 (Eje Y)
    ret = encoder_i2c_init(I2C_BUS_0, I2C_BUS_0_SDA, I2C_BUS_0_SCL, I2C_BUS_0_FREQ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando I2C Bus 0: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C Bus 0: SDA=GPIO%d, SCL=GPIO%d @ %dkHz", 
             I2C_BUS_0_SDA, I2C_BUS_0_SCL, I2C_BUS_0_FREQ/1000);
    
    // Inicializar Bus 1 (Eje X)
    ret = encoder_i2c_init(I2C_BUS_1, I2C_BUS_1_SDA, I2C_BUS_1_SCL, I2C_BUS_1_FREQ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando I2C Bus 1: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C Bus 1: SDA=GPIO%d, SCL=GPIO%d @ %dkHz", 
             I2C_BUS_1_SDA, I2C_BUS_1_SCL, I2C_BUS_1_FREQ/1000);
    
    return ESP_OK;
}

esp_err_t encoder_read_raw_angle(encoder_id_t encoder_id, uint16_t *angle)
{
    if (encoder_id >= ENCODER_MAX_COUNT || !encoder_configs[encoder_id].enabled) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t data[2];
    esp_err_t ret;
    i2c_port_t port = encoder_configs[encoder_id].i2c_port;
    uint8_t addr = encoder_configs[encoder_id].address;
    
    // Escribir registro a leer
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
    
    // Leer 2 bytes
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

float encoder_raw_to_degrees(uint16_t raw_angle)
{
    return (raw_angle * 360.0f) / ENCODER_RESOLUTION;
}

uint8_t encoder_scan_i2c_bus(i2c_port_t port, const char* bus_name)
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

bool encoder_is_connected(encoder_id_t encoder_id)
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

// Función para obtener la configuración de un encoder
const encoder_config_t* encoder_get_config(encoder_id_t encoder_id)
{
    if (encoder_id >= ENCODER_MAX_COUNT) {
        return NULL;
    }
    return &encoder_configs[encoder_id];
}
