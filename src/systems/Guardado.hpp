#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "systems/Asistencia.hpp"
#include "systems/Colapso.hpp"
#include "systems/Estadisticas.hpp"
#include "systems/FinDeSemana.hpp"
#include "systems/Historial.hpp"
#include "systems/Notas.hpp"
#include "systems/Tiempo.hpp"

// S3-9: guardado de partida. Un solo espacio: saves/partida.txt (junto al
// ejecutable). Es un archivo de texto con una linea por dato.
//
// Este modulo solo lee y escribe una lista plana de numeros; no conoce las
// clases del juego. EstadoExploracion llena DatosGuardado al guardar y lo
// aplica a los sistemas al cargar.

struct DatosGuardado
{
    static constexpr int N_STATS    = 5;   // Stat::Cantidad
    static constexpr int N_MATERIAS = 3;   // Materia::Cantidad

    // Estadisticas (en el orden del enum Stat) y conocimiento por materia.
    std::array<float, N_STATS>    stats{};
    std::array<float, N_MATERIAS> conocimientos{};

    // Notas: estado del examen (0 pendiente, 1 presentado, 2 no presento).
    std::array<int, N_MATERIAS> estadoExamen{};
    std::array<int, N_MATERIAS> notas{};

    // Tiempo.
    int  semana = 1;          // 1 a 8
    int  dia    = 0;          // 0 a 4 (lunes a viernes)
    int  bloque = 0;          // 0 a 3 (manana a madrugada)
    bool enFinDeSemana = false;
    bool terminado     = false;

    // Asistencia, colapso e historial.
    std::array<int, N_MATERIAS> asistencias{};
    std::array<int, N_MATERIAS> faltas{};
    bool durmioEstaNoche = false;
    int  nochesSinDormir = 0;
    int  nochesTotal     = 0;
    int  fiestas = 0;
    int  platos  = 0;
    std::vector<std::pair<std::string, int>> usos;   // actividades hechas hoy

    // Orden de la casa y fin de semana.
    float ordenCasa     = 80.f;
    bool  lavoHoy       = false;
    bool  fueDiscoteca  = false;

    // Escena donde estaba el jugador.
    std::string escena = "apartamento";
};

namespace Guardado
{
    // Copia el estado de los sistemas a DatosGuardado.
    DatosGuardado capturar(const Estadisticas& est, const Notas& notas, const Tiempo& tiempo,
                           const Asistencia& asistencia, const Colapso& colapso,
                           const Historial& historial, const FinDeSemana& finDeSemana,
                           const std::string& escena);

    // Pone el estado guardado en los sistemas (el contrario de capturar).
    void aplicar(const DatosGuardado& datos, Estadisticas& est, Notas& notas, Tiempo& tiempo,
                 Asistencia& asistencia, Colapso& colapso, Historial& historial,
                 FinDeSemana& finDeSemana);

    inline constexpr const char* RUTA = "saves/partida.txt";

    bool existe(const std::string& ruta = RUTA);

    // Crea la carpeta si hace falta y escribe a un archivo temporal que luego
    // reemplaza al anterior: si algo falla no se pierde el guardado viejo.
    bool escribir(const DatosGuardado& datos, const std::string& ruta = RUTA);

    // Devuelve false si el archivo no existe, esta incompleto o tiene valores
    // fuera de rango (en ese caso "datos" no se debe usar).
    bool leer(DatosGuardado& datos, const std::string& ruta = RUTA);

    void borrar(const std::string& ruta = RUTA);
}