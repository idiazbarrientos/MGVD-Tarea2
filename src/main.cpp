#include "cauchy.hpp"
#include "exacto.hpp"
#include "traza.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace {

constexpr std::uint64_t microsegundos_por_segundo = 1'000'000;

struct Opciones {
    std::uint64_t periodo_us = 10 * microsegundos_por_segundo;
    std::uint64_t semilla = 42;
    std::size_t k = 128;
    std::size_t capacidad = 4096;
    std::uint64_t limite = 0;
    bool sketch = true;
    bool exacto = false;
};

template <typename Entero>
Entero entero(std::string_view texto, std::string_view opcion) {
    Entero valor{};
    const auto [fin, error] = std::from_chars(texto.data(), texto.data() + texto.size(), valor);
    if (error != std::errc{} || fin != texto.data() + texto.size()) {
        throw std::invalid_argument("Valor entero inválido para " + std::string(opcion));
    }
    return valor;
}

Opciones leer_opciones(int argc, char** argv) {
    Opciones opciones;
    for (int indice = 3; indice < argc; indice += 2) {
        const std::string_view clave = argv[indice];
        if (indice + 1 == argc) {
            throw std::invalid_argument("Falta el valor de " + std::string(clave));
        }
        const std::string_view valor = argv[indice + 1];
        if (clave == "--T") {
            const auto segundos = entero<std::uint64_t>(valor, clave);
            if (segundos == 0 || segundos > std::numeric_limits<std::uint64_t>::max() /
                                                 microsegundos_por_segundo) {
                throw std::invalid_argument("T fuera del rango permitido en segundos");
            }
            opciones.periodo_us = segundos * microsegundos_por_segundo;
        } else if (clave == "--k") {
            opciones.k = entero<std::size_t>(valor, clave);
            if (opciones.k == 0) {
                throw std::invalid_argument("k debe ser positivo");
            }
        } else if (clave == "--semilla") {
            opciones.semilla = entero<std::uint64_t>(valor, clave);
        } else if (clave == "--B") {
            opciones.capacidad = entero<std::size_t>(valor, clave);
        } else if (clave == "--max-comparaciones") {
            opciones.limite = entero<std::uint64_t>(valor, clave);
        } else if (clave == "--modo") {
            opciones.sketch = valor == "sketch" || valor == "ambos";
            opciones.exacto = valor == "exacto" || valor == "ambos";
            if (!opciones.sketch && !opciones.exacto) {
                throw std::invalid_argument("--modo debe ser sketch, exacto o ambos");
            }
        } else {
            throw std::invalid_argument("Opción desconocida: " + std::string(clave));
        }
    }
    return opciones;
}

void inspeccionar(LectorTraza& traza) {
    Paquete paquete;
    while (traza.leer(paquete)) {
    }
    if (traza.paquetes() == 0) {
        throw std::runtime_error("La traza está vacía");
    }
    std::cout << "paquetes,primer_ts_us,ultimo_ts_us,duracion_us,primer_destino\n"
              << traza.paquetes() << ',' << traza.primer_ts() << ',' << traza.ultimo_ts()
              << ',' << traza.duracion_us() << ',' << ipv4(traza.primer_destino()) << '\n';
}

struct SketchesConsecutivos {
    explicit SketchesConsecutivos(const Opciones& opciones)
        : actual(opciones.k, opciones.semilla), anterior(opciones.k, opciones.semilla),
          cache(actual, opciones.capacidad) {}

    SketchCauchy actual;
    SketchCauchy anterior;
    CacheCauchy cache;
};

