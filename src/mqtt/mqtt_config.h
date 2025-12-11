#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

// Configuración del broker MQTT
#define MQTT_BROKER_URI     "mqtt://192.168.0.7"
#define MQTT_BROKER_PORT    1883
#define MQTT_CLIENT_ID      "ESP32DEC"
#define MQTT_USERNAME       "ESP32DEC"
#define MQTT_PASSWORD       "123456"

// Topics MQTT
#define MQTT_TOPIC_ENCODER_X    "d4ndres/ESP32DEC/MotorXDEC"
#define MQTT_TOPIC_ENCODER_Y    "d4ndres/ESP32DEC/MotorYDEC"
#define MQTT_TOPIC_STATUS       "d4ndres/ESP32DEC/status"
#define MQTT_TOPIC_COMMAND      "d4ndres/ESP32DEC/command"

// Configuración de QoS
#define MQTT_QOS_0          0
#define MQTT_QOS_1          1

// Tiempos de reconexión
#define MQTT_RECONNECT_TIMEOUT_MS   5000

#endif // MQTT_CONFIG_H
