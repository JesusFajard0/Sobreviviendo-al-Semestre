#include "ui/AvisoEstadisticas.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "core/CompatSFML.hpp"

namespace
{
    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA  = 360.f;

    // El texto se crea al doble de tamano y se reduce a la mitad (nitidez).
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float    K            = 1.f / static_cast<float>(ESCALA_TEXTO);

    constexpr float RELLENO     = 8.f;
    constexpr float ALTO_TITULO = 16.f;
    constexpr float ALTO_LINEA  = 15.f;
    constexpr float ESPACIO_ARR = 13.f;   // lugar de la flecha antes del nombre
    constexpr float SEPARACION  = 14.f;   // entre nombre y valor
    constexpr float ANCHO_MIN   = 96.f;
    constexpr float DISTANCIA   = 8.f;    // aviso <-> personaje

    const sf::Color COLOR_FONDO(20, 22, 40);
    const sf::Color COLOR_BORDE(140, 165, 255);
    const sf::Color COLOR_LINEA(52, 56, 92);
    const sf::Color COLOR_BUENO(110, 230, 140);
    const sf::Color COLOR_MALO(245, 105, 105);
    const sf::Color COLOR_NEUTRO(215, 218, 235);

    sf::Color conAlfa(sf::Color c, float k)
    {
        c.a = static_cast<std::uint8_t>(static_cast<float>(c.a) * std::clamp(k, 0.f, 1.f));
        return c;
    }

    sf::Text hacerTexto(const sf::Font& fuente, const std::string& s,
                        unsigned tamano, const sf::Color& color)
    {
        sf::Text t = crearTexto(fuente, s, tamano * ESCALA_TEXTO);
        t.setScale(sf::Vector2f(K, K));
        t.setFillColor(color);
        return t;
    }

    float anchoReal(const sf::Text& t)
    {
        return tamanoRect(t.getLocalBounds()).x * K;
    }

    void colocarCentradoV(sf::Text& t, float x, float y, float alto)
    {
        const sf::FloatRect lb = t.getLocalBounds();
        const sf::Vector2f p = posicionRect(lb);
        const sf::Vector2f s = tamanoRect(lb);
        t.setPosition(sf::Vector2f(x - p.x * K,
                                   y + (alto - s.y * K) / 2.f - p.y * K));
    }
}

void AvisoEstadisticas::mostrar(const std::string& titulo, std::vector<Linea> lineas, bool fijado)
{
    titulo_  = titulo;
    lineas_  = std::move(lineas);
    tiempo_  = 0.f;
    fijado_  = fijado;
    activo_  = true;
}

void AvisoEstadisticas::actualizar(float dt)
{
    if (!activo_)
        return;

    tiempo_ += dt;

    if (fijado_)
    {
        // Completa la entrada y queda visible hasta que se limpie manualmente.
        if (tiempo_ > DURACION - SALIDA)
            tiempo_ = DURACION - SALIDA;
        return;
    }

    if (tiempo_ >= DURACION)
        activo_ = false;
}

