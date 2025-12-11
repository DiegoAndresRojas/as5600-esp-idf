#ifndef ENCODER_DRIVER_H
#define ENCODER_DRIVER_H

#include "encoder_config.h"
#include "esp_err.h"

/**
 * @brief Inicializar un bus I2C específico
 * 
 * @param i2c_port Puerto I2C a inicializar
 * @param sda_pin Pin GPIO para SDA
 * @param scl_pin Pin GPIO para SCL
 * @param freq Frecuencia del bus I2C en Hz
 * @return esp_err_t ESP_OK si exitoso
 */
esp_err_t encoder_i2c_init(i2c_port_t i2c_port, int sda_pin, int scl_pin, uint32_t freq);

/**
 * @brief Inicializar todos los buses I2C configurados
 * 
 * @return esp_err_t ESP_OK si exitoso
 */
esp_err_t encoder_i2c_init_all(void);

/**
 * @brief Leer el ángulo raw de un encoder específico
 * 
 * @param encoder_id ID del encoder a leer
 * @param angle Puntero donde se guardará el valor leído
 * @return esp_err_t ESP_OK si exitoso
 */
esp_err_t encoder_read_raw_angle(encoder_id_t encoder_id, uint16_t *angle);

/**
 * @brief Convertir valor raw a grados
 * 
 * @param raw_angle Valor raw del encoder (0-4095)
 * @return float Ángulo en grados (0-360)
 */
float encoder_raw_to_degrees(uint16_t raw_angle);

/**
 * @brief Escanear un bus I2C y listar dispositivos
 * 
 * @param port Puerto I2C a escanear
 * @param bus_name Nombre descriptivo del bus
 * @return uint8_t Cantidad de dispositivos encontrados
 */
uint8_t encoder_scan_i2c_bus(i2c_port_t port, const char* bus_name);

/**
 * @brief Verificar si un encoder está conectado
 * 
 * @param encoder_id ID del encoder a verificar
 * @return true si el encoder está conectado
 * @return false si el encoder no responde
 */
bool encoder_is_connected(encoder_id_t encoder_id);

#endif // ENCODER_DRIVER_H
