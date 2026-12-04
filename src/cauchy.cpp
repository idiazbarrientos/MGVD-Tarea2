#include "cauchy.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

std::uint64_t mezclar(std::uint64_t valor) {
    valor += 0x9E3779B97F4A7C15ULL;
    valor = (valor ^ (valor >> 30)) * 0xBF58476D1CE4E5B9ULL;
    valor = (valor ^ (valor >> 27)) * 0x94D049BB133111EBULL;
    return valor ^ (valor >> 31);
}

namespace {

double peso(std::uint64_t semilla_mezclada, std::uint64_t fila, std::uint32_t ip) {
    constexpr double pi = 3.14159265358979323846;
    const auto hash = mezclar(mezclar(semilla_mezclada ^ fila) ^ ip);
    const double uniforme = (static_cast<double>(hash >> 12) + 0.5) * 0x1p-52;
    return std::tan(pi * (uniforme - 0.5));
}

}  // namespace

double entrada(std::uint64_t semilla, std::uint64_t fila, std::uint32_t ip) {
    return peso(mezclar(semilla), fila, ip);
}

double mediana(std::vector<double>& valores) {
    if (valores.empty()) {
        throw std::invalid_argument("La mediana requiere al menos un valor");
    }
    auto medio = valores.begin() + valores.size() / 2;
    std::nth_element(valores.begin(), medio, valores.end());
    if (valores.size() % 2 != 0) {
        return *medio;
    }
    return (*std::max_element(valores.begin(), medio) + *medio) / 2;
}

SketchCauchy::SketchCauchy(std::size_t filas, std::uint64_t semilla)
    : semilla_(semilla), semilla_mezclada_(mezclar(semilla)), valores_(filas, 0) {
    if (filas == 0) {
        throw std::invalid_argument("k debe ser positivo");
    }
}

void SketchCauchy::actualizar(std::uint32_t ip, std::uint64_t cuenta) {
    const double cantidad = static_cast<double>(cuenta);
    for (std::size_t indice = 0; indice < valores_.size(); ++indice) {
        valores_[indice] += cantidad * peso(semilla_mezclada_, indice + 1, ip);
    }
}

void SketchCauchy::reiniciar() {
    std::fill(valores_.begin(), valores_.end(), 0.0);
}

void SketchCauchy::sumar(const SketchCauchy& otro) {
    if (semilla_ != otro.semilla_ || valores_.size() != otro.valores_.size()) {
        throw std::invalid_argument("La suma requiere el mismo k y la misma semilla");
    }
    for (std::size_t j = 0; j < valores_.size(); ++j) valores_[j] += otro.valores_[j];
}

double SketchCauchy::distancia(const SketchCauchy& otro) const {
    if (semilla_ != otro.semilla_ || valores_.size() != otro.valores_.size()) {
        throw std::invalid_argument("Los sketches deben tener el mismo k y la misma semilla");
    }
    std::vector<double> diferencias(valores_.size());
    for (std::size_t indice = 0; indice < valores_.size(); ++indice) {
        diferencias[indice] = std::abs(valores_[indice] - otro.valores_[indice]);
    }
    return mediana(diferencias);
}

CacheCauchy::CacheCauchy(SketchCauchy& sketch, std::size_t capacidad)
    : sketch_(sketch), celdas_(capacidad) {}

void CacheCauchy::aplicar(std::uint32_t ip, std::uint64_t cuenta) {
    sketch_.actualizar(ip, cuenta);
    ++llamadas_;
}

void CacheCauchy::registrar(std::uint32_t ip) {
    if (celdas_.empty()) {
        aplicar(ip, 1);
        return;
    }
    auto& celda = celdas_[mezclar(ip) % celdas_.size()];
    if (celda.cuenta != 0 && celda.ip != ip) {
        aplicar(celda.ip, celda.cuenta);
        celda.cuenta = 0;
    }
    celda.ip = ip;
    ++celda.cuenta;
}

void CacheCauchy::vaciar() {
    for (auto& celda : celdas_) {
        if (celda.cuenta != 0) {
            aplicar(celda.ip, celda.cuenta);
            celda.cuenta = 0;
        }
    }
}
