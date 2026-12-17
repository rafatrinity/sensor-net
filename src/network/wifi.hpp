#ifndef WIFI_MANAGER_HPP
#define WIFI_MANAGER_HPP

#include "config.hpp" // Para WiFiConfig
#include "ui/displayManager.hpp"
#include "bleManager.hpp"
#include "utils/logger.hpp"
#include "utils/freeRTOSMutex.hpp"
#include <WiFi.h>
#include <Preferences.h>

namespace GrowController {

/**
 * @brief Estrutura para passar parâmetros à tarefa de conexão WiFi.
 */
struct WiFiTaskParams {
    const WiFiConfig* wifiConfig = nullptr; /**< Configuração WiFi (SSID, senha). */
    DisplayManager* displayMgr = nullptr;   /**< Ponteiro para o DisplayManager. */
    BLEManager* bleMgr = nullptr;           /**< Ponteiro para o BLEManager. */
};

/**
 * @brief Classe para gerenciar a conexão WiFi e credenciais.
 */
class WiFiManager {
public:
    /**
     * @brief Construtor padrão.
     */
    WiFiManager();

    /**
     * @brief Inicializa o gerenciador WiFi e inicia a tarefa de conexão.
     * @param config Configuração WiFi (SSID, senha).
     * @param displayMgr Referência ao DisplayManager para exibir status.
     * @param bleMgr Referência ao BLEManager para ativar modo de pareamento em caso de falha.
     * @return true Se a tarefa de conexão foi criada com sucesso, false caso contrário.
     */
    bool begin(const WiFiConfig& config, DisplayManager& displayMgr, BLEManager& bleMgr);

    /**
     * @brief Salva as credenciais WiFi em armazenamento não volátil.
     * @param ssid SSID da rede WiFi.
     * @param password Senha da rede WiFi.
     */
    void saveWiFiCredentials(const char* ssid, const char* password);

    /**
     * @brief Carrega as credenciais WiFi do armazenamento não volátil.
     * @param ssid Buffer para armazenar o SSID.
     * @param ssidMaxLength Tamanho máximo do buffer de SSID (incluindo terminador nulo).
     * @param password Buffer para armazenar a senha.
     * @param passwordMaxLength Tamanho máximo do buffer de senha (incluindo terminador nulo).
     * @return true Se as credenciais foram carregadas com sucesso, false caso contrário.
     */
    bool loadWiFiCredentials(char* ssid, size_t ssidMaxLength, char* password, size_t passwordMaxLength);

private:
    /**
     * @brief Tarefa FreeRTOS para conectar ao WiFi.
     * @param parameter Ponteiro para a instância de WiFiManager.
     */
    static void connectToWiFiTask(void* parameter);

    WiFiTaskParams taskParams_; /**< Parâmetros persistentes para a tarefa de conexão WiFi. */
    FreeRTOSMutex wifiMutex;    /**< Mutex para proteger operações WiFi. */
    Preferences preferences;    /**< Objeto para gerenciar armazenamento não volátil. */
};

} // namespace GrowController

#endif // WIFI_MANAGER_HPP