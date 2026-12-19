#pragma once

#include <SFML/Graphics.hpp>

#include <string>
#include <utility>

#include "core/CompatSFML.hpp"
#include "minigames/Minijuego.hpp"

// Minijuego temporal para comprobar la integracion.
// ENTER: completar.
// ESC: cancelar.
class MinijuegoPrueba : public Minijuego
{
public:
    MinijuegoPrueba(
        StateStack* pila,
        const sf::Font& fuente,
        const std::string& id,
        AlTerminar alTerminar)
        : Minijuego(pila, id, std::move(alTerminar)),
          fuente_(fuente),
          idTexto_(id),
          texto_(crearTexto(fuente, construirTexto(), 18))
    {
        texto_.setPosition({120.f, 110.f});
        texto_.setFillColor(sf::Color::White);
    }

    void handleEvent(const sf::Event& event) override
    {
#if SFML_VERSION_MAJOR >= 3
        const auto* tecla =
            event.getIf<sf::Event::KeyPressed>();

        if (tecla == nullptr)
            return;

        if (tecla->code == sf::Keyboard::Key::Enter)
        {
            finalizar(EstadoMinijuego::Completado, 100);
            return;
        }

        if (tecla->code == sf::Keyboard::Key::Escape)
        {
            if (puedeCancelarConEscape())
                finalizar(EstadoMinijuego::Cancelado);
            return;
        }
#else
        if (event.type != sf::Event::KeyPressed)
            return;

        if (event.key.code == sf::Keyboard::Enter)
        {
            finalizar(EstadoMinijuego::Completado, 100);
            return;
        }

        if (event.key.code == sf::Keyboard::Escape)
        {
            if (puedeCancelarConEscape())
                finalizar(EstadoMinijuego::Cancelado);
            return;
        }
#endif
    }

    void update(float dt) override
    {
        (void)dt;
    }

    void draw(sf::RenderWindow& window) override
    {
        const sf::View vistaAnterior = window.getView();

        window.setView(
            sf::View(crearRect(0.f, 0.f, 640.f, 360.f))
        );

        sf::RectangleShape fondo({640.f, 360.f});
        fondo.setFillColor(sf::Color(18, 24, 42, 250));

        window.draw(fondo);
        texto_.setString(construirTexto());
        window.draw(texto_);

        window.setView(vistaAnterior);
    }

private:
    const sf::Font& fuente_;
    std::string idTexto_;
    sf::Text texto_;

    std::string construirTexto() const
    {
        return "MINIJUEGO DE PRUEBA\n\n"
               "ID: " + idTexto_ + "\n\n"
               "ENTER - Completar\n" +
               (puedeCancelarConEscape() ? "ESC - Cancelar" : "");
    }
};