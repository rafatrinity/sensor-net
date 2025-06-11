/**
 * @file logger.hpp
 * @brief Um utilitário de log thread-safe e rico em funcionalidades para projetos baseados em FreeRTOS.
 *
 * Fornece uma classe estática Logger com múltiplos níveis de log, supressão de mensagens duplicadas,
 * saída opcional com código de cores e segurança de thread através de mutexes.
 */
#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <Arduino.h>
#include <stdarg.h> // Para va_list
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace GrowController {

    /**
     * @enum LogLevel
     * @brief Define os níveis de severidade para as mensagens de log.
     *
     * Os níveis são hierárquicos. Definir um nível (ex: INFO) exibirá mensagens
     * daquele nível e de todos os níveis mais severos (WARN, ERROR). A ordem numérica é
     * importante para a lógica de filtragem.
     */
    enum class LogLevel {
        DEBUG = 0,
        INFO  = 1,
        WARN  = 2,
        ERROR = 3,
        NONE  = 4
    };

    /**
     * @class Logger
     * @brief Uma classe estática que fornece uma interface de log global.
     */
    class Logger {
    public:
        /**
         * @brief Inicializa o Logger.
         * @param printPort O objeto Print para o qual a saída será direcionada (ex: Serial).
         * @param level O nível de log inicial a ser definido.
         */
        static void init(Print &printPort = Serial, LogLevel level = LogLevel::INFO);

        /**
         * @brief Define o nível de log atual.
         * @details Mensagens com severidade menor que este nível serão suprimidas.
         * Esta operação é thread-safe e irá descarregar qualquer contagem de repetição pendente.
         * @param level O novo nível de log.
         */
        static void setLevel(LogLevel level);

        /**
         * @brief Ativa ou desativa a saída colorida usando códigos de escape ANSI.
         * @details Esta operação é thread-safe.
         * @param enabled Defina como true para ativar cores, false para desativar.
         */
        static void setColorEnabled(bool enabled);

        /**
         * @brief Registra uma mensagem no nível DEBUG.
         * @param format A string de formato, semelhante ao printf.
         * @param ... Os argumentos variáveis para a string de formato.
         */
        static void debug(const char *format, ...);

        /**
         * @brief Registra uma mensagem no nível INFO.
         * @param format A string de formato, semelhante ao printf.
         * @param ... Os argumentos variáveis para a string de formato.
         */
        static void info(const char *format, ...);

        /**
         * @brief Registra uma mensagem no nível WARN.
         * @param format A string de formato, semelhante ao printf.
         * @param ... Os argumentos variáveis para a string de formato.
         */
        static void warn(const char *format, ...);

        /**
         * @brief Registra uma mensagem no nível ERROR.
         * @param format A string de formato, semelhante ao printf.
         * @param ... Os argumentos variáveis para a string de formato.
         */
        static void error(const char *format, ...);

    private:
        /**
         * @brief A função de log principal que lida com o bloqueio de mutex, formatação e impressão.
         * @param level O nível de severidade da mensagem.
         * @param levelStr Uma representação em string do nível (ex: "INFO").
         * @param format A string de formato.
         * @param args A va_list de argumentos.
         */
        static void log(LogLevel level, const char *levelStr, const char *format, va_list args);

         /**
         * @brief A implementação interna da lógica de log.
         * @details Esta função é chamada por log() após o mutex ser adquirido.
         *          Ela lida com a formatação, supressão de duplicatas e impressão real.
         */
        static void logInternal(LogLevel level, const char* levelStr, const char* format, va_list args);


        /**
         * @brief Imprime a contagem de repetições, se houver, e zera o contador.
         * @details Este método deve ser chamado com o mutex já bloqueado para garantir a segurança.
         */
        static void flushRepetitions();

        /// @brief O stream (ex: Serial) onde os logs serão escritos.
        static Print *output;
        /// @brief O nível de log atual. Mensagens com severidade inferior a este serão ignoradas.
        static LogLevel currentLevel;
        /// @brief O mutex usado para garantir acesso thread-safe ao stream de saída e ao estado interno.
        static SemaphoreHandle_t logMutex;
        /// @brief Flag que indica se o mutex foi inicializado com sucesso.
        static bool mutexInitialized;
        /// @brief Flag para controlar se os códigos de cor ANSI são usados na saída.
        static bool colorEnabled;

        // --- Membros para supressão de logs duplicados ---
        /// @brief Armazena a última mensagem registrada para detectar repetições.
        static char lastLogMessage[256];
        /// @brief Conta quantas vezes a última mensagem foi repetida consecutivamente.
        static unsigned int repetitionCount;
        /// @brief Armazena o nível de log da última mensagem.
        static LogLevel lastLogLevel;
    };

} // namespace GrowController

#endif // LOGGER_HPP