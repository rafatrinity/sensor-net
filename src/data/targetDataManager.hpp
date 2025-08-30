#ifndef TARGET_DATA_MANAGER_HPP
#define TARGET_DATA_MANAGER_HPP

#include <ArduinoJson.h> // Para desserialização
#include <time.h>        // Para struct tm
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <Arduino.h> // Para Serial (logs de erro) e memset
#include "nvs_flash.h"
#include "nvs.h"

namespace GrowController
{

  /**
   * @brief Estrutura para armazenar os valores alvo do sistema de controle de cultivo.
   */
  struct TargetValues
  {
    float airHumidity = 65;                ///< Umidade do ar alvo (em %, padrão: 65).
    float vpd = NAN;                       ///< Déficit de pressão de vapor alvo (em kPa, padrão: NAN).
    float soilHumidity = NAN;              ///< Umidade do solo alvo (em %, padrão: NAN).
    float temperature = 25;                ///< Temperatura alvo (em °C, padrão: 25).
    struct tm lightOnTime;                 ///< Horário alvo para ligar a luz (hora e minuto).
    struct tm lightOffTime;                ///< Horário alvo para desligar a luz (hora e minuto).
    float temperatureAlertThreshold = NAN; ///< Limiar de alerta para temperatura (em °C, padrão: NAN, e.g., +/- 2 graus).
    float humidityAlertThreshold = NAN;    ///< Limiar de alerta para umidade (em %, padrão: NAN, e.g., +/- 5%).
  };

  /**
   * @brief Classe para gerenciar valores alvo do sistema de cultivo, com persistência em NVS e thread-safety.
   */
  class TargetDataManager
  {
  public:
    /**
     * @brief Construtor. Inicializa os valores padrão e o mutex.
     */
    TargetDataManager();

    /**
     * @brief Destrutor. Libera o mutex e fecha o handle do NVS.
     */
    ~TargetDataManager();

    // Desabilita cópia e atribuição para evitar problemas com o mutex
    TargetDataManager(const TargetDataManager &) = delete;
    TargetDataManager &operator=(const TargetDataManager &) = delete;

    /**
     * @brief Atualiza os valores alvo a partir de um JsonDocument.
     * Thread-safe. Analisa campos conhecidos e atualiza os valores internos.
     *
     * @param doc Referência constante ao JsonDocument contendo os novos valores.
     * @return true Se pelo menos um valor alvo foi atualizado com sucesso.
     * @return false Se o parsing falhou ou nenhum valor conhecido foi encontrado/atualizado.
     */
    bool updateTargetsFromJson(const JsonDocument &doc);

    /**
     * @brief Obtém uma cópia segura de todos os valores alvo atuais.
     * Thread-safe.
     *
     * @return TargetValues Uma cópia dos valores alvo. Retorna valores padrão/NAN se o mutex não puder ser obtido.
     */
    TargetValues getTargets() const;

    // --- Getters individuais (thread-safe) ---

    /**
     * @brief Obtém o valor alvo para a umidade do ar.
     * Thread-safe.
     * @return float Valor alvo em %, ou NAN se não definido ou erro ao obter mutex.
     */
    float getTargetAirHumidity() const;

    /**
     * @brief Obtém o horário alvo para ligar a luz.
     * Thread-safe.
     * @return struct tm Estrutura com a hora e minuto. Retorna {0} se erro ao obter mutex.
     */
    struct tm getLightOnTime() const;

    /**
     * @brief Obtém o horário alvo para desligar a luz.
     * Thread-safe.
     * @return struct tm Estrutura com a hora e minuto. Retorna {0} se erro ao obter mutex.
     */
    struct tm getLightOffTime() const;

    /**
     * @brief Obtém o limiar de alerta para temperatura.
     * Thread-safe.
     * @return float Limiar em °C, ou NAN se não definido ou erro ao obter mutex.
     */
    float getTemperatureAlertThreshold() const;

    /**
     * @brief Obtém o limiar de alerta para umidade.
     * Thread-safe.
     * @return float Limiar em %, ou NAN se não definido ou erro ao obter mutex.
     */
    float getHumidityAlertThreshold() const;

    /**
     * @brief Obtém o token do bot do Telegram configurado para notificações.
     * Thread-safe.
     * @return String O token do bot, ou string vazia se não configurado ou em caso de erro no mutex.
     */
    String getTelegramBotToken() const;

    /**
     * @brief Obtém o ID do chat do Telegram configurado para notificações.
     * Thread-safe.
     * @return String O ID do chat, ou string vazia se não configurado ou em caso de erro no mutex.
     */
    String getTelegramChatId() const;

    /**
     * @brief Atualiza as configurações do Telegram (token do bot e ID do chat) e as persiste no NVS.
     * Thread-safe.
     * @param token O token do bot do Telegram.
     * @param chatId O ID do chat do Telegram.
     * @return bool True se a configuração foi atualizada e salva com sucesso, false caso contrário.
     */
    bool updateTelegramConfig(const String &token, const String &chatId);

  private:
    /**
     * @brief Carrega os valores alvo do armazenamento não volátil (NVS).
     * Thread-safe. Carrega os valores salvos anteriormente ou mantém os padrões se não encontrados.
     */
    void _loadTargetsFromNVS();

    /**
     * @brief Salva os valores alvo atuais no armazenamento não volátil (NVS).
     * Thread-safe. Persiste todos os valores da estrutura currentTargets.
     */
    void _saveTargetsToNVS();

    /**
     * @brief Helper interno para obter um valor float do JSON de forma segura.
     * @param key A chave JSON.
     * @param doc O JsonDocument.
     * @param outValue Referência para onde armazenar o valor.
     * @return true Se o valor foi encontrado, é um número e foi atualizado.
     * @return false Caso contrário.
     */
    bool _updateFloatValue(const char *key, const JsonDocument &doc, float &outValue);

    /**
     * @brief Helper interno para obter um valor de tempo (HH:MM) do JSON de forma segura.
     * @param key A chave JSON.
     * @param doc O JsonDocument.
     * @param outValue Referência para a struct tm a ser atualizada (apenas tm_hour, tm_min).
     * @return true Se o valor foi encontrado, é uma string no formato HH:MM e foi atualizado.
     * @return false Caso contrário.
     */
    bool _updateTimeValue(const char *key, const JsonDocument &doc, struct tm &outValue);

    TargetValues currentTargets;                               ///< Valores alvo atuais do sistema.
    String currentTelegramBotToken;                            ///< Token do bot do Telegram para notificações.
    String currentTelegramChatId;                              ///< ID do chat do Telegram para notificações.
    mutable SemaphoreHandle_t dataMutex;                       ///< Mutex para proteger acesso a currentTargets (mutable para getters const).
    static const TickType_t mutexTimeout = pdMS_TO_TICKS(200); ///< Timeout para aquisição do mutex em leituras (200 ms).
    static const char *NVS_NAMESPACE;                          ///< Namespace usado para armazenamento no NVS.
    nvs_handle_t _nvsHandle;                                   ///< Handle para acesso ao armazenamento NVS.
  };

} // namespace GrowController
#endif // TARGET_DATA_MANAGER_HPP