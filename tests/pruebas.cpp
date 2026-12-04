#include "cauchy.hpp"
#include "exacto.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {

void verificar(bool condicion, const char* mensaje) {
    if (!condicion) {
        throw std::runtime_error(mensaje);
    }
}

void pesos() {
    verificar(mezclar(0) == 0xE220A8397B1DCDAFULL, "Mezclar(0) no coincide");
    constexpr std::uint32_t ip = 0xC0A80001;
    constexpr double referencias[] = {-0.889927650, -2.088573016, -26.926917514};
    for (std::size_t indice = 0; indice < 3; ++indice) {
        const auto fila = indice + 1;
        const auto valor = entrada(42, fila, ip);
        verificar(valor == entrada(42, fila, ip), "Entrada debe ser determinista");
        verificar(std::abs(valor - referencias[indice]) < 1e-8, "Peso de referencia incorrecto");
    }

    std::vector<double> muestra;
    muestra.reserve(256 * 4096);
    for (std::uint32_t destino = 0; destino < 4096; ++destino) {
        for (std::uint64_t fila = 1; fila <= 256; ++fila) {
            const auto valor = entrada(42, fila, destino);
            verificar(std::isfinite(valor), "Todos los pesos deben ser finitos");
            muestra.push_back(std::abs(valor));
        }
    }
    const double centro = mediana(muestra);
    verificar(std::abs(centro - 1) < 0.01, "Mediana de |Cji| lejos de 1");
    std::cout << "Mediana de |Cji| (" << muestra.size() << " pesos): " << centro << '\n';
}

void sketch() {
    constexpr std::size_t k = 16'384;
    constexpr std::uint64_t cuenta = 400;
    const SketchCauchy vacio(k, 42);
    SketchCauchy actual(k, 42);
    actual.actualizar(0xC0A80001, cuenta);
    const auto estimado = actual.distancia(vacio);
    verificar(std::abs(estimado / cuenta - 1) < 0.05, "Estimación incorrecta para una IP");
    verificar(actual.distancia(actual) == 0, "Un sketch debe cancelarse consigo mismo");
    SketchCauchy parte_a(k, 42), parte_b(k, 42), suma(k, 42);
    parte_a.actualizar(0xC0A80001, 150);
    parte_b.actualizar(0xC0A80001, 250);
    suma.sumar(parte_a);
    suma.sumar(parte_b);
    verificar(std::abs(suma.distancia(vacio) - estimado) < 1e-9,
              "La suma de intervalos debe conservar el sketch total");
    SketchCauchy otra_semilla(k, 7);
    otra_semilla.actualizar(0xC0A80001, cuenta);
    std::vector<double> diferencia(k);
    for (std::size_t j = 0; j < k; ++j) {
        diferencia[j] = std::abs(actual.valores()[j] - otra_semilla.valores()[j]);
    }
    const double diagnostico = mediana(diferencia);
    verificar(diagnostico > cuenta,
              "Semillas distintas no deben simular cancelación de cuentas idénticas");
    std::cout << "Cuentas idénticas, L exacto=0: misma semilla=0; semillas 42/7="
              << diagnostico << " (diagnóstico sin garantía)\n";

    for (const SketchCauchy& incompatible : {SketchCauchy(k, 43), SketchCauchy(32, 42)}) {
        bool rechazo = false;
        try {
            actual.distancia(incompatible);
        } catch (const std::invalid_argument&) {
            rechazo = true;
        }
        verificar(rechazo, "Distancia debe rechazar configuraciones incompatibles");
    }
    std::cout << "IP única (c=" << cuenta << ", k=" << k << "): " << estimado << '\n';
}

void cache() {
    SketchCauchy directo(128, 42), acumulado(128, 42);
    CacheCauchy cache(acumulado, 1);
    for (const auto ip : {0u, 0u, 1u, 1u, 0u, 2u, 2u, 2u, 0u}) {
        directo.actualizar(ip, 1);
        cache.registrar(ip);
    }
    verificar(cache.llamadas() == 4, "Cada colisión debe descargar su celda");
    cache.vaciar();
    cache.vaciar();
    verificar(cache.llamadas() == 5, "Vaciar dos veces debe descargar una sola vez");
    for (std::size_t fila = 0; fila < directo.valores().size(); ++fila) {
        const double referencia = directo.valores()[fila];
        verificar(std::abs(acumulado.valores()[fila] - referencia) <=
                      1e-12 * std::max(1.0, std::abs(referencia)),
                  "La caché debe conservar el valor de cada fila");
    }
}

void exacto() {
    const Conteos anterior{{1, 5}, {2, 3}};
    const Conteos actual{{1, 2}, {3, 4}};
    verificar(distancia_exacta(actual, anterior) == 10, "L exacto del ejemplo del enunciado");
    verificar(distancia_exacta(anterior, actual) == 10, "L exacto debe ser simétrico");
    verificar(distancia_exacta(actual, actual) == 0, "L exacto de intervalos iguales");
    verificar(distancia_exacta({}, actual) == 6, "L exacto contra intervalo vacío");
}

}  // namespace

int main() {
    try {
        std::cout << std::setprecision(9);
        pesos();
        sketch();
        cache();
        exacto();
        std::cout << "Pruebas de pesos, sketch, caché y referencia exacta aprobadas\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
