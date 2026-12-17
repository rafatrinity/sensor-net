#ifndef BOARD_XIAO_C3_HPP
#define BOARD_XIAO_C3_HPP

// --- Definições de Pinos para Seeed Studio XIAO ESP32-C3 ---


// Pinos de Controle GPIO (Atuadores)
// Relés ativos em HIGH (decisão do dono, 2026-12-15): HIGH liga, LOW desliga.
// GPIO 3/4/5 evitam strapping do ESP32-C3 (2/8/9), USB (18/19) e UART0 (20/21).
#define RELAY_ACTIVE_HIGH 1
#define GPIO_LIGHT_PIN 4       // D2 - relé da iluminação
#define GPIO_HUMIDITY_PIN 5    // D3 - relé do umidificador
#define GPIO_DEHUMIDITY_PIN 3  // D1 - relé do desumidificador

// Pinos de Sensores
#define DHT_PIN 10           // (D10) Pino de dados do sensor DHT22
#define SOIL_HUMIDITY_PIN 2 // (D0 - ADC1_CH2) Pino para o sensor de umidade do solo

// Define o pino do botão para ativar o modo de pareamento
#define PAIRING_BUTTON_PIN 1


// Pinos I2C para o LCD
// No XIAO ESP32-C3, os pinos padrão para I2C são:
#define SDA 6                // (D6) Pino SDA do I2C
#define SCL 7                // (D7) Pino SCL do I2C

// --- Configuração do Display LCD/OLED ---
// Verifique o endereço do seu display! 0x3C ou 0x3D são comuns para OLEDs. 0x27 para LCDs.
#define LCD_I2C_ADDR 0x27    // Exemplo para OLED comum no XIAO C3 (VERIFIQUE O SEU!)
#define LCD_COLS 16          // Ajuste se usar OLED maior/diferente
#define LCD_ROWS 2           // Ajuste se usar OLED maior/diferente

// --- Definições Específicas da Instalação/Board ---
// (Podem variar dependendo de como você quer identificar esta unidade)
// --- Definições Específicas da Instalação/Board ---
#ifdef UNIT_TEST
    // --- Configurações para WOKWI / Teste ---
    #define MQTT_SERVER "mqtt.wokwi.com" 
    #define MQTT_PORT 1883               
    #define MQTT_ROOM_TOPIC "test"       
    #define MQTT_CLIENT_ID "ESP-xiao-C3_test" 
#else
    // --- Configurações para Placa Real ---
    #define MQTT_SERVER "192.168.1.11"  
    #define MQTT_PORT 1883              
    #define MQTT_ROOM_TOPIC "01"        
    #define MQTT_CLIENT_ID "ESP-xiao-C3"   
#endif
#endif // BOARD_XIAO_C3_HPP