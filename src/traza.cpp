#include "traza.hpp"

#include <istream>
#include <stdexcept>

namespace {

template <typename Entero>
Entero little_endian(const unsigned char* bytes) {
    Entero valor = 0;
    for (std::size_t indice = 0; indice < sizeof(Entero); ++indice) {
        valor |= static_cast<Entero>(static_cast<Entero>(bytes[indice]) << (8 * indice));
    }
    return valor;
}

}  // namespace

bool LectorTraza::leer(Paquete& paquete) {
    unsigned char bytes[24];
    flujo_.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if (flujo_.bad()) {
        throw std::runtime_error("Error de lectura de la traza");
    }
    if (flujo_.eof() && flujo_.gcount() == 0) {
        return false;
    }
    if (!flujo_) {
        throw std::runtime_error("Registro truncado en el paquete " + std::to_string(paquetes_ + 1));
    }

    paquete = {
        little_endian<std::uint64_t>(bytes),
        little_endian<std::uint32_t>(bytes + 8),
        little_endian<std::uint32_t>(bytes + 12),
        little_endian<std::uint16_t>(bytes + 16),
        little_endian<std::uint16_t>(bytes + 18),
        little_endian<std::uint16_t>(bytes + 20),
        bytes[22],
        bytes[23],
    };
    if (paquete.flags & (1u << 5)) {
        throw std::runtime_error("Paquete IPv6 en el registro " + std::to_string(paquetes_ + 1) +
                                 ". Convierta con --ipv6 skip");
    }
    if (paquetes_ == 0) {
        primer_ts_ = paquete.ts_us;
        primer_destino_ = paquete.destino;
    } else if (paquete.ts_us < ultimo_ts_) {
        throw std::runtime_error("Marca de tiempo fuera de orden en el paquete " +
                                 std::to_string(paquetes_ + 1));
    }
    ultimo_ts_ = paquete.ts_us;
    ++paquetes_;
    return true;
}

std::string ipv4(std::uint32_t direccion) {
    return std::to_string(direccion >> 24) + '.' +
           std::to_string((direccion >> 16) & 0xFF) + '.' +
           std::to_string((direccion >> 8) & 0xFF) + '.' +
           std::to_string(direccion & 0xFF);
}

std::uint64_t indice_intervalo(std::uint64_t transcurrido_us, std::uint64_t periodo_us) {
    return transcurrido_us == 0 ? 1 : 1 + (transcurrido_us - 1) / periodo_us;
}
