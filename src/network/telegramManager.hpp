#ifndef TELEGRAM_MANAGER_HPP
#define TELEGRAM_MANAGER_HPP

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include "data/targetDataManager.hpp"
#include "sensors/sensorManager.hpp"
#include "actuators/actuatorManager.hpp"
#include "utils/logger.hpp"
#include "utils/freeRTOSMutex.hpp"

namespace GrowController {

/**
 * @brief Gerencia a interação com o bot do Telegram
 * 
 * Esta classe é responsável por gerenciar todas as interações com o bot do Telegram,
 * incluindo o processamento de comandos recebidos e o envio de mensagens de status.
 * Utiliza uma tarefa FreeRTOS dedicada para verificar novas mensagens periodicamente.
 */
class TelegramManager {
public:
    /**
     * @brief Construtor do TelegramManager
     * 
     * @param targetMgr Ponteiro para o gerenciador de alvos
     * @param sensorMgr Ponteiro para o gerenciador de sensores
     * @param actuatorMgr Ponteiro para o gerenciador de atuadores
     * 
     * @throws Nenhuma exceção é lançada, mas erros são registrados via Logger
     */
    TelegramManager(TargetDataManager* targetMgr, 
                   SensorManager* sensorMgr, 
                   ActuatorManager* actuatorMgr);
    
    /**
     * @brief Inicializa o gerenciador do Telegram
     * 
     * Configura o cliente SSL, cria a instância do bot e inicia a tarefa FreeRTOS
     * se as credenciais estiverem disponíveis.
     */
    void begin();

    /**
     * @brief Verifica se o bot está ativo e configurado
     * 
     * @return true Se o bot está ativo e as credenciais estão configuradas
     * @return false Caso contrário
     */
    bool isEnabled() const;

    /**
     * @brief Verifica e atualiza as credenciais do bot
     * 
     * Verifica se houve alteração no token ou chat_id e atualiza a instância do bot
     * se necessário.
     */
    void checkCredentialsUpdate();

    /**
     * @brief Envia uma mensagem para o chat configurado
     *
     * @param message Texto da mensagem a ser enviada
     */
    void sendMessage(const String& message); // Moved to public

private:
    /**
     * @brief Função estática executada pela tarefa FreeRTOS
     * 
     * @param pvParameters Ponteiro para a instância do TelegramManager
     */
    static void taskFunction(void* pvParameters);

    /**
     * @brief Processa novas mensagens recebidas do Telegram
     * 
     * Verifica e processa todas as mensagens pendentes na fila do bot.
     */
    void processNewMessages();

    /**
     * @brief Processa um comando recebido
     * 
     * @param text Texto do comando recebido
     * @param chat_id ID do chat que enviou o comando
     * @param from_name Nome do usuário que enviou o comando
     */
    void handleCommand(const String& text, const String& chat_id, const String& from_name);

    /**
     * @brief Envia uma mensagem para o chat configurado
     * 
     * @param message Texto da mensagem a ser enviada
     */
    /**
     * @brief Valida se o chat_id é autorizado
     * 
     * @param chat_id ID do chat a ser validado
     * @return true Se o chat_id corresponde ao configurado
     * @return false Caso contrário
     */
    bool validateChatId(const String& chat_id) const;
    
    /**
     * @brief Processa o comando /status
     * 
     * Envia uma mensagem com o status atual dos sensores, atuadores e valores alvo.
     * 
     * @param chat_id ID do chat para enviar a resposta
     */
    void handleStatusCommand(const String& chat_id);

    /**
     * @brief Processa o comando /set_target_humidity
     * 
     * @param chat_id ID do chat para enviar a resposta
     * @param param Valor da umidade alvo (0-100%)
     */
    void handleSetTargetHumidity(const String& chat_id, const String& param);

    /**
     * @brief Processa o comando /set_target_temperature
     * 
     * @param chat_id ID do chat para enviar a resposta
     * @param param Valor da temperatura alvo (0-50°C)
     */
    void handleSetTargetTemperature(const String& chat_id, const String& param);

    /**
     * @brief Processa os comandos /set_light_on_time e /set_light_off_time
     * 
     * @param chat_id ID do chat para enviar a resposta
     * @param param Horário no formato HH:MM
     * @param isOn true para horário de ligar, false para horário de desligar
     */
    void handleSetLightTime(const String& chat_id, const String& param, bool isOn);

    /**
     * @brief Processa o comando /help
     * 
     * Envia uma mensagem com a lista de comandos disponíveis.
     * 
     * @param chat_id ID do chat para enviar a resposta
     */
    void handleHelpCommand(const String& chat_id);

    /**
     * @brief Formata a mensagem de status dos sensores
     * 
     * @return String Texto formatado com os valores atuais dos sensores
     */
    String formatSensorStatus() const;

    /**
     * @brief Formata a mensagem de status dos atuadores
     * 
     * @return String Texto formatado com o estado atual dos atuadores
     */
    String formatActuatorStatus() const;

    /**
     * @brief Formata a mensagem com os valores alvo
     * 
     * @return String Texto formatado com os valores alvo configurados
     */
    String formatTargetValues() const;

    /** @name Dependências */
    ///@{
    TargetDataManager* targetDataManager_; /**< Gerenciador de valores alvo */
    SensorManager* sensorManager_;         /**< Gerenciador de sensores */
    ActuatorManager* actuatorManager_;     /**< Gerenciador de atuadores */
    ///@}

    /** @name Cliente e Bot do Telegram */
    ///@{
    WiFiClientSecure client_;                     /**< Cliente SSL para comunicação segura */
    std::unique_ptr<UniversalTelegramBot> bot_;  /**< Instância do bot do Telegram */
    ///@}

    /** @name Configuração */
    ///@{
    String botToken_;  /**< Token de autenticação do bot */
    String chatId_;    /**< ID do chat autorizado */
    ///@}

    /** @name Estado da tarefa */
    ///@{
    TaskHandle_t taskHandle_ = nullptr;               /**< Handle da tarefa FreeRTOS */
    static constexpr uint32_t STACK_SIZE = 8192;     /**< Tamanho da pilha da tarefa */
    static constexpr UBaseType_t PRIORITY = 1;       /**< Prioridade da tarefa */
    static constexpr uint32_t CHECK_INTERVAL_MS = 1000; /**< Intervalo entre verificações */
    ///@}

    /** @name Concorrência */
    ///@{
    FreeRTOSMutex mutex_; /**< Mutex para proteção de recursos compartilhados */
    ///@}
};

} // namespace GrowController

#endif // TELEGRAM_MANAGER_HPP