void consecutivos(LectorTraza& traza, const Opciones& opciones) {
    std::optional<SketchesConsecutivos> sketches;
    if (opciones.sketch) {
        sketches.emplace(opciones);
    }
    Conteos conteos_actuales, conteos_anteriores;
    std::uint64_t q = 1;
    std::uint64_t paquetes_actuales = 0, paquetes_anteriores = 0;
    std::uint64_t paquetes_cerrados = 0, llamadas_cerradas = 0, comparaciones = 0;
    bool limite_alcanzado = false;

    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "q,N_actual,N_anterior,L_estimado,L_exacto,r_estimado,r_exacto\n";

    Paquete paquete;
    while (traza.leer(paquete)) {
        const auto transcurrido_us = paquete.ts_us - traza.primer_ts();
        const auto destino_q = indice_intervalo(transcurrido_us, opciones.periodo_us);
        while (q < destino_q) {
            paquetes_cerrados += paquetes_actuales;
            if (sketches) {
                sketches->cache.vaciar();
                llamadas_cerradas = sketches->cache.llamadas();
            }
            if (q >= 2) {
                const double estimado = sketches ? sketches->actual.distancia(sketches->anterior) : 0;
                const auto exacto = opciones.exacto
                    ? distancia_exacta(conteos_actuales, conteos_anteriores) : 0;
                const double total = static_cast<double>(paquetes_actuales) +
                                     static_cast<double>(paquetes_anteriores);

                std::cout << q << ',' << paquetes_actuales << ',' << paquetes_anteriores << ',';
                if (sketches) std::cout << estimado;
                std::cout << ',';
                if (opciones.exacto) std::cout << exacto;
                std::cout << ',';
                if (sketches && total > 0) std::cout << estimado / total;
                std::cout << ',';
                if (opciones.exacto && total > 0) std::cout << static_cast<double>(exacto) / total;
                std::cout << '\n';

                if (++comparaciones == opciones.limite) {
                    limite_alcanzado = true;
                    break;
                }
            }
            if (sketches) {
                std::swap(sketches->actual, sketches->anterior);
                sketches->actual.reiniciar();
            }
            if (opciones.exacto) {
                conteos_actuales.swap(conteos_anteriores);
                conteos_actuales.clear();
            }
            paquetes_anteriores = paquetes_actuales;
            paquetes_actuales = 0;
            ++q;
        }
        if (limite_alcanzado) {
            break;
        }
        if (sketches) sketches->cache.registrar(paquete.destino);
        if (opciones.exacto) ++conteos_actuales[paquete.destino];
        ++paquetes_actuales;
    }

    if (traza.paquetes() == 0) {
        throw std::runtime_error("La traza está vacía");
    }
    std::cerr << "paquetes_leidos=" << traza.paquetes() << " duracion_observada_us="
              << traza.duracion_us() << " comparaciones=" << comparaciones
              << " paquetes_cerrados=" << paquetes_cerrados;
    if (sketches) {
        std::cerr << " actualizaciones_cerradas=" << llamadas_cerradas;
    }
    if (limite_alcanzado) {
        std::cerr << " lectura_limitada=1";
    }
    std::cerr << '\n';
}

double distancia_prefijo(const SketchCauchy& actual, const SketchCauchy& anterior,
                         std::size_t filas) {
    const auto& valores_actuales = actual.valores();
    const auto& valores_anteriores = anterior.valores();
    if (filas > valores_actuales.size() || filas > valores_anteriores.size()) {
        throw std::invalid_argument("El prefijo solicitado excede el tamaño del sketch");
    }
    std::vector<double> diferencias(filas);
    for (std::size_t indice = 0; indice < filas; ++indice) {
        diferencias[indice] = std::abs(valores_actuales[indice] - valores_anteriores[indice]);
    }
    return mediana(diferencias);
}

struct OpcionesBarrido {
    std::uint64_t semilla = 42;
    std::size_t capacidad = 4096;
};

OpcionesBarrido leer_opciones_barrido(int argc, char** argv) {
    OpcionesBarrido opciones;
    for (int indice = 3; indice < argc; indice += 2) {
        const std::string_view clave = argv[indice];
        if (indice + 1 == argc) {
            throw std::invalid_argument("Falta el valor de " + std::string(clave));
        }
        const std::string_view valor = argv[indice + 1];
        if (clave == "--semilla") {
            opciones.semilla = entero<std::uint64_t>(valor, clave);
        } else if (clave == "--B") {
            opciones.capacidad = entero<std::size_t>(valor, clave);
        } else {
            throw std::invalid_argument("Opción de barrido desconocida: " + std::string(clave));
        }
    }
    return opciones;
}

