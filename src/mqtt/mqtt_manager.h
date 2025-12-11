#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * @brief Inicializa el cliente MQTT y conecta al broker
 * 
 * @return ESP_OK si la inicialización fue exitosa
 */
esp_err_t mqtt_manager_init(void);

/**
 * @brief Publica un mensaje en un topic
 * 
 * @param topic Topic donde publicar
 * @param data Datos a publicar
 * @param qos Calidad de servicio (0 o 1)
 * @return ESP_OK si la publicación fue exitosa
 */
esp_err_t mqtt_publish(const char *topic, const char *data, int qos);

/**
 * @brief Verifica si el cliente MQTT está conectado
 * 
 * @return true si está conectado, false en caso contrario
 */
bool mqtt_is_connected(void);

/**
 * @brief Detiene el cliente MQTT
 */
void mqtt_manager_stop(void);

#endif // MQTT_MANAGER_H
