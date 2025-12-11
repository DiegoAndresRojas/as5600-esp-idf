#ifndef ENCODER_CONFIG_H
#define ENCODER_CONFIG_H

#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c.h"

// Configuración del encoder magnético AS5600
#define ENCODER_ADDRESS 0x36        // Dirección I2C del AS5600
#define RAW_ANGLE_H 0x0C            // Registro de ángulo alto
#define RAW_ANGLE_L 0x0D            // Registro de ángulo bajo
#define ENCODER_RESOLUTION 4096     // Resolución de 12 bits (0-4095)
#define ENCODER_HALF_RANGE 2048     // Mitad del rango
#define REVOLUTION_THRESHOLD 3000   // Umbral para detectar cruce de vuelta

// Configuración de buses I2C
#define I2C_TIMEOUT_MS 1000

// Bus I2C 0 - Encoder Eje Y
#define I2C_BUS_0 I2C_NUM_0
#define I2C_BUS_0_SCL 22
#define I2C_BUS_0_SDA 21
#define I2C_BUS_0_FREQ 400000       // 400kHz

// Bus I2C 1 - Encoder Eje X
#define I2C_BUS_1 I2C_NUM_1
#define I2C_BUS_1_SCL 25
#define I2C_BUS_1_SDA 26
#define I2C_BUS_1_FREQ 400000       // 400kHz

// Configuración mecánica - Creality Ender 3 V2
#define Y_AXIS_MM_PER_REVOLUTION 40.0f  // Polea GT2 20 dientes
#define X_AXIS_MM_PER_REVOLUTION 40.0f  // Polea GT2 20 dientes

// Valores raw iniciales esperados
#define Y_AXIS_INITIAL_RAW 1077
#define X_AXIS_INITIAL_RAW 3399

// Configuración de muestreo
#define SAMPLING_PERIOD_MS 10       // 100Hz

// Enumeración de encoders disponibles
typedef enum {
    ENCODER_Y_AXIS = 0,
    ENCODER_X_AXIS = 1,
    ENCODER_MAX_COUNT = 2
} encoder_id_t;

// Estructura de configuración de encoder
typedef struct {
    i2c_port_t i2c_port;
    uint8_t address;
    const char* name;
    float mm_per_revolution;
    uint16_t expected_initial_raw;
    bool enabled;
} encoder_config_t;

// Estructura de estado de encoder
typedef struct {
    int32_t revolution_count;
    uint16_t last_raw_angle;
    uint16_t current_raw_angle;
    uint16_t initial_raw_angle;
    float total_degrees;
    float position_mm;
    bool initialized;
} encoder_state_t;

#endif // ENCODER_CONFIG_H