struct EstadoBarrido {
    explicit EstadoBarrido(std::uint64_t periodo, std::uint64_t semilla, std::size_t capacidad)
        : periodo_us(periodo), actual(512, semilla), anterior(512, semilla), cache(actual, capacidad) {}

    std::uint64_t periodo_us;
    std::uint64_t q = 1;
    std::uint64_t paquetes_actuales = 0;
    std::uint64_t paquetes_anteriores = 0;
    std::uint64_t paquetes_cerrados = 0;
    std::uint64_t comparaciones = 0;
    std::uint64_t llamadas_cerradas = 0;
    SketchCauchy actual;
    SketchCauchy anterior;
    CacheCauchy cache;
    Conteos conteos_actuales;
    Conteos conteos_anteriores;
};

struct OpcionesComparar {
    std::uint64_t periodo_us = 60 * microsegundos_por_segundo;
    std::uint64_t semilla_a = 42;
    std::uint64_t semilla_b = 42;
    std::size_t k = 512;
    std::size_t capacidad = 4096;
};

OpcionesComparar leer_opciones_comparar(int argc, char** argv) {
    OpcionesComparar opciones;
    for (int indice = 4; indice < argc; indice += 2) {
        const std::string_view clave = argv[indice];
        if (indice + 1 == argc) {
            throw std::invalid_argument("Falta el valor de " + std::string(clave));
        }
        const std::string_view valor = argv[indice + 1];
        if (clave == "--T") {
            const auto segundos = entero<std::uint64_t>(valor, clave);
            if (segundos == 0 || segundos > std::numeric_limits<std::uint64_t>::max() /
                                                 microsegundos_por_segundo) {
                throw std::invalid_argument("T fuera del rango permitido en segundos");
            }
            opciones.periodo_us = segundos * microsegundos_por_segundo;
        } else if (clave == "--k") {
            opciones.k = entero<std::size_t>(valor, clave);
            if (opciones.k == 0) throw std::invalid_argument("k debe ser positivo");
        } else if (clave == "--semilla-a") {
            opciones.semilla_a = entero<std::uint64_t>(valor, clave);
        } else if (clave == "--semilla-b") {
            opciones.semilla_b = entero<std::uint64_t>(valor, clave);
        } else if (clave == "--B") {
            opciones.capacidad = entero<std::size_t>(valor, clave);
        } else {
            throw std::invalid_argument("Opción de comparación desconocida: " + std::string(clave));
        }
    }
    return opciones;
}

struct CursorTraza {
    explicit CursorTraza(const std::string& ruta)
        : archivo(ruta, std::ios::binary), lector(archivo) {
        if (!archivo) throw std::runtime_error("No se pudo abrir la traza: " + ruta);
        avanzar();
        if (!siguiente) throw std::runtime_error("La traza está vacía: " + ruta);
        inicio_us = siguiente->ts_us;
    }

    void avanzar() {
        Paquete paquete{};
        if (lector.leer(paquete)) siguiente = paquete;
        else siguiente.reset();
    }

    std::uint64_t indice(std::uint64_t periodo_us) const {
        return indice_intervalo(siguiente->ts_us - inicio_us, periodo_us);
    }

    std::ifstream archivo;
    LectorTraza lector;
    std::optional<Paquete> siguiente;
    std::uint64_t inicio_us = 0;
};

bool leer_intervalo(CursorTraza& cursor, std::uint64_t q, std::uint64_t periodo_us,
                    SketchCauchy& sketch, CacheCauchy& cache, Conteos& conteos,
                    std::uint64_t& paquetes) {
    sketch.reiniciar();
    conteos.clear();
    paquetes = 0;
    while (cursor.siguiente && cursor.indice(periodo_us) <= q) {
        cache.registrar(cursor.siguiente->destino);
        ++conteos[cursor.siguiente->destino];
        ++paquetes;
        cursor.avanzar();
    }
    if (!cursor.siguiente) return false;
    cache.vaciar();
    return true;
}

