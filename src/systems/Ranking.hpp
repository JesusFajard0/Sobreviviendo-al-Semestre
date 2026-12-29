#pragma once

#include <string>
#include <vector>

#include "systems/Finales.hpp"

// S3-10: ranking local de partidas terminadas (las 10 mejores).
// Se guarda en saves/ranking.txt, una linea por partida.
// Orden: promedio (mayor primero); si empatan, salud mental; si vuelven a
// empatar queda primero la partida mas antigua.

struct EntradaRanking
{
    std::string nombre;          // solo letras, numeros, espacio, "-" y "_"
    std::string idFinal;
    std::string nombreFinal;     // para mostrarlo en pantalla
    int promedio        = 0;     // sobre 20
    int aprobadas       = 0;
    int saludMental     = 0;     // 0 a 100
    int fiestas         = 0;
    int nochesSinDormir = 0;
};

namespace Ranking
{
    inline constexpr int MAXIMO = 10;
    inline constexpr int MAX_NOMBRE = 12;
    inline constexpr const char* RUTA = "saves/ranking.txt";

    // Deja solo caracteres simples (sin acentos), recorta espacios y limita el
    // largo. Si no queda nada devuelve "Jugador".
    std::string limpiarNombre(const std::string& nombre);

    // true si el caracter se puede escribir en el nombre.
    bool caracterValido(char32_t c);

    // true si "a" va antes que "b" en el ranking.
    bool mejorQue(const EntradaRanking& a, const EntradaRanking& b);

    EntradaRanking desdeResumen(const std::string& nombre, const ResumenSemestre& resumen);

    // Lee el archivo ya ordenado. Si no existe o esta danado devuelve lista
    // vacia; las lineas malas se ignoran.
    std::vector<EntradaRanking> cargar(const std::string& ruta = RUTA);

    // Agrega la partida, ordena, deja solo las 10 mejores y guarda. Devuelve
    // la posicion (0 = primera) que le toco, o -1 si no entro al top 10 o no se
    // pudo guardar.
    int agregar(const EntradaRanking& entrada, const std::string& ruta = RUTA);
}
