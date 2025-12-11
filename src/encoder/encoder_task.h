#ifndef ENCODER_TASK_H
#define ENCODER_TASK_H

#include "encoder_config.h"

/**
 * @brief Inicializar y crear tareas de lectura para todos los encoders activos
 * 
 * @return uint8_t Número de encoders activos iniciados
 */
uint8_t encoder_task_init_all(void);

/**
 * @brief Crear tarea de lectura para un encoder específico
 * 
 * @param encoder_id ID del encoder
 * @return true si la tarea se creó exitosamente
 * @return false si hubo un error
 */
bool encoder_task_create(encoder_id_t encoder_id);

#endif // ENCODER_TASK_H