std::uint64_t acumular_total(const std::string& ruta, SketchCauchy& total, Conteos& conteos,
                            std::uint64_t& duracion_us, std::uint64_t periodo_us,
                            std::size_t filas, std::uint64_t semilla, std::size_t capacidad) {
    std::ifstream archivo(ruta, std::ios::binary);
    if (!archivo) throw std::runtime_error("No se pudo abrir la traza: " + ruta);
    LectorTraza lector(archivo);
    Paquete paquete;
    std::uint64_t cantidad = 0;
    std::uint64_t q = 1;
    SketchCauchy intervalo(filas, semilla);
    CacheCauchy cache(intervalo, capacidad);
    while (lector.leer(paquete)) {
        const auto destino_q = indice_intervalo(paquete.ts_us - lector.primer_ts(), periodo_us);
        if (destino_q != q) {
            cache.vaciar();
            total.sumar(intervalo);
            intervalo.reiniciar();
            q = destino_q;  // Los intervalos vacíos aportan el vector cero.
        }
        cache.registrar(paquete.destino);
        ++conteos[paquete.destino];
        ++cantidad;
    }
    if (cantidad == 0) throw std::runtime_error("La traza está vacía: " + ruta);
    cache.vaciar();
    total.sumar(intervalo);  // Incluir también el último intervalo abierto.
    duracion_us = lector.duracion_us();
    return cantidad;
}

void comparar_dias(const std::string& ruta_a, const std::string& ruta_b,
                   const OpcionesComparar& opciones) {
    CursorTraza cursor_a(ruta_a), cursor_b(ruta_b);
    SketchCauchy sketch_a(opciones.k, opciones.semilla_a), sketch_b(opciones.k, opciones.semilla_b);
    CacheCauchy cache_a(sketch_a, opciones.capacidad), cache_b(sketch_b, opciones.capacidad);
    Conteos conteos_a, conteos_b;
    std::uint64_t n_a = 0, n_b = 0, q = 1, comparaciones = 0;

    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "q,N_a,N_b,abs_diferencia_N,semillas_iguales,L_estimado,L_exacto,r_estimado,r_exacto\n";
    while (true) {
        const bool cerrada_a = leer_intervalo(cursor_a, q, opciones.periodo_us,
                                               sketch_a, cache_a, conteos_a, n_a);
        const bool cerrada_b = leer_intervalo(cursor_b, q, opciones.periodo_us,
                                               sketch_b, cache_b, conteos_b, n_b);
        if (!cerrada_a || !cerrada_b) break;
        const auto exacto = distancia_exacta(conteos_a, conteos_b);
        const auto diferencia_n = n_a >= n_b ? n_a - n_b : n_b - n_a;
        const auto total = static_cast<double>(n_a) + static_cast<double>(n_b);
        const auto estimado = distancia_prefijo(sketch_a, sketch_b, opciones.k);
        std::cout << q << ',' << n_a << ',' << n_b << ',' << diferencia_n << ','
                  << (opciones.semilla_a == opciones.semilla_b ? 1 : 0) << ',' << estimado << ','
                  << exacto << ',';
        if (total > 0) std::cout << estimado / total;
        std::cout << ',';
        if (total > 0) std::cout << static_cast<double>(exacto) / total;
        std::cout << '\n';
        ++comparaciones;
        ++q;
    }

    std::uint64_t duracion_a = 0, duracion_b = 0;
    SketchCauchy total_a(opciones.k, opciones.semilla_a), total_b(opciones.k, opciones.semilla_b);
    Conteos cuentas_total_a, cuentas_total_b;
    const auto paquetes_a = acumular_total(ruta_a, total_a, cuentas_total_a, duracion_a,
        opciones.periodo_us, opciones.k, opciones.semilla_a, opciones.capacidad);
    const auto paquetes_b = acumular_total(ruta_b, total_b, cuentas_total_b, duracion_b,
        opciones.periodo_us, opciones.k, opciones.semilla_b, opciones.capacidad);
    const auto exacto_total = distancia_exacta(cuentas_total_a, cuentas_total_b);
    const auto diferencia_n_total = paquetes_a >= paquetes_b ? paquetes_a - paquetes_b : paquetes_b - paquetes_a;
    const double total_paquetes = static_cast<double>(paquetes_a) + static_cast<double>(paquetes_b);
    const double estimado_total = distancia_prefijo(total_a, total_b, opciones.k);
    std::cerr << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "intervalos_comparados=" << comparaciones << " T_s="
              << opciones.periodo_us / microsegundos_por_segundo << " D_a_s="
              << static_cast<double>(duracion_a) / microsegundos_por_segundo << " D_b_s="
              << static_cast<double>(duracion_b) / microsegundos_por_segundo << '\n'
              << "total_paquetes_a=" << paquetes_a << " total_paquetes_b=" << paquetes_b
              << " abs_diferencia_N=" << diferencia_n_total
              << " semillas_iguales=" << (opciones.semilla_a == opciones.semilla_b ? 1 : 0)
              << " L_estimado=" << estimado_total
              << " L_exacto=" << exacto_total << " r_estimado=";
    if (total_paquetes > 0) std::cerr << estimado_total / total_paquetes;
    std::cerr << " r_exacto=";
    if (total_paquetes > 0) std::cerr << static_cast<double>(exacto_total) / total_paquetes;
    std::cerr << '\n';
}

