// src/utils/logMask.hpp
#ifndef LOG_MASK_HPP
#define LOG_MASK_HPP

#include <cstddef>
#include <cstring>
#include <string>

namespace GrowController {

/**
 * @brief Mascara um segredo ou identificador sensível para uso seguro em logs.
 *
 * Nunca expõe o valor completo. Para entradas vazias ou nulas retorna "<empty>".
 * Só exibe os últimos 4 caracteres quando o comprimento for >= 9; caso contrário,
 * exibe apenas presença e tamanho ("*** (len=N)").
 */
inline std::string maskSecret(const char* value, size_t visibleTail = 4) {
    if (value == nullptr || value[0] == '\0') {
        return "<empty>";
    }
    const size_t len = std::strlen(value);
    if (visibleTail == 0 || len <= visibleTail * 2) {
        return "*** (len=" + std::to_string(len) + ")";
    }
    return std::string("***") + (value + (len - visibleTail)) + " (len=" + std::to_string(len) + ")";
}

/**
 * @brief Mascara completamente uma senha, exibindo apenas presença e tamanho.
 */
inline std::string maskPassword(const char* value) {
    if (value == nullptr || value[0] == '\0') {
        return "<empty>";
    }
    return "*** (len=" + std::to_string(std::strlen(value)) + ")";
}

} // namespace GrowController

#endif // LOG_MASK_HPP
