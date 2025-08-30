#ifndef TIME_SERVICE_HPP
#define TIME_SERVICE_HPP

#include "config.hpp" // Para a struct TimeConfig
#include <time.h>     // Para a struct tm
#include <RTClib.h>   // Para o RTC DS3231
#include "utils/logger.hpp" // Para logging
#include "utils/freeRTOSMutex.hpp" // Para FreeRTOSMutex

namespace GrowController {

/**
 * @brief Classe para gerenciar o serviço de tempo com sincronização NTP e RTC.
 * Encapsula a inicialização e obtenção da hora local, com fallback para RTC DS3231.
 */
class TimeService {
public:
    /**
     * @brief Construtor padrão.
     */
    TimeService();

    /**
     * @brief Destrutor padrão.
     */
    ~TimeService();

    // Desabilitar cópia e atribuição para evitar problemas de estado
    TimeService(const TimeService&) = delete;
    TimeService& operator=(const TimeService&) = delete;

    /**
     * @brief Inicializa o serviço de tempo, configurando o NTP e o RTC.
     * Deve ser chamado após a conexão WiFi ser estabelecida.
     *
     * @param config Referência à estrutura TimeConfig contendo o offset UTC, o servidor NTP e a configuração do RTC.
     * @return true Se a configuração inicial do NTP ou RTC foi bem-sucedida.
     * @return false Se houve um problema na configuração (ex: config NTP inválida e RTC ausente).
     */
    bool initialize(const TimeConfig& config);

    /**
     * @brief Obtém a hora local atual, priorizando NTP e usando RTC como fallback.
     * Tenta obter a hora do sistema (NTP) ou do RTC se NTP não estiver sincronizado.
     *
     * @param timeinfo Referência a uma struct tm que será preenchida com a hora atual se a função for bem-sucedida.
     * @return true Se a hora local foi obtida com sucesso (via NTP ou RTC).
     * @return false Se não foi possível obter a hora (serviço não inicializado ou ambas as fontes falharam).
     */
    bool getCurrentTime(struct tm& timeinfo);

    /**
     * @brief Verifica se o serviço de tempo foi inicializado (tentativa de configuração NTP ou RTC ocorreu).
     * Não garante que NTP ou RTC estejam *atualmente* sincronizados.
     *
     * @return true Se o método initialize() foi chamado com sucesso.
     * @return false Se initialize() ainda não foi chamado ou falhou na configuração.
     */
    bool isInitialized() const;

    /**
     * @brief Sincroniza o RTC com a hora do NTP, se necessário.
     * @return true Se o RTC foi atualizado com sucesso.
     * @return false Se não foi possível sincronizar (NTP não disponível ou RTC ausente).
     */
    bool syncRTCFromNTP();

    /**
     * @brief Inicia a tarefa FreeRTOS para sincronização periódica do RTC com o NTP.
     * @return true Se a tarefa foi criada com sucesso.
     * @return false Se houve falha ao criar a tarefa.
     */
    bool startSyncTask();

private:
    bool serviceInitializedState = false; // Estado interno da classe
    RTC_DS3231 rtc;                      // Instância do RTC DS3231
    bool rtcAvailable = false;           // Flag para indicar se o RTC está disponível
    unsigned long lastSyncTime = 0;      // Última sincronização NTP->RTC (em milissegundos)
    FreeRTOSMutex rtcMutex;              // Mutex para acesso thread-safe ao RTC
    TaskHandle_t syncTaskHandle = nullptr; // Handle da tarefa de sincronização

};

} // namespace GrowController

#endif // TIME_SERVICE_HPP