#ifndef ENCODER_POSITION_H
#define ENCODER_POSITION_H

#include "encoder_config.h"
#include <stdint.h>

/**
 * @brief Inicializar el sistema de posicionamiento de encoders
 */
void encoder_position_init(void);

/**
 * @brief Actualizar la posición y contador de vueltas de un encoder
 * 
 * @param encoder_id ID del encoder
 * @param new_raw_angle Nuevo valor raw leído
 */
void encoder_position_update(encoder_id_t encoder_id, uint16_t new_raw_angle);

/**
 * @brief Resetear la posición de un encoder a cero
 * 
 * @param encoder_id ID del encoder a resetear
 */
void encoder_position_reset(encoder_id_t encoder_id);

/**
 * @brief Obtener el estado actual de un encoder
 * 
 * @param encoder_id ID del encoder
 * @return const encoder_state_t* Puntero al estado del encoder (solo lectura)
 */
const encoder_state_t* encoder_position_get_state(encoder_id_t encoder_id);

/**
 * @brief Obtener la posición en milímetros de un encoder
 * 
 * @param encoder_id ID del encoder
 * @return float Posición en mm (relativa a la posición inicial)
 */
float encoder_position_get_mm(encoder_id_t encoder_id);

/**
 * @brief Obtener el número de vueltas completas
 * 
 * @param encoder_id ID del encoder
 * @return int32_t Número de vueltas (positivo o negativo)
 */
int32_t encoder_position_get_revolutions(encoder_id_t encoder_id);

/**
 * @brief Obtener el ángulo total acumulado en grados
 * 
 * @param encoder_id ID del encoder
 * @return float Grados totales desde la posición inicial
 */
float encoder_position_get_total_degrees(encoder_id_t encoder_id);

#endif // ENCODER_POSITION_H
