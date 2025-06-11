// src/utils/logger.cpp
#include "logger.hpp"
#include <stdio.h>
#include <string.h>

// É necessário incluir o cabeçalho do FreeRTOS para as primitivas de semáforo
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace GrowController {

    // Códigos de cores ANSI
    constexpr const char* ANSI_RED    = "\033[31m";
    constexpr const char* ANSI_YELLOW = "\033[33m";
    constexpr const char* ANSI_BLUE   = "\033[34m";
    constexpr const char* ANSI_WHITE  = "\033[37m";
    constexpr const char* ANSI_RESET  = "\033[0m";

    // Definição e inicialização de membros estáticos
    Print* Logger::output = &Serial;
    SemaphoreHandle_t Logger::logMutex = nullptr;
    bool Logger::mutexInitialized = false;
    bool Logger::colorEnabled = true;

    LogLevel Logger::currentLevel = LogLevel::INFO;

    // Membros para supressão de duplicatas
    char Logger::lastLogMessage[256] = "";
    unsigned int Logger::repetitionCount = 0;
    LogLevel Logger::lastLogLevel = LogLevel::NONE;

    void Logger::init(Print& printPort, LogLevel level) {
        output = &printPort;
        currentLevel = level;
        
        if (!mutexInitialized) {
            logMutex = xSemaphoreCreateMutex();
            if (logMutex == nullptr) {
                if (output) {
                    output->print(ANSI_RED);
                    output->println("Logger ERROR: Failed to create mutex!");
                    output->print(ANSI_RESET);
                }
            } else {
                mutexInitialized = true;
            }
        }
        
        lastLogMessage[0] = '\0';
        repetitionCount = 0;

        info("Logger initialized. Color support: %s.", colorEnabled ? "enabled" : "disabled");
    }

    void Logger::setLevel(LogLevel level) {
        if (mutexInitialized && logMutex != nullptr) {
            if (xSemaphoreTake(logMutex, portMAX_DELAY) == pdTRUE) {
                flushRepetitions();
                currentLevel = level;
                xSemaphoreGive(logMutex);
            }
        } else {
            currentLevel = level;
        }
    }

    void Logger::setColorEnabled(bool enabled) {
        if (mutexInitialized && logMutex != nullptr) {
            if (xSemaphoreTake(logMutex, portMAX_DELAY) == pdTRUE) {
                colorEnabled = enabled;
                xSemaphoreGive(logMutex);
            }
        } else {
            colorEnabled = enabled;
        }
    }

    void Logger::flushRepetitions() {
        if (repetitionCount > 0) {
            const char* colorCode = "";
            const char* resetCode = "";
            if (colorEnabled) {
                switch(lastLogLevel) {
                    case LogLevel::ERROR: colorCode = ANSI_RED; break;
                    case LogLevel::WARN:  colorCode = ANSI_YELLOW; break;
                    case LogLevel::INFO:  colorCode = ANSI_BLUE; break;
                    case LogLevel::DEBUG: colorCode = ANSI_WHITE; break;
                    default: break;
                }
                resetCode = ANSI_RESET;
            }
            output->print(colorCode);
            output->print("... Last message repeated ");
            output->print(repetitionCount);
            output->print(" more time(s)");
            output->println(resetCode);
        }
        repetitionCount = 0;
        lastLogMessage[0] = '\0';
    }

    void Logger::logInternal(LogLevel level, const char* levelStr, const char* format, va_list args) {
        char buffer[256];
        vsnprintf(buffer, sizeof(buffer), format, args);

        if (strcmp(buffer, lastLogMessage) == 0 && level == lastLogLevel) {
            repetitionCount++;
            return;
        }

        flushRepetitions();

        strncpy(lastLogMessage, buffer, sizeof(lastLogMessage) - 1);
        lastLogMessage[sizeof(lastLogMessage) - 1] = '\0';
        lastLogLevel = level;

        const char* colorCode = "";
        const char* resetCode = "";
        if (colorEnabled) {
            switch(level) {
                case LogLevel::ERROR: colorCode = ANSI_RED;    break;
                case LogLevel::WARN:  colorCode = ANSI_YELLOW; break;
                case LogLevel::INFO:  colorCode = ANSI_BLUE;   break;
                case LogLevel::DEBUG: colorCode = ANSI_WHITE;  break;
                default: break;
            }
            resetCode = ANSI_RESET;
        }

        output->print(colorCode);
        output->print("[");
        output->print(levelStr);
        output->print("] ");
        output->print(buffer);
        output->println(resetCode);
        
        if (level == LogLevel::ERROR) {
            output->flush();
        }
    }

    void Logger::log(LogLevel level, const char* levelStr, const char* format, va_list args) {
        if (!output || currentLevel == LogLevel::NONE || level > currentLevel) {
            return;
        }

        bool mutexTaken = false;
        if (mutexInitialized && logMutex != nullptr) {
            if (xSemaphoreTake(logMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                mutexTaken = true;
            } else {
                return; 
            }
        }

        logInternal(level, levelStr, format, args);

        if (mutexTaken) {
            xSemaphoreGive(logMutex);
        }
    }

    void Logger::debug(const char* format, ...) {
        va_list args;
        va_start(args, format);
        log(LogLevel::DEBUG, "DEBUG", format, args);
        va_end(args);
    }

    void Logger::info(const char* format, ...) {
        va_list args;
        va_start(args, format);
        log(LogLevel::INFO, "INFO", format, args);
        va_end(args);
    }

    void Logger::warn(const char* format, ...) {
        va_list args;
        va_start(args, format);
        log(LogLevel::WARN, "WARN", format, args);
        va_end(args);
    }

    void Logger::error(const char* format, ...) {
        va_list args;
        va_start(args, format);
        log(LogLevel::ERROR, "ERROR", format, args);
        va_end(args);
    }

} // namespace GrowController