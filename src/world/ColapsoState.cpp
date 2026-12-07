#include "world/ColapsoState.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "core/CompatSFML.hpp"
#include "core/StateStack.hpp"

namespace
{
    // Los PNG estan exportados al doble del tamano final (igual que los
    // textos y los muebles).
    constexpr float ESCALA_SPRITE = 0.5f;

    // Cuanto dura cada frame (el ultimo es la pausa en el suelo).
    // Si hay mas o menos frames que valores, se repite el ultimo valor.
    const float DURACIONES[] = { 0.35f, 0.40f, 0.40f, 0.35f, 0.40f, 1.40f };
    constexpr std::size_t N_DURACIONES = sizeof(DURACIONES) / sizeof(DURACIONES[0]);

    // --- Cartel "¡COLAPSO!" ---
    // Los textos se crean al doble de tamano y se reducen a la mitad (nitidez).
    constexpr unsigned ESCALA_TEXTO   = 2;
    constexpr unsigned TAM_CARTEL     = 52;     // en la vista de 640x360
    constexpr float    CARTEL_Y       = 80.f;   // centro, desde el borde de arriba
    constexpr float    CARTEL_INICIO  = 0.10f;  // aparece despues de este tiempo
    constexpr float    CARTEL_POP     = 0.40f;  // dura el "salto" de entrada
    constexpr float    CARTEL_FUNDIDO = 0.30f;  // desvanece al final
    constexpr float    TEMBLOR        = 0.60f;  // dura el temblor del cartel

    // Destello rojo de toda la pantalla al empezar.
    constexpr float DESTELLO_DURACION = 0.45f;
    constexpr float DESTELLO_ALFA     = 140.f;

    const sf::Color COLOR_BLANCO   (255, 255, 255);
    const sf::Color COLOR_NARANJA  (255, 150,  30);
    const sf::Color COLOR_AMARILLO (255, 215,   0);
    const sf::Color COLOR_NEGRO    ( 25,  10,  10);
    const sf::Color COLOR_ROJO     (230,  55,  55);

    // Rebote al entrar: pasa de 0 a 1 pasandose un poco (efecto "pop").
    float rebote(float x)
    {
        x = std::clamp(x, 0.f, 1.f);
        const float c1 = 1.70158f;
        const float c3 = c1 + 1.f;
        const float t  = x - 1.f;
        return 1.f + c3 * t * t * t + c1 * t * t;
    }

    sf::Color conAlfa(sf::Color c, float k)
    {
        c.a = static_cast<std::uint8_t>(static_cast<float>(c.a) * std::clamp(k, 0.f, 1.f));
        return c;
    }
}

ColapsoState::ColapsoState(StateStack* pila,
                           const sf::Font& fuente,
                           const std::vector<const sf::Texture*>& frames,
                           const sf::Vector2f& pies,
                           AlTerminar alTerminar)
    : State(pila),
      alTerminar_(std::move(alTerminar))
{
    for (std::size_t i = 0; i < frames.size(); ++i)
    {
        const sf::Texture& textura = *frames[i];
        const sf::Vector2u tam = textura.getSize();

        sf::Sprite sprite(textura);
        // Origen en el centro de los pies: todos los frames comparten ancla.
        sprite.setOrigin(sf::Vector2f(static_cast<float>(tam.x) / 2.f,
                                      static_cast<float>(tam.y)));
        sprite.setScale(sf::Vector2f(ESCALA_SPRITE, ESCALA_SPRITE));
        sprite.setPosition(pies);

        sprites_.push_back(sprite);
        duraciones_.push_back(DURACIONES[i < N_DURACIONES ? i : N_DURACIONES - 1]);
    }

    // Cartel: cuatro capas del mismo texto, de la mas gruesa a la mas fina.
    struct Molde { sf::Color relleno; sf::Color borde; float grosor; };
    const Molde moldes[] = {
        { COLOR_BLANCO,   COLOR_BLANCO,   30.f },   // halo blanco
        { COLOR_NARANJA,  COLOR_NARANJA,  24.f },   // sombra naranja
        { COLOR_AMARILLO, COLOR_AMARILLO, 15.f },   // borde amarillo
        { COLOR_ROJO,     COLOR_NEGRO,     6.f }    // letras rojas con contorno negro
    };

    for (const Molde& m : moldes)
    {
        sf::Text t = crearTexto(fuente, "¡COLAPSO!", TAM_CARTEL * ESCALA_TEXTO);
        t.setStyle(sf::Text::Bold);
        t.setFillColor(m.relleno);
        t.setOutlineColor(m.borde);
        t.setOutlineThickness(m.grosor);

        // Mismo origen en todas las capas (el borde no cambia los limites locales).
        const sf::FloatRect b = t.getLocalBounds();
        const sf::Vector2f bp = posicionRect(b);
        const sf::Vector2f bt = tamanoRect(b);
        t.setOrigin(sf::Vector2f(bp.x + bt.x / 2.f, bp.y + bt.y / 2.f));

        capas_.push_back(Capa{t, m.relleno, m.borde});
    }
}

float ColapsoState::duracionTotal() const
{
    float total = 0.f;
    for (float d : duraciones_)
        total += d;
    return total;
}

std::size_t ColapsoState::frameActual() const
{
    float acumulado = 0.f;
    for (std::size_t i = 0; i < duraciones_.size(); ++i)
    {
        acumulado += duraciones_[i];
        if (transcurrido_ < acumulado)
            return i;
    }
    return duraciones_.empty() ? 0 : duraciones_.size() - 1;
}

void ColapsoState::handleEvent(const sf::Event&)
{
    // Sin entrada: el personaje esta en el suelo.
}

void ColapsoState::update(float dt)
{
    transcurrido_ += dt;

    if (!sprites_.empty() && transcurrido_ < duracionTotal())
        return;

    // popState destruye este objeto: se saca el callback antes y despues
    // del pop no se vuelve a usar ningun miembro.
    AlTerminar fin = std::move(alTerminar_);
    m_stack->popState();

    if (fin)
        fin();
}

void ColapsoState::dibujarCartel(sf::RenderWindow& window) const
{
    const float t = transcurrido_ - CARTEL_INICIO;
    if (t < 0.f)
        return;

    const float total = duracionTotal();

    // Escala: entra con rebote y luego "late" suavemente.
    float escala = rebote(t / CARTEL_POP);
    if (t > CARTEL_POP)
        escala *= 1.f + 0.03f * std::sin((t - CARTEL_POP) * 8.f);

    // Desvanecido al final.
    const float restante = total - transcurrido_;
    const float opacidad = std::min(1.f, restante / CARTEL_FUNDIDO);

    // Temblor y cabeceo (se calman con el tiempo).
    const float calma = std::max(0.f, 1.f - t / TEMBLOR);
    const float dx = std::sin(t * 70.f) * 2.f * calma;
    const float dy = std::cos(t * 55.f) * 1.5f * calma;
    const float giro = -3.f + std::sin(t * 6.f) * 1.5f + std::sin(t * 50.f) * 3.f * calma;

    const sf::View vista = window.getView();
    const sf::Vector2f tam = vista.getSize();
    const sf::Vector2f arriba(vista.getCenter().x - tam.x / 2.f,
                              vista.getCenter().y - tam.y / 2.f);
    const sf::Vector2f centro(arriba.x + tam.x / 2.f + dx, arriba.y + CARTEL_Y + dy);

    const float k = escala / static_cast<float>(ESCALA_TEXTO);

    for (const Capa& c : capas_)
    {
        sf::Text t2 = c.texto;
        t2.setFillColor(conAlfa(c.relleno, opacidad));
        t2.setOutlineColor(conAlfa(c.borde, opacidad));
        t2.setScale(sf::Vector2f(k, k));
        t2.setRotation(sf::degrees(giro));
        t2.setPosition(centro);
        window.draw(t2);
    }
}

void ColapsoState::draw(sf::RenderWindow& window)
{
    if (sprites_.empty())
        return;

    // EstadoExploracion ya dibujo la escena (sin el personaje): solo se
    // dibuja el frame actual encima, en la vista actual del juego.
    window.draw(sprites_[frameActual()]);

    // Destello rojo al empezar.
    if (transcurrido_ < DESTELLO_DURACION)
    {
        const float k = 1.f - transcurrido_ / DESTELLO_DURACION;
        const sf::View vista = window.getView();
        const sf::Vector2f tam = vista.getSize();

        sf::RectangleShape destello(tam);
        destello.setPosition(sf::Vector2f(vista.getCenter().x - tam.x / 2.f,
                                          vista.getCenter().y - tam.y / 2.f));
        destello.setFillColor(sf::Color(255, 0, 0,
            static_cast<std::uint8_t>(DESTELLO_ALFA * k)));
        window.draw(destello);
    }

    dibujarCartel(window);
}
