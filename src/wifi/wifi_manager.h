#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * @brief Inicializa y conecta a la red WiFi
 * 
 * @return ESP_OK si la conexión fue exitosa
 */
esp_err_t wifi_manager_init(void);

/**
 * @brief Verifica si está conectado a WiFi
 * 
 * @return true si está conectado
 */
bool wifi_is_connected(void);

/**
 * @brief Desconecta y libera recursos WiFi
 */
void wifi_manager_deinit(void);

#endif // WIFI_MANAGER_H
