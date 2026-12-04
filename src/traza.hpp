#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

struct Paquete {
    std::uint64_t ts_us;
    std::uint32_t origen;
    std::uint32_t destino;
    std::uint16_t puerto_origen;
    std::uint16_t puerto_destino;
    std::uint16_t largo;
    std::uint8_t protocolo;
    std::uint8_t flags;
};

class LectorTraza {
public:
    explicit LectorTraza(std::istream& flujo) : flujo_(flujo) {}

    bool leer(Paquete& paquete);
    std::uint64_t paquetes() const { return paquetes_; }
    std::uint64_t primer_ts() const { return primer_ts_; }
    std::uint64_t ultimo_ts() const { return ultimo_ts_; }
    std::uint64_t duracion_us() const { return ultimo_ts_ - primer_ts_; }
    std::uint32_t primer_destino() const { return primer_destino_; }

private:
    std::istream& flujo_;
    std::uint64_t paquetes_ = 0;
    std::uint64_t primer_ts_ = 0;
    std::uint64_t ultimo_ts_ = 0;
    std::uint32_t primer_destino_ = 0;
};

std::string ipv4(std::uint32_t direccion);
std::uint64_t indice_intervalo(std::uint64_t transcurrido_us, std::uint64_t periodo_us);
