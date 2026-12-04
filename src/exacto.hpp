#pragma once

#include <cstdint>
#include <unordered_map>

using Conteos = std::unordered_map<std::uint32_t, std::uint64_t>;

inline std::uint64_t distancia_exacta(const Conteos& actual, const Conteos& anterior) {
    std::uint64_t distancia = 0;
    for (const auto& [ip, cuenta] : actual) {
        const auto encontrada = anterior.find(ip);
        const auto otra = encontrada == anterior.end() ? 0 : encontrada->second;
        distancia += cuenta >= otra ? cuenta - otra : otra - cuenta;
    }
    for (const auto& [ip, cuenta] : anterior) {
        if (actual.find(ip) == actual.end()) {
            distancia += cuenta;
        }
    }
    return distancia;
}
