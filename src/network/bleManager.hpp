#ifndef BLE_MANAGER_HPP
#define BLE_MANAGER_HPP

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <ArduinoJson.h>
#include "utils/logger.hpp"
#include "ui/displayManager.hpp"

namespace GrowController {

/**
 * @brief Classe para gerenciar a inicialização do BLE e modo de pareamento.
 */
class BLEManager {
public:
    /**
     * @brief Construtor que inicializa o gerenciador BLE com o pino do botão de pareamento e o DisplayManager.
     * @param pairingButtonPin Pino GPIO usado para o botão de pareamento.
     * @param displayMgr Referência ao DisplayManager para exibir mensagens de status.
     */
    BLEManager(int pairingButtonPin, DisplayManager& displayMgr);

    /**
     * @brief Ativa o modo de pareamento BLE, desconectando o WiFi e iniciando a publicidade BLE.
     * @param displayMgr Referência ao DisplayManager para exibir mensagens de status.
     */
    void activatePairingMode(DisplayManager& displayMgr);

    /**
     * @brief Inicia a tarefa FreeRTOS para monitoramento do botão de pareamento.
     * @return true Se a tarefa foi criada com sucesso, false caso contrário.
     */
    bool startButtonTask();

    /**
     * @brief Verifica se o modo de publicidade BLE está ativo.
     * @return true Se o BLE está em modo de publicidade, false caso contrário.
     */
    bool isAdvertising() const;

    /**
     * @brief Define um callback para notificar quando credenciais WiFi são recebidas.
     * @param callback Função a ser chamada com o SSID e a senha recebidos.
     */
    using WiFiCredentialsCallback = void (*)(const char* ssid, const char* password);
    void setCredentialsCallback(WiFiCredentialsCallback callback);

private:
    /**
     * @brief UUID do serviço BLE.
     */
    static const char* SERVICE_UUID;

    /**
     * @brief UUID da característica BLE.
     */
    static const char* CHARACTERISTIC_UUID;

    /**
     * @brief Classe interna para gerenciar callbacks de escrita na característica BLE.
     */
    class CharacteristicCallbacks : public BLECharacteristicCallbacks {
    public:
        CharacteristicCallbacks(BLEManager* parent) : parent(parent) {}
        void onWrite(BLECharacteristic* pChar) override;

    private:
        BLEManager* parent; /**< Ponteiro para a instância pai do BLEManager. */
    };

    BLEServer* server;              /**< Ponteiro para o servidor BLE. */
    BLECharacteristic* characteristic; /**< Ponteiro para a característica BLE. */
    bool advertising;               /**< Estado da publicidade BLE. */
    int pairingButtonPin;           /**< Pino do botão de pareamento. */
    DisplayManager* displayMgr;      /**< Ponteiro para o DisplayManager. */
    WiFiCredentialsCallback credentialsCallback; /**< Callback para credenciais WiFi. */
};

} // namespace GrowController

#endif // BLE_MANAGER_HPP