void AvisoEstadisticas::dibujar(sf::RenderWindow& ventana, const sf::Font& fuente,
                                sf::Vector2f cabeza, sf::Vector2f pies) const
{
    if (!activo_)
        return;

    // Opacidad: sube al aparecer y baja al final.
    const float entrada = std::min(1.f, tiempo_ / ENTRADA);
    const float salida  = std::min(1.f, (DURACION - tiempo_) / SALIDA);
    const float alfa    = std::max(0.f, std::min(entrada, salida));

    // Entra desde un poco mas abajo y luego sube despacio.
    const float suave   = 1.f - (1.f - entrada) * (1.f - entrada);
    const float desvio  = (1.f - suave) * 6.f - tiempo_ * 3.f;

    // --- Medidas ---
    sf::Text titulo = hacerTexto(fuente, titulo_, 12, conAlfa(sf::Color::White, alfa));
    float anchoNecesario = anchoReal(titulo);

    struct Fila { sf::Text nombre; sf::Text valor; const Linea* datos; };
    std::vector<Fila> filas;
    filas.reserve(lineas_.size());

    for (const Linea& l : lineas_)
    {
        const sf::Color color = !l.conFlecha ? COLOR_NEUTRO
                              : (l.bueno ? COLOR_BUENO : COLOR_MALO);

        Fila f{hacerTexto(fuente, l.nombre, 11, conAlfa(COLOR_NEUTRO, alfa)),
               hacerTexto(fuente, l.valor, 11, conAlfa(color, alfa)),
               &l};

        anchoNecesario = std::max(anchoNecesario,
            ESPACIO_ARR + anchoReal(f.nombre) + SEPARACION + anchoReal(f.valor));
        filas.push_back(std::move(f));
    }

    const float ancho = std::max(ANCHO_MIN, anchoNecesario + 2.f * RELLENO);
    const float alto  = RELLENO + ALTO_TITULO +
                        (filas.empty() ? 0.f : 4.f + ALTO_LINEA * static_cast<float>(filas.size())) +
                        RELLENO - 2.f;

    // --- Posicion: encima del personaje; si no cabe, debajo ---
    float x = std::floor(cabeza.x - ancho / 2.f);
    x = std::clamp(x, 4.f, ANCHO_VISTA - ancho - 4.f);

    bool arriba = true;
    float y = std::floor(cabeza.y - alto - DISTANCIA + desvio);
    if (y < 4.f)
    {
        arriba = false;
        y = std::floor(pies.y + DISTANCIA - desvio);
    }
    y = std::clamp(y, 4.f, ALTO_VISTA - alto - 4.f);

    // --- Panel ---
    sf::RectangleShape panel(sf::Vector2f(ancho, alto));
    panel.setPosition(sf::Vector2f(x, y));
    panel.setFillColor(conAlfa(sf::Color(COLOR_FONDO.r, COLOR_FONDO.g, COLOR_FONDO.b, 238), alfa));
    panel.setOutlineColor(conAlfa(COLOR_BORDE, alfa));
    panel.setOutlineThickness(1.f);
    ventana.draw(panel);

    // Colita que apunta al personaje.
    {
        const float cx = std::clamp(cabeza.x, x + 10.f, x + ancho - 10.f);
        sf::ConvexShape cola(3);
        if (arriba)
        {
            cola.setPoint(0, sf::Vector2f(cx - 4.f, y + alto));
            cola.setPoint(1, sf::Vector2f(cx + 4.f, y + alto));
            cola.setPoint(2, sf::Vector2f(cx, y + alto + 4.f));
        }
        else
        {
            cola.setPoint(0, sf::Vector2f(cx - 4.f, y));
            cola.setPoint(1, sf::Vector2f(cx + 4.f, y));
            cola.setPoint(2, sf::Vector2f(cx, y - 4.f));
        }
        cola.setFillColor(conAlfa(sf::Color(COLOR_BORDE.r, COLOR_BORDE.g, COLOR_BORDE.b, 255), alfa));
        ventana.draw(cola);
    }

    // --- Titulo ---
    colocarCentradoV(titulo, x + RELLENO, y + RELLENO / 2.f + 1.f, ALTO_TITULO);
    ventana.draw(titulo);

    if (filas.empty())
        return;

    sf::RectangleShape linea(sf::Vector2f(ancho - 2.f * RELLENO, 1.f));
    linea.setPosition(sf::Vector2f(x + RELLENO, y + RELLENO / 2.f + ALTO_TITULO + 1.f));
    linea.setFillColor(conAlfa(COLOR_LINEA, alfa));
    ventana.draw(linea);

    // --- Filas ---
    float yFila = y + RELLENO / 2.f + ALTO_TITULO + 4.f;

    for (Fila& f : filas)
    {
        if (f.datos->conFlecha)
        {
            const sf::Color color = f.datos->bueno ? COLOR_BUENO : COLOR_MALO;
            sf::ConvexShape flecha(3);
            if (f.datos->sube)
            {
                flecha.setPoint(0, sf::Vector2f(0.f, 5.f));
                flecha.setPoint(1, sf::Vector2f(3.f, 0.f));
                flecha.setPoint(2, sf::Vector2f(6.f, 5.f));
            }
            else
            {
                flecha.setPoint(0, sf::Vector2f(0.f, 0.f));
                flecha.setPoint(1, sf::Vector2f(6.f, 0.f));
                flecha.setPoint(2, sf::Vector2f(3.f, 5.f));
            }
            flecha.setPosition(sf::Vector2f(x + RELLENO, yFila + (ALTO_LINEA - 5.f) / 2.f));
            flecha.setFillColor(conAlfa(color, alfa));
            ventana.draw(flecha);
        }

        colocarCentradoV(f.nombre, x + RELLENO + ESPACIO_ARR, yFila, ALTO_LINEA);
        ventana.draw(f.nombre);

        colocarCentradoV(f.valor, x + ancho - RELLENO - anchoReal(f.valor), yFila, ALTO_LINEA);
        ventana.draw(f.valor);

        yFila += ALTO_LINEA;
    }
}