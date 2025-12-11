#include "mqtt_manager.h"
#include "mqtt_config.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "MQTT_MANAGER";

static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool mqtt_connected = false;

/**
 * @brief Manejador de eventos MQTT
 */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, 
                               int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "✓ Conectado al broker MQTT");
            mqtt_connected = true;
            
            // Suscribirse a topics de comandos
            esp_mqtt_client_subscribe(mqtt_client, MQTT_TOPIC_COMMAND, MQTT_QOS_1);
            ESP_LOGI(TAG, "✓ Suscrito a: %s", MQTT_TOPIC_COMMAND);
            
            // Publicar estado de conexión
            mqtt_publish(MQTT_TOPIC_STATUS, "online", MQTT_QOS_1);
            break;
            
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "⚠ Desconectado del broker MQTT");
            mqtt_connected = false;
            break;
            
        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGI(TAG, "✓ Suscripción exitosa, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_UNSUBSCRIBED:
            ESP_LOGI(TAG, "Desuscripción exitosa, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGD(TAG, "Publicación exitosa, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_DATA:
            ESP_LOGI(TAG, "Mensaje recibido:");
            ESP_LOGI(TAG, "  Topic: %.*s", event->topic_len, event->topic);
            ESP_LOGI(TAG, "  Data: %.*s", event->data_len, event->data);
            break;
            
        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "❌ Error MQTT");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "Error de transporte TCP");
            }
            break;
            
        default:
            ESP_LOGD(TAG, "Evento MQTT: %d", event_id);
            break;
    }
}

esp_err_t mqtt_manager_init(void)
{
    ESP_LOGI(TAG, "Inicializando cliente MQTT...");
    ESP_LOGI(TAG, "  Broker: %s:%d", MQTT_BROKER_URI, MQTT_BROKER_PORT);
    ESP_LOGI(TAG, "  Client ID: %s", MQTT_CLIENT_ID);
    
    // Configuración del cliente MQTT
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .broker.address.port = MQTT_BROKER_PORT,
        .credentials.username = MQTT_USERNAME,
        .credentials.authentication.password = MQTT_PASSWORD,
        .credentials.client_id = MQTT_CLIENT_ID,
        .session.keepalive = 60,
        .session.last_will = {
            .topic = MQTT_TOPIC_STATUS,
            .msg = "offline",
            .qos = MQTT_QOS_1,
            .retain = 1,
        },
        .network.reconnect_timeout_ms = MQTT_RECONNECT_TIMEOUT_MS,
        .network.disable_auto_reconnect = false,
    };
    
    // Crear cliente MQTT
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "❌ Error al crear cliente MQTT");
        return ESP_FAIL;
    }
    
    // Registrar manejador de eventos
    esp_err_t err = esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, 
                                                    mqtt_event_handler, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "❌ Error al registrar eventos MQTT");
        return err;
    }
    
    // Iniciar cliente MQTT
    err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "❌ Error al iniciar cliente MQTT");
        return err;
    }
    
    ESP_LOGI(TAG, "✓ Cliente MQTT iniciado");
    return ESP_OK;
}

esp_err_t mqtt_publish(const char *topic, const char *data, int qos)
{
    if (!mqtt_connected) {
        ESP_LOGW(TAG, "⚠ No conectado al broker, mensaje descartado");
        return ESP_FAIL;
    }
    
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "❌ Cliente MQTT no inicializado");
        return ESP_FAIL;
    }
    
    int msg_id = esp_mqtt_client_publish(mqtt_client, topic, data, 0, qos, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "❌ Error al publicar mensaje");
        return ESP_FAIL;
    }
    
    ESP_LOGD(TAG, "Publicado en '%s': %s (msg_id=%d)", topic, data, msg_id);
    return ESP_OK;
}

bool mqtt_is_connected(void)
{
    return mqtt_connected;
}

void mqtt_manager_stop(void)
{
    if (mqtt_client != NULL) {
        mqtt_publish(MQTT_TOPIC_STATUS, "offline", MQTT_QOS_1);
        esp_mqtt_client_stop(mqtt_client);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = NULL;
        mqtt_connected = false;
        ESP_LOGI(TAG, "Cliente MQTT detenido");
    }
}
