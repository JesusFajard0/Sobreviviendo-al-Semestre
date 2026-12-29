#include "systems/Ranking.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
    constexpr const char* CABECERA = "SobreviviendoAlSemestre-ranking 1";

    // Los textos del archivo no pueden llevar "|" ni saltos de linea.
    std::string sinSeparadores(std::string s)
    {
        for (char& c : s)
            if (c == '|' || c == '\n' || c == '\r')
                c = ' ';
        return s;
    }

    bool aEntero(const std::string& s, int& destino)
    {
        try
        {
            std::size_t usados = 0;
            const int v = std::stoi(s, &usados);
            if (usados != s.size())
                return false;
            destino = v;
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool leerLinea(const std::string& linea, EntradaRanking& e)
    {
        std::vector<std::string> campos;
        std::string campo;
        std::istringstream ss(linea);
        while (std::getline(ss, campo, '|'))
            campos.push_back(campo);

        if (campos.size() != 8)
            return false;

        EntradaRanking nueva;
        nueva.nombre      = campos[0];
        nueva.idFinal     = campos[1];
        nueva.nombreFinal = campos[2];

        if (nueva.nombre.empty() ||
            !aEntero(campos[3], nueva.promedio) || !aEntero(campos[4], nueva.aprobadas) ||
            !aEntero(campos[5], nueva.saludMental) || !aEntero(campos[6], nueva.fiestas) ||
            !aEntero(campos[7], nueva.nochesSinDormir))
        {
            return false;
        }

        if (nueva.promedio < 0 || nueva.promedio > 20 || nueva.aprobadas < 0 ||
            nueva.aprobadas > 3 || nueva.saludMental < 0 || nueva.saludMental > 100 ||
            nueva.fiestas < 0 || nueva.nochesSinDormir < 0)
        {
            return false;
        }

        e = nueva;
        return true;
    }

    bool escribirTodo(const std::vector<EntradaRanking>& lista, const std::string& ruta)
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

            out << CABECERA << '\n';
            for (const EntradaRanking& e : lista)
            {
                out << sinSeparadores(e.nombre) << '|' << sinSeparadores(e.idFinal) << '|'
                    << sinSeparadores(e.nombreFinal) << '|' << e.promedio << '|' << e.aprobadas
                    << '|' << e.saludMental << '|' << e.fiestas << '|' << e.nochesSinDormir << '\n';
            }

            out.flush();
            if (!out)
                return false;
        }

        std::filesystem::rename(temporal, destino, ec);
        if (ec)
        {
            std::filesystem::remove(temporal, ec);
            return false;
        }
        return true;
    }
}

namespace Ranking
{

bool caracterValido(char32_t c)
{
    return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') ||
           (c >= U'0' && c <= U'9') || c == U' ' || c == U'-' || c == U'_';
}

std::string limpiarNombre(const std::string& nombre)
{
    std::string limpio;
    for (const char c : nombre)
    {
        if (caracterValido(static_cast<unsigned char>(c)))
            limpio += c;
    }

    // Recorta espacios de los extremos.
    const auto inicio = limpio.find_first_not_of(' ');
    if (inicio == std::string::npos)
        return "Jugador";
    limpio = limpio.substr(inicio, limpio.find_last_not_of(' ') - inicio + 1);

    if (static_cast<int>(limpio.size()) > MAX_NOMBRE)
        limpio.resize(MAX_NOMBRE);

    // Al cortar pudo quedar un espacio al final.
    const auto fin = limpio.find_last_not_of(' ');
    limpio = limpio.substr(0, fin + 1);

    return limpio.empty() ? "Jugador" : limpio;
}

bool mejorQue(const EntradaRanking& a, const EntradaRanking& b)
{
    if (a.promedio != b.promedio)
        return a.promedio > b.promedio;
    return a.saludMental > b.saludMental;
}

EntradaRanking desdeResumen(const std::string& nombre, const ResumenSemestre& r)
{
    EntradaRanking e;
    e.nombre          = limpiarNombre(nombre);
    e.idFinal         = r.idFinal;
    e.nombreFinal     = r.nombreFinal;
    e.promedio        = std::clamp(r.promedio, 0, 20);
    e.aprobadas       = std::clamp(r.aprobadas, 0, 3);
    e.saludMental     = std::clamp(static_cast<int>(r.saludMental + 0.5f), 0, 100);
    e.fiestas         = std::max(r.fiestas, 0);
    e.nochesSinDormir = std::max(r.nochesSinDormir, 0);
    return e;
}

std::vector<EntradaRanking> cargar(const std::string& ruta)
{
    std::vector<EntradaRanking> lista;

    std::ifstream in(ruta);
    if (!in)
        return lista;

    std::string linea;
    if (!std::getline(in, linea) || linea != CABECERA)
        return lista;

    while (std::getline(in, linea))
    {
        EntradaRanking e;
        if (leerLinea(linea, e))
            lista.push_back(e);
    }

    // El archivo ya se guarda ordenado; se reordena por si lo editaron.
    std::stable_sort(lista.begin(), lista.end(), mejorQue);
    if (static_cast<int>(lista.size()) > MAXIMO)
        lista.resize(MAXIMO);
    return lista;
}

int agregar(const EntradaRanking& entrada, const std::string& ruta)
{
    std::vector<EntradaRanking> lista = cargar(ruta);

    EntradaRanking nueva = entrada;
    nueva.nombre = limpiarNombre(entrada.nombre);

    // Se inserta despues de los que empatan con ella (los antiguos van primero).
    auto it = std::find_if(lista.begin(), lista.end(),
                           [&nueva](const EntradaRanking& e) { return mejorQue(nueva, e); });
    const int posicion = static_cast<int>(it - lista.begin());
    lista.insert(it, nueva);

    if (static_cast<int>(lista.size()) > MAXIMO)
        lista.resize(MAXIMO);

    if (!escribirTodo(lista, ruta))
        return -1;

    return (posicion < MAXIMO) ? posicion : -1;
}

}   // namespace Ranking