struct OpcionesTop {
    std::size_t cantidad = 10;
};

OpcionesTop leer_opciones_top(int argc, char** argv) {
    OpcionesTop opciones;
    for (int indice = 4; indice < argc; indice += 2) {
        const std::string_view clave = argv[indice];
        if (indice + 1 == argc) {
            throw std::invalid_argument("Falta el valor de " + std::string(clave));
        }
        if (clave != "--top") {
            throw std::invalid_argument("Opción de ranking desconocida: " + std::string(clave));
        }
        opciones.cantidad = entero<std::size_t>(argv[indice + 1], clave);
        if (opciones.cantidad == 0) throw std::invalid_argument("--top debe ser positivo");
    }
    return opciones;
}

std::uint64_t contar_destinos(const std::string& ruta, Conteos& conteos,
                              std::uint64_t& duracion_us) {
    std::ifstream archivo(ruta, std::ios::binary);
    if (!archivo) throw std::runtime_error("No se pudo abrir la traza: " + ruta);
    LectorTraza lector(archivo);
    Paquete paquete;
    std::uint64_t cantidad = 0;
    while (lector.leer(paquete)) {
        ++conteos[paquete.destino];
        ++cantidad;
    }
    if (cantidad == 0) throw std::runtime_error("La traza está vacía: " + ruta);
    duracion_us = lector.duracion_us();
    return cantidad;
}

struct ContribucionIP {
    std::uint32_t ip;
    std::uint64_t cuenta_a;
    std::uint64_t cuenta_b;
    std::uint64_t diferencia;
};

struct MenorContribucionPrimero {
    bool operator()(const ContribucionIP& a, const ContribucionIP& b) const {
        if (a.diferencia != b.diferencia) return a.diferencia > b.diferencia;
        return a.ip < b.ip;
    }
};

using FrecuenciasFirma = std::unordered_map<std::uint64_t, std::uint64_t>;
using FirmasPorIP = std::unordered_map<std::uint32_t, FrecuenciasFirma>;

std::uint64_t codificar_firma(const Paquete& paquete) {
    return (static_cast<std::uint64_t>(paquete.protocolo) << 32) |
           (static_cast<std::uint64_t>(paquete.puerto_origen) << 16) |
           paquete.puerto_destino;
}

void contar_firmas(const std::string& ruta, const std::unordered_set<std::uint32_t>& ips,
                   FirmasPorIP& firmas) {
    std::ifstream archivo(ruta, std::ios::binary);
    if (!archivo) throw std::runtime_error("No se pudo abrir la traza: " + ruta);
    LectorTraza lector(archivo);
    Paquete paquete;
    while (lector.leer(paquete)) {
        if (ips.find(paquete.destino) != ips.end()) {
            ++firmas[paquete.destino][codificar_firma(paquete)];
        }
    }
}

