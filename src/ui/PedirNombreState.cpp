#include "ui/PedirNombreState.hpp"

#include "core/CompatSFML.hpp"
#include "systems/Ranking.hpp"

namespace
{
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA  = 360.f;
    constexpr float ANCHO_PANEL = 420.f;
    constexpr float ALTO_PANEL  = 190.f;
}

PedirNombreState::PedirNombreState(StateStack* pila,
                                   const sf::Font& fuente,
                                   const std::string& nombreFinal,
                                   int promedio,
                                   AlConfirmar alConfirmar,
                                   Accion alOmitir)
    : State(pila),
      fuente_(fuente),
      nombreFinal_(nombreFinal),
      promedio_(promedio),
      alConfirmar_(std::move(alConfirmar)),
      alOmitir_(std::move(alOmitir))
{
}

void PedirNombreState::handleEvent(const sf::Event& event)
{
    if (listo_)
        return;

    if (const auto* texto = event.getIf<sf::Event::TextEntered>())
    {
        if (espera_ > 0.f)
            return;

        const char32_t c = texto->unicode;

        // Sin espacios al inicio, y maximo 12 caracteres.
        if (Ranking::caracterValido(c) &&
            static_cast<int>(nombre_.size()) < Ranking::MAX_NOMBRE &&
            !(c == U' ' && nombre_.empty()))
        {
            nombre_ += static_cast<char>(c);
        }
        return;
    }

    if (const auto* tecla = event.getIf<sf::Event::KeyPressed>())
    {
        if (espera_ > 0.f)
            return;

        switch (tecla->code)
        {
        case sf::Keyboard::Key::Backspace:
            if (!nombre_.empty())
                nombre_.pop_back();
            break;

        case sf::Keyboard::Key::Enter:
            listo_ = true;
            if (alConfirmar_)
                alConfirmar_(nombre_);   // puede apilar otro estado; aqui no se toca nada mas
            break;

        case sf::Keyboard::Key::Escape:
            listo_ = true;
            if (alOmitir_)
                alOmitir_();
            break;

        default:
            break;
        }
    }
}

void PedirNombreState::update(float dt)
{
    reloj_ += dt;
    if (espera_ > 0.f)
        espera_ -= dt;
}

sf::Text PedirNombreState::hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const
{
    sf::Text t = crearTexto(fuente_, utf8, tamano * ESCALA_TEXTO);
    t.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
    t.setFillColor(color);
    return t;
}

void PedirNombreState::draw(sf::RenderWindow& window)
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

    sf::Text titulo = hacerTexto("Entra al ranking", 20, sf::Color(255, 220, 80));
    titulo.setPosition(sf::Vector2f(p.x + 16.f, p.y + 10.f));
    window.draw(titulo);

    sf::Text resumen = hacerTexto("Final: " + nombreFinal_ + "   -   Promedio: " + std::to_string(promedio_) + "/20",
                                  11, sf::Color(190, 190, 205));
    resumen.setPosition(sf::Vector2f(p.x + 16.f, p.y + 46.f));
    window.draw(resumen);

    sf::Text pide = hacerTexto("Escribe tu nombre (sin acentos):", 13, sf::Color::White);
    pide.setPosition(sf::Vector2f(p.x + 16.f, p.y + 72.f));
    window.draw(pide);

    // Cuadro de texto con cursor parpadeante.
    sf::RectangleShape caja(sf::Vector2f(ANCHO_PANEL - 32.f, 30.f));
    caja.setPosition(sf::Vector2f(p.x + 16.f, p.y + 96.f));
    caja.setFillColor(sf::Color(15, 15, 30));
    caja.setOutlineColor(sf::Color(110, 150, 230));
    caja.setOutlineThickness(2.f);
    window.draw(caja);

    const bool cursor = static_cast<int>(reloj_ * 2.f) % 2 == 0;
    sf::Text escrito = hacerTexto(nombre_ + (cursor ? "_" : " "), 16, sf::Color::Yellow);
    escrito.setPosition(sf::Vector2f(p.x + 24.f, p.y + 100.f));
    window.draw(escrito);

    sf::Text ayuda = hacerTexto("ENTER: guardar     ESC: no guardar", 11, sf::Color(170, 170, 185));
    ayuda.setPosition(sf::Vector2f(p.x + 16.f, p.y + ALTO_PANEL - 28.f));
    window.draw(ayuda);

    (void)ANCHO_VISTA;
    (void)ALTO_VISTA;
}
