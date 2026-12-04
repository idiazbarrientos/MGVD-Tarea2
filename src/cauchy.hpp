#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

std::uint64_t mezclar(std::uint64_t valor);
double entrada(std::uint64_t semilla, std::uint64_t fila, std::uint32_t ip);
double mediana(std::vector<double>& valores);

class SketchCauchy {
public:
    SketchCauchy(std::size_t filas, std::uint64_t semilla);

    void actualizar(std::uint32_t ip, std::uint64_t cuenta);
    void sumar(const SketchCauchy& otro);
    void reiniciar();
    double distancia(const SketchCauchy& otro) const;
    const std::vector<double>& valores() const { return valores_; }

private:
    std::uint64_t semilla_;
    std::uint64_t semilla_mezclada_;
    std::vector<double> valores_;
};

class CacheCauchy {
public:
    CacheCauchy(SketchCauchy& sketch, std::size_t capacidad);

    void registrar(std::uint32_t ip);
    void vaciar();
    std::uint64_t llamadas() const { return llamadas_; }

private:
    struct Celda {
        std::uint64_t cuenta = 0;
        std::uint32_t ip = 0;
    };

    void aplicar(std::uint32_t ip, std::uint64_t cuenta);

    SketchCauchy& sketch_;
    std::vector<Celda> celdas_;
    std::uint64_t llamadas_ = 0;
};