std::optional<std::pair<std::uint64_t, std::uint64_t>> firma_principal(
    const FirmasPorIP& firmas, std::uint32_t ip) {
    const auto entrada = firmas.find(ip);
    if (entrada == firmas.end() || entrada->second.empty()) return std::nullopt;
    const auto principal = std::max_element(
        entrada->second.begin(), entrada->second.end(),
        [](const auto& a, const auto& b) {
            return a.second < b.second || (a.second == b.second && a.first > b.first);
        });
    return *principal;
}

void imprimir_firma(std::ostream& salida,
                    const std::optional<std::pair<std::uint64_t, std::uint64_t>>& firma,
                    std::uint64_t cuenta_ip) {
    if (!firma) {
        salida << ",,,,,";
        return;
    }
    const auto codigo = firma->first;
    const auto protocolo = (codigo >> 32) & 0xFF;
    const auto puerto_origen = (codigo >> 16) & 0xFFFF;
    const auto puerto_destino = codigo & 0xFFFF;
    salida << ',' << protocolo << ',' << puerto_origen << ',' << puerto_destino << ','
           << firma->second << ',' << static_cast<double>(firma->second) / cuenta_ip;
}

void top_destinos(const std::string& ruta_a, const std::string& ruta_b,
                  const OpcionesTop& opciones) {
    Conteos cuentas_a, cuentas_b;
    std::uint64_t duracion_a = 0, duracion_b = 0;
    const auto paquetes_a = contar_destinos(ruta_a, cuentas_a, duracion_a);
    const auto paquetes_b = contar_destinos(ruta_b, cuentas_b, duracion_b);
    const auto distancia = distancia_exacta(cuentas_a, cuentas_b);
    const auto diferencia_paquetes = paquetes_a >= paquetes_b ? paquetes_a - paquetes_b
                                                               : paquetes_b - paquetes_a;

    std::priority_queue<ContribucionIP, std::vector<ContribucionIP>, MenorContribucionPrimero> mejores;
    const auto considerar = [&](std::uint32_t ip, std::uint64_t cuenta_a, std::uint64_t cuenta_b) {
        const auto diferencia = cuenta_a >= cuenta_b ? cuenta_a - cuenta_b : cuenta_b - cuenta_a;
        if (diferencia == 0) return;
        const ContribucionIP actual{ip, cuenta_a, cuenta_b, diferencia};
        if (mejores.size() < opciones.cantidad) {
            mejores.push(actual);
        } else if (actual.diferencia > mejores.top().diferencia ||
                   (actual.diferencia == mejores.top().diferencia && actual.ip < mejores.top().ip)) {
            mejores.pop();
            mejores.push(actual);
        }
    };
    for (const auto& [ip, cuenta_a] : cuentas_a) {
        const auto encontrado = cuentas_b.find(ip);
        considerar(ip, cuenta_a, encontrado == cuentas_b.end() ? 0 : encontrado->second);
    }
    for (const auto& [ip, cuenta_b] : cuentas_b) {
        if (cuentas_a.find(ip) == cuentas_a.end()) considerar(ip, 0, cuenta_b);
    }
    std::vector<ContribucionIP> ranking;
    while (!mejores.empty()) {
        ranking.push_back(mejores.top());
        mejores.pop();
    }
    std::sort(ranking.begin(), ranking.end(), [](const auto& a, const auto& b) {
        if (a.diferencia != b.diferencia) return a.diferencia > b.diferencia;
        return a.ip < b.ip;
    });

    std::unordered_set<std::uint32_t> ips;
    for (const auto& fila : ranking) ips.insert(fila.ip);
    FirmasPorIP firmas_a, firmas_b;
    contar_firmas(ruta_a, ips, firmas_a);
    contar_firmas(ruta_b, ips, firmas_b);

    std::cerr << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "paquetes_a=" << paquetes_a << " paquetes_b=" << paquetes_b
              << " D_a_s=" << static_cast<double>(duracion_a) / microsegundos_por_segundo
              << " D_b_s=" << static_cast<double>(duracion_b) / microsegundos_por_segundo
              << " L_exacto=" << distancia << " abs_diferencia_N=" << diferencia_paquetes << '\n';
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "rank,destino,N_a,N_b,contribucion,protocolo_a,puerto_origen_a,puerto_destino_a,"
                 "paquetes_firma_a,fraccion_firma_a,protocolo_b,puerto_origen_b,puerto_destino_b,"
                 "paquetes_firma_b,fraccion_firma_b\n";
    for (std::size_t indice = 0; indice < ranking.size(); ++indice) {
        const auto& fila = ranking[indice];
        std::cout << indice + 1 << ',' << ipv4(fila.ip) << ',' << fila.cuenta_a << ','
                  << fila.cuenta_b << ',' << fila.diferencia;
        imprimir_firma(std::cout, firma_principal(firmas_a, fila.ip), fila.cuenta_a);
        imprimir_firma(std::cout, firma_principal(firmas_b, fila.ip), fila.cuenta_b);
        std::cout << '\n';
    }
}

