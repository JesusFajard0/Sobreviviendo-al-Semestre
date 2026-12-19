#include "systems/Guardado.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>

namespace
{
    constexpr const char* CABECERA = "SobreviviendoAlSemestre-guardado 1";

    // Lee los N valores de una linea "clave v1 v2 ...".
    template <typename T, std::size_t N>
    bool leerArreglo(const std::map<std::string, std::vector<std::string>>& campos,
                     const std::string& clave, std::array<T, N>& destino)
    {
        const auto it = campos.find(clave);
        if (it == campos.end() || it->second.size() != N)
            return false;

        for (std::size_t i = 0; i < N; ++i)
        {
            std::istringstream ss(it->second[i]);
            T valor{};
            if (!(ss >> valor) || !ss.eof())
                return false;
            destino[i] = valor;
        }
        return true;
    }

    bool enRango(int v, int minimo, int maximo) { return v >= minimo && v <= maximo; }
}

namespace Guardado
{

DatosGuardado capturar(const Estadisticas& est, const Notas& notas, const Tiempo& tiempo,
                       const Asistencia& asistencia, const Colapso& colapso,
                       const Historial& historial, const FinDeSemana& finDeSemana,
                       const std::string& escena)
{
    static_assert(DatosGuardado::N_STATS == static_cast<int>(Stat::Cantidad),
                  "DatosGuardado::N_STATS no coincide con Stat::Cantidad");
    static_assert(DatosGuardado::N_MATERIAS == static_cast<int>(Materia::Cantidad),
                  "DatosGuardado::N_MATERIAS no coincide con Materia::Cantidad");

    DatosGuardado d;

    for (int i = 0; i < DatosGuardado::N_STATS; ++i)
        d.stats[i] = est.obtener(static_cast<Stat>(i));

    for (int i = 0; i < DatosGuardado::N_MATERIAS; ++i)
    {
        const Materia m = static_cast<Materia>(i);
        d.conocimientos[i] = est.conocimiento(m);
        d.estadoExamen[i]  = static_cast<int>(notas.estado(m));
        d.notas[i]         = notas.nota(m);
        d.asistencias[i]   = asistencia.asistencias(m);
        d.faltas[i]        = asistencia.faltas(m);
    }

    d.semana        = tiempo.semana();
    d.dia           = static_cast<int>(tiempo.dia());
    d.bloque        = static_cast<int>(tiempo.bloque());
    d.enFinDeSemana = tiempo.enFinDeSemana();
    d.terminado     = tiempo.semestreTerminado();

    d.durmioEstaNoche = colapso.durmioEstaNoche();
    d.nochesSinDormir = colapso.nochesSinDormir();
    d.nochesTotal     = colapso.nochesSinDormirTotal();

    d.fiestas = historial.fiestas();
    d.platos  = historial.platos();

    d.ordenCasa    = finDeSemana.ordenCasa();
    d.lavoHoy      = finDeSemana.lavoHoy();
    d.fueDiscoteca = finDeSemana.fueDiscoteca();

    d.escena = escena;
    return d;
}

void aplicar(const DatosGuardado& d, Estadisticas& est, Notas& notas, Tiempo& tiempo,
             Asistencia& asistencia, Colapso& colapso, Historial& historial,
             FinDeSemana& finDeSemana)
{
    for (int i = 0; i < DatosGuardado::N_STATS; ++i)
        est.establecer(static_cast<Stat>(i), d.stats[i]);

    for (int i = 0; i < DatosGuardado::N_MATERIAS; ++i)
    {
        const Materia m = static_cast<Materia>(i);

        // Estadisticas solo permite sumar al conocimiento: se suma la diferencia.
        est.modificarConocimiento(m, d.conocimientos[i] - est.conocimiento(m));

        notas.restaurar(m, static_cast<EstadoExamen>(d.estadoExamen[i]), d.notas[i]);
        asistencia.restaurar(m, d.asistencias[i], d.faltas[i]);
    }

    tiempo.restaurar(d.semana, static_cast<Dia>(d.dia), static_cast<Bloque>(d.bloque),
                     d.enFinDeSemana, d.terminado);
    colapso.restaurar(d.durmioEstaNoche, d.nochesSinDormir, d.nochesTotal);
    historial.restaurar(d.fiestas, d.platos);
    finDeSemana.restaurar(d.ordenCasa, d.lavoHoy, d.fueDiscoteca);
}

bool existe(const std::string& ruta)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(ruta, ec);
}

