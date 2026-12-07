#pragma once

#include <SFML/Graphics.hpp>

#include <functional>
#include <string>

#include "core/GestorRecursos.hpp"
#include "core/State.hpp"

// S3-7: menu de pausa (Esc en la exploracion). Como solo se actualiza el estado
// de la cima de la pila, mientras esta abierto el juego queda congelado.
// W/S o flechas: mover. A/D o flechas: volumen. Enter: elegir. Esc: continuar.
class MenuPausa : public State
{
public:
    using Accion = std::function<void()>;
    using AccionGuardar = std::function<bool()>;   // true si se guardo bien

    MenuPausa(StateStack* pila,
              const sf::Font& fuente,
              GestorRecursos& recursos,
              Accion alVolverAlMenu,
              AccionGuardar alGuardar);

    void handleEvent(const sf::Event& event) override;
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    enum Fila { Continuar = 0, Guardar, Musica, Efectos, Pantalla, VolverAlMenu, CantidadFilas };

    void ajustarVolumen(float delta);
    void dibujarBarra(sf::RenderWindow& window, float x, float y,
                      float valor, bool elegida) const;

    const sf::Font& fuente_;
    GestorRecursos& recursos_;
    Accion alVolverAlMenu_;
    AccionGuardar alGuardar_;
    std::string aviso_;          // resultado del ultimo guardado
    bool avisoBueno_ = true;
    float tiempoAviso_ = 0.f;
    int seleccion_ = Continuar;
};