void barrido(LectorTraza& traza, const OpcionesBarrido& opciones) {
    constexpr std::uint64_t us = microsegundos_por_segundo;
    std::array<EstadoBarrido, 4> estados{
        EstadoBarrido(10 * us, opciones.semilla, opciones.capacidad),
        EstadoBarrido(30 * us, opciones.semilla, opciones.capacidad),
        EstadoBarrido(60 * us, opciones.semilla, opciones.capacidad),
        EstadoBarrido(120 * us, opciones.semilla, opciones.capacidad),
    };

    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10)
              << "T,semilla,q,N_actual,N_anterior,L_estimado_32,L_estimado_128,L_estimado_512,"
                 "L_exacto,ips_hash_actual,ips_hash_anterior,buckets_hash_actual,"
                 "buckets_hash_anterior,memoria_hash_estimada_bytes,r_estimado_32,"
                 "r_estimado_128,r_estimado_512,r_exacto\n";
    Paquete paquete;
    while (traza.leer(paquete)) {
        const auto transcurrido_us = paquete.ts_us - traza.primer_ts();
        for (auto& estado : estados) {
            const auto destino_q = indice_intervalo(transcurrido_us, estado.periodo_us);
            while (estado.q < destino_q) {
                estado.paquetes_cerrados += estado.paquetes_actuales;
                estado.cache.vaciar();
                estado.llamadas_cerradas = estado.cache.llamadas();
                if (estado.q >= 2) {
                    const auto exacto = distancia_exacta(estado.conteos_actuales,
                                                         estado.conteos_anteriores);
                    const double total = static_cast<double>(estado.paquetes_actuales) +
                                         static_cast<double>(estado.paquetes_anteriores);
                    const auto entradas_hash = estado.conteos_actuales.size() +
                                               estado.conteos_anteriores.size();
                    const auto bytes_nodos = entradas_hash *
                        (sizeof(std::pair<const std::uint32_t, std::uint64_t>) + sizeof(void*));
                    const auto bytes_buckets = (estado.conteos_actuales.bucket_count() +
                                                estado.conteos_anteriores.bucket_count()) * sizeof(void*);
                    const double estimado32 = distancia_prefijo(estado.actual, estado.anterior, 32);
                    const double estimado128 = distancia_prefijo(estado.actual, estado.anterior, 128);
                    const double estimado512 = estado.actual.distancia(estado.anterior);
                    std::cout << estado.periodo_us / us << ',' << opciones.semilla << ',' << estado.q
                              << ',' << estado.paquetes_actuales << ',' << estado.paquetes_anteriores << ','
                              << estimado32 << ',' << estimado128 << ',' << estimado512 << ',' << exacto
                              << ',' << estado.conteos_actuales.size() << ','
                              << estado.conteos_anteriores.size() << ','
                              << estado.conteos_actuales.bucket_count() << ','
                              << estado.conteos_anteriores.bucket_count() << ','
                              << bytes_nodos + bytes_buckets << ',';
                    if (total > 0) std::cout << estimado32 / total;
                    std::cout << ',';
                    if (total > 0) std::cout << estimado128 / total;
                    std::cout << ',';
                    if (total > 0) std::cout << estimado512 / total;
                    std::cout << ',';
                    if (total > 0) std::cout << static_cast<double>(exacto) / total;
                    std::cout << '\n';
                    ++estado.comparaciones;
                }
                std::swap(estado.actual, estado.anterior);
                estado.actual.reiniciar();
                estado.conteos_actuales.swap(estado.conteos_anteriores);
                estado.conteos_actuales.clear();
                estado.paquetes_anteriores = estado.paquetes_actuales;
                estado.paquetes_actuales = 0;
                ++estado.q;
            }
            estado.cache.registrar(paquete.destino);
            ++estado.conteos_actuales[paquete.destino];
            ++estado.paquetes_actuales;
        }
    }
    if (traza.paquetes() == 0) {
        throw std::runtime_error("La traza está vacía");
    }
    std::cerr << "paquetes_leidos=" << traza.paquetes()
              << " duracion_observada_us=" << traza.duracion_us() << '\n';
    for (const auto& estado : estados) {
        std::cerr << "T=" << estado.periodo_us / us << " comparaciones=" << estado.comparaciones
                  << " paquetes_cerrados=" << estado.paquetes_cerrados
                  << " actualizaciones=" << estado.llamadas_cerradas;
        if (estado.paquetes_cerrados != 0) {
            std::cerr << " fraccion_actualizaciones="
                      << static_cast<double>(estado.llamadas_cerradas) / estado.paquetes_cerrados;
        }
        std::cerr << '\n';
    }
}