bool escribir(const DatosGuardado& d, const std::string& ruta)
{
    const std::filesystem::path destino(ruta);
    std::error_code ec;

    if (destino.has_parent_path())
        std::filesystem::create_directories(destino.parent_path(), ec);

    const std::string temporal = ruta + ".tmp";

    {
        std::ofstream out(temporal, std::ios::trunc);
        if (!out)
            return false;

        auto linea = [&out](const char* clave, const auto& valores)
        {
            out << clave;
            for (const auto& v : valores)
                out << ' ' << v;
            out << '\n';
        };

        out << CABECERA << '\n';
        linea("stats", d.stats);
        linea("conocimientos", d.conocimientos);
        linea("estadoExamen", d.estadoExamen);
        linea("notas", d.notas);
        linea("tiempo", std::array<int, 5>{ d.semana, d.dia, d.bloque,
                                            d.enFinDeSemana ? 1 : 0, d.terminado ? 1 : 0 });
        linea("asistencias", d.asistencias);
        linea("faltas", d.faltas);
        linea("colapso", std::array<int, 3>{ d.durmioEstaNoche ? 1 : 0,
                                             d.nochesSinDormir, d.nochesTotal });
        linea("historial", std::array<int, 2>{ d.fiestas, d.platos });
        out << "usos";
        for (const auto& u : d.usos)
            out << ' ' << u.first << ' ' << u.second;
        out << '\n';
        out << "casa " << d.ordenCasa << ' ' << (d.lavoHoy ? 1 : 0) << ' '
            << (d.fueDiscoteca ? 1 : 0) << '\n';
        out << "escena " << d.escena << '\n';
        out << "fin\n";

        out.flush();
        if (!out)
            return false;
    }

    std::error_code remEc;
    std::filesystem::rename(temporal, destino, ec);
    if (ec)
    {
        // En Windows/MinGW, rename puede fallar si el destino ya existe.
        std::filesystem::remove(destino, remEc);
        std::filesystem::rename(temporal, destino, ec);
        if (ec)
        {
            std::filesystem::remove(temporal, remEc);
            return false;
        }
    }
    return true;
}

bool leer(DatosGuardado& d, const std::string& ruta)
{
    std::ifstream in(ruta);
    if (!in)
        return false;

    std::string linea;
    if (!std::getline(in, linea) || linea != CABECERA)
        return false;

    std::map<std::string, std::vector<std::string>> campos;
    bool terminoBien = false;

    while (std::getline(in, linea))
    {
        std::istringstream ss(linea);
        std::string clave;
        if (!(ss >> clave))
            continue;

        if (clave == "fin")
        {
            terminoBien = true;
            break;
        }

        std::vector<std::string> valores;
        std::string v;
        while (ss >> v)
            valores.push_back(v);
        campos[clave] = valores;
    }

    // Sin la linea final el archivo se corto a medias.
    if (!terminoBien)
        return false;

    DatosGuardado nuevo;
    std::array<int, 5> tiempo{};
    std::array<int, 3> colapso{};
    std::array<int, 2> historial{};

    if (!leerArreglo(campos, "stats", nuevo.stats) ||
        !leerArreglo(campos, "conocimientos", nuevo.conocimientos) ||
        !leerArreglo(campos, "estadoExamen", nuevo.estadoExamen) ||
        !leerArreglo(campos, "notas", nuevo.notas) ||
        !leerArreglo(campos, "tiempo", tiempo) ||
        !leerArreglo(campos, "asistencias", nuevo.asistencias) ||
        !leerArreglo(campos, "faltas", nuevo.faltas) ||
        !leerArreglo(campos, "colapso", colapso) ||
        !leerArreglo(campos, "historial", historial))
    {
        return false;
    }

    // "casa" tiene un float y dos enteros: se lee a mano.
    {
        const auto it = campos.find("casa");
        if (it == campos.end() || it->second.size() != 3)
            return false;
        try
        {
            nuevo.ordenCasa    = std::stof(it->second[0]);
            nuevo.lavoHoy      = std::stoi(it->second[1]) != 0;
            nuevo.fueDiscoteca = std::stoi(it->second[2]) != 0;
        }
        catch (...)
        {
            return false;
        }
    }

    {
        const auto it = campos.find("escena");
        if (it == campos.end() || it->second.size() != 1 || it->second[0].empty())
            return false;
        nuevo.escena = it->second[0];
    }

    nuevo.semana = tiempo[0];
    nuevo.dia    = tiempo[1];
    nuevo.bloque = tiempo[2];
    nuevo.enFinDeSemana = tiempo[3] != 0;
    nuevo.terminado     = tiempo[4] != 0;
    nuevo.durmioEstaNoche = colapso[0] != 0;
    nuevo.nochesSinDormir = colapso[1];
    nuevo.nochesTotal     = colapso[2];
    nuevo.fiestas = historial[0];
    nuevo.platos  = historial[1];

    // Valores fuera de rango = archivo danado o editado a mano.
    if (!enRango(nuevo.semana, 1, 8) || !enRango(nuevo.dia, 0, 4) || !enRango(nuevo.bloque, 0, 3))
        return false;
    for (int i = 0; i < DatosGuardado::N_MATERIAS; ++i)
    {
        if (!enRango(nuevo.estadoExamen[i], 0, 2) || !enRango(nuevo.notas[i], 0, 20) ||
            nuevo.asistencias[i] < 0 || nuevo.faltas[i] < 0)
            return false;
    }
    if (nuevo.nochesSinDormir < 0 || nuevo.nochesTotal < 0 || nuevo.fiestas < 0 || nuevo.platos < 0)
        return false;

    {
        const auto it = campos.find("usos");
        if (it != campos.end())
        {
            if (it->second.size() % 2 != 0)
                return false;
            try
            {
                for (std::size_t i = 0; i < it->second.size(); i += 2)
                {
                    const int n = std::stoi(it->second[i + 1]);
                    if (n < 0)
                        return false;
                    nuevo.usos.emplace_back(it->second[i], n);
                }
            }
            catch (...)
            {
                return false;
            }
        }
    }

    d = nuevo;
    return true;
}

void borrar(const std::string& ruta)
{
    std::error_code ec;
    std::filesystem::remove(ruta, ec);
}

}