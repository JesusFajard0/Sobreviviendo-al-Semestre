#include "ui/RankingState.hpp"

#include <string>

#include "core/CompatSFML.hpp"
#include "core/StateStack.hpp"

namespace
{
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float ANCHO_PANEL = 600.f;
    constexpr float ALTO_PANEL  = 320.f;
    constexpr float ALTO_FILA   = 22.f;

    // Columnas (relativas al panel).
    constexpr float COL_POS    = 14.f;
    constexpr float COL_NOMBRE = 40.f;
    constexpr float COL_FINAL  = 150.f;
    constexpr float COL_PROM   = 388.f;
    constexpr float COL_APR    = 432.f;
    constexpr float COL_SALUD  = 476.f;
    constexpr float COL_FIESTA = 520.f;
    constexpr float COL_DESV   = 560.f;
}

RankingState::RankingState(StateStack* pila, const sf::Font& fuente, int resaltar, Accion alCerrar)
    : State(pila),
      fuente_(fuente),
      lista_(Ranking::cargar()),
      resaltar_(resaltar),
      alCerrar_(std::move(alCerrar))
{
}

void RankingState::cerrar()
{
    if (cerrado_)
        return;

    cerrado_ = true;
    if (alCerrar_)
        alCerrar_();
    else
        m_stack->popState();   // destruye este objeto: no usar this despues
}

void RankingState::handleEvent(const sf::Event& event)
{
    if (cerrado_ || espera_ > 0.f)
        return;

    if (const auto* tecla = event.getIf<sf::Event::KeyPressed>())
    {
        if (tecla->code == sf::Keyboard::Key::Enter || tecla->code == sf::Keyboard::Key::Escape ||
            tecla->code == sf::Keyboard::Key::Space)
        {
            cerrar();
        }
    }
    else if (const auto* clic = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clic->button == sf::Mouse::Button::Left)
            cerrar();
    }
}

void RankingState::update(float dt)
{
    if (espera_ > 0.f)
        espera_ -= dt;
}

sf::Text RankingState::hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const
{
    sf::Text t = crearTexto(fuente_, utf8, tamano * ESCALA_TEXTO);
    t.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
    t.setFillColor(color);
    return t;
}

void RankingState::draw(sf::RenderWindow& window)
{
    const sf::View vista = window.getView();
    const sf::Vector2f tam = vista.getSize();
    const sf::Vector2f origen(vista.getCenter().x - tam.x / 2.f, vista.getCenter().y - tam.y / 2.f);

    sf::RectangleShape velo(tam);
    velo.setPosition(origen);
    velo.setFillColor(sf::Color(0, 0, 0, 215));
    window.draw(velo);

    const sf::Vector2f p(origen.x + (tam.x - ANCHO_PANEL) / 2.f, origen.y + (tam.y - ALTO_PANEL) / 2.f);

    sf::RectangleShape panel(sf::Vector2f(ANCHO_PANEL, ALTO_PANEL));
    panel.setPosition(p);
    panel.setFillColor(sf::Color(30, 30, 50, 250));
    panel.setOutlineColor(sf::Color::White);
    panel.setOutlineThickness(2.f);
    window.draw(panel);

    auto poner = [&](const std::string& s, float x, float y, unsigned tamano, const sf::Color& color)
    {
        sf::Text t = hacerTexto(s, tamano, color);
        t.setPosition(sf::Vector2f(p.x + x, p.y + y));
        window.draw(t);
    };

    poner("Ranking - mejores partidas", 14.f, 8.f, 18, sf::Color(255, 220, 80));

    const sf::Color gris(160, 160, 180);
    poner("#", COL_POS, 38.f, 11, gris);
    poner("Nombre", COL_NOMBRE, 38.f, 11, gris);
    poner("Final", COL_FINAL, 38.f, 11, gris);
    poner("Prom", COL_PROM, 38.f, 11, gris);
    poner("Apr", COL_APR, 38.f, 11, gris);
    poner("Salud", COL_SALUD, 38.f, 11, gris);
    poner("Fiest", COL_FIESTA, 38.f, 11, gris);
    poner("Desv", COL_DESV, 38.f, 11, gris);

    if (lista_.empty())
    {
        poner("Todavia no hay partidas. Termina un semestre para aparecer aqui.", 14.f, 120.f, 13,
              sf::Color(210, 210, 225));
    }

    for (int i = 0; i < static_cast<int>(lista_.size()); ++i)
    {
        const EntradaRanking& e = lista_[static_cast<std::size_t>(i)];
        const bool marcada = (i == resaltar_);
        const float y = 58.f + ALTO_FILA * static_cast<float>(i);

        if (marcada)
        {
            sf::RectangleShape franja(sf::Vector2f(ANCHO_PANEL - 12.f, ALTO_FILA - 2.f));
            franja.setPosition(sf::Vector2f(p.x + 6.f, p.y + y - 2.f));
            franja.setFillColor(sf::Color(70, 70, 20, 160));
            window.draw(franja);
        }

        const sf::Color color = marcada ? sf::Color::Yellow : sf::Color::White;

        poner(std::to_string(i + 1), COL_POS, y, 12, color);
        poner(e.nombre, COL_NOMBRE, y, 12, color);
        poner(e.nombreFinal, COL_FINAL, y, 11, color);
        poner(std::to_string(e.promedio) + "/20", COL_PROM, y, 12, color);
        poner(std::to_string(e.aprobadas) + "/3", COL_APR, y, 12, color);
        poner(std::to_string(e.saludMental), COL_SALUD, y, 12, color);
        poner(std::to_string(e.fiestas), COL_FIESTA, y, 12, color);
        poner(std::to_string(e.nochesSinDormir), COL_DESV, y, 12, color);
    }

    poner("Apr = materias aprobadas   Fiest = fiestas   Desv = noches sin dormir", 14.f, ALTO_PANEL - 40.f, 10, gris);
    poner("ENTER o ESC: volver", 14.f, ALTO_PANEL - 22.f, 11, sf::Color(170, 170, 185));
}