void uso(std::ostream& salida) {
    salida << "Uso:\n"
           << "  mgvd inspeccionar TRAZA\n"
           << "  mgvd consecutivos TRAZA [--T 10] [--k 128] [--semilla 42] [--B 4096]\n"
           << "                  [--modo sketch|exacto|ambos] [--max-comparaciones 0]\n"
           << "  mgvd barrido TRAZA [--semilla 42] [--B 4096]\n"
           << "                  Procesa T=10,30,60,120 y k=32,128,512 en una pasada.\n"
           << "  mgvd comparar TRAZA_A TRAZA_B [--T 60] [--k 512] [--semilla-a 42]\n"
           << "                 [--semilla-b 42] [--B 4096]\n"
           << "  mgvd top-destinos TRAZA_A TRAZA_B [--top 10]\n"
           << "TRAZA puede ser - para leer de stdin. B=0 actualiza por paquete.\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        uso(std::cout);
        return 0;
    }
    if (argc < 3) {
        uso(std::cerr);
        return 2;
    }

    try {
        const std::string_view comando = argv[1];
        if (comando == "comparar") {
            if (argc < 4) {
                uso(std::cerr);
                return 2;
            }
            comparar_dias(argv[2], argv[3], leer_opciones_comparar(argc, argv));
            if (!std::cout.flush()) throw std::runtime_error("Error al escribir la salida");
            return 0;
        }
        if (comando == "top-destinos") {
            if (argc < 4) {
                uso(std::cerr);
                return 2;
            }
            top_destinos(argv[2], argv[3], leer_opciones_top(argc, argv));
            if (!std::cout.flush()) throw std::runtime_error("Error al escribir la salida");
            return 0;
        }
        std::ifstream archivo;
        if (std::string_view(argv[2]) != "-") {
            archivo.open(argv[2], std::ios::binary);
            if (!archivo) {
                throw std::runtime_error("No se pudo abrir la traza: " + std::string(argv[2]));
            }
        }
        LectorTraza traza(archivo.is_open() ? archivo : std::cin);
        if (comando == "inspeccionar" && argc == 3) {
            inspeccionar(traza);
        } else if (comando == "consecutivos") {
            consecutivos(traza, leer_opciones(argc, argv));
        } else if (comando == "barrido") {
            barrido(traza, leer_opciones_barrido(argc, argv));
        } else {
            uso(std::cerr);
            return 2;
        }
        if (!std::cout.flush()) {
            throw std::runtime_error("Error al escribir la salida");
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
