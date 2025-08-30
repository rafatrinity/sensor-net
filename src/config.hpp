#ifndef CONFIG_HPP
#define CONFIG_HPP

/**
 * @file config.hpp
 * @brief Configurações globais da aplicação GrowController.
 * Define constantes, estruturas e configurações específicas da placa para o projeto.
 */

#include <DHT.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <IPAddress.h>

/**
 * @brief Inclusão condicional das configurações da placa.
 * Seleciona o arquivo de configuração da placa com base no modelo definido.
 */
#if defined(ARDUINO_ESP32_DEV)
    #include "boards/board_esp32_dev.hpp"
    #define BOARD_NAME "ESP32 DevKit V1" /**< Nome da placa ESP32 DevKit V1 */
#elif defined(ARDUINO_SEEED_XIAO_ESP32C3)
    #include "boards/board_xiao_c3.hpp"
    #define BOARD_NAME "Seeed XIAO ESP32-C3" /**< Nome da placa Seeed XIAO ESP32-C3 */
#else
    #error "Placa não suportada. Crie um arquivo 'src/boards/board_your_board_name.hpp' e inclua-o condicionalmente em config.hpp."
#endif

/**
 * @brief Credenciais padrão do WiFi.
 * Usadas para conexão WiFi, com valores diferentes para testes unitários e produção.
 */
#ifdef UNIT_TEST
    #define WIFI_SSID "Wokwi-GUEST" /**< SSID padrão para testes unitários */
    #define WIFI_PASSWORD "" /**< Senha padrão para testes unitários (vazia) */
#else
    #define WIFI_SSID "Rafael" /**< SSID padrão para produção (TODO: usar método seguro) */
    #define WIFI_PASSWORD "ktm.6101" /**< Senha padrão para produção (TODO: usar método seguro) */
#endif

/**
 * @brief Configuração de IP estático.
 * Define se o dispositivo usará IP estático (1) ou DHCP (0).
 */
#define STATIC_IP_ENABLED 1

#if STATIC_IP_ENABLED
    const IPAddress LOCAL_IP(192, 168, 1, 180); /**< Endereço IP local estático */
    const IPAddress GATEWAY_IP(192, 168, 1, 1); /**< Endereço do gateway */
    const IPAddress SUBNET_MASK(255, 255, 255, 0); /**< Máscara de sub-rede */
    const IPAddress PRIMARY_DNS_IP(8, 8, 8, 8); /**< Endereço do DNS primário */
    const IPAddress SECONDARY_DNS_IP(8, 8, 4, 4); /**< Endereço do DNS secundário */
#endif

/**
 * @brief Configurações do servidor web e mDNS.
 */
#define HTTP_PORT 80 /**< Porta HTTP do servidor web */
#define MDNS_HOSTNAME "greenhouse" /**< Nome do host para mDNS */
#define MDNS_SERVICE_NAME "webserver" /**< Nome do serviço para mDNS */

/**
 * @brief Configurações gerais da aplicação.
 */
#define BAUD 115200 /**< Taxa de baud para comunicação serial */

/**
 * @brief Configurações de tentativas de inicialização.
 */
#define INIT_RETRY_COUNT 3 /**< Número de tentativas de inicialização */
#define INIT_RETRY_DELAY_MS 1000 /**< Atraso entre tentativas em milissegundos */

/**
 * @brief Semáforo para sincronização do MQTT.
 * Declarado como extern, será encapsulado no futuro no MqttManager.
 */
extern SemaphoreHandle_t mqttMutex;

/**
 * @brief Estrutura para configurações de WiFi.
 */
struct WiFiConfig {
    const char *ssid = WIFI_SSID; /**< SSID da rede WiFi */
    const char *password = WIFI_PASSWORD; /**< Senha da rede WiFi */
};

/**
 * @brief Estrutura para configurações do MQTT.
 */
struct MQTTConfig {
    const char* server = MQTT_SERVER; /**< Endereço do servidor MQTT */
    int port = MQTT_PORT; /**< Porta do servidor MQTT */
    const char* clientId = MQTT_CLIENT_ID; /**< ID do cliente MQTT */
    const char* roomTopic = MQTT_ROOM_TOPIC; /**< Tópico MQTT para a sala */
};

/**
 * @brief Estrutura para configurações de controle GPIO.
 */
struct GPIOControlConfig {
    int humidifierControlPin = GPIO_HUMIDITY_PIN; /**< Pino GPIO para controle de umidade */
    int dehumidifierControlPin = GPIO_DEHUMIDITY_PIN; /**< Pino GPIO para controle de desumidificação */
    int lightControlPin = GPIO_LIGHT_PIN; /**< Pino GPIO para controle de luz primário */
    // int lightControlPin2 = GPIO_LIGHT_PIN2; /**< Pino GPIO para controle de luz secundário */
};

/**
 * @brief Estrutura para configurações de tempo.
 * Inclui configurações para NTP e RTC DS3231.
 */
struct TimeConfig {
    long utcOffsetInSeconds = -10800; /**< Offset UTC em segundos (ex: -10800 para -3h) */
    const char* ntpServer = "pool.ntp.org"; /**< Endereço do servidor NTP */
    bool enableRTC = true; /**< Habilita/desabilita o uso do módulo RTC DS3231 */
};

/**
 * @brief Estrutura para configurações de sensores.
 */
struct SensorConfig {
    int dhtPin = DHT_PIN; /**< Pino GPIO para o sensor DHT */
    int dhtType = DHT22; /**< Tipo do sensor DHT (ex: DHT22) */
    int soilHumiditySensorPin = SOIL_HUMIDITY_PIN; /**< Pino GPIO para o sensor de umidade do solo */
};

/**
 * @brief Estrutura principal de configuração da aplicação.
 * Agrega todas as configurações específicas dos módulos.
 */
struct AppConfig {
    WiFiConfig wifi; /**< Configurações de WiFi */
    MQTTConfig mqtt; /**< Configurações de MQTT */
    GPIOControlConfig gpioControl; /**< Configurações de controle GPIO */
    TimeConfig time; /**< Configurações de tempo (NTP e RTC) */
    SensorConfig sensor; /**< Configurações de sensores */
};

#define BLE_SERVICE_UUID "12345678-1234-1234-1234-123456789abc"
#define BLE_CHARACTERISTIC_UUID "abcd1234-5678-1234-5678-123456789abc"

#endif // CONFIG_HPP