#pragma once

#include <SFML/Graphics.hpp>

#include "core/GestorRecursos.hpp"
#include "core/State.hpp"

// S3-7: pantalla de opciones del menu de inicio (volumen de musica, volumen de
// efectos y pantalla completa). Teclado: W/S mover, A/D cambiar, ENTER elegir,
// ESC volver. Raton: pasar encima, clic en la barra o en el boton.
class OpcionesState : public State
{
public:
    OpcionesState(StateStack* pila, const sf::Font& fuente, GestorRecursos& recursos);

    void handleEvent(const sf::Event& event) override;
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    enum Fila { Musica = 0, Efectos, Pantalla, Volver, CantidadFilas };

    sf::FloatRect rectFila(int indice) const;
    int  filaEn(const sf::Vector2f& punto) const;   // -1 si no hay ninguna
    void ajustar(float delta);
    void activar();                                 // ENTER / clic sobre la fila elegida
    void fijarDesdeRaton(int fila, float x);
    void dibujarBarra(sf::RenderWindow& window, float x, float y, float valor, bool elegida) const;
    sf::Text hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const;

    const sf::Font&  fuente_;
    GestorRecursos&  recursos_;
    int              seleccion_ = Musica;

    sf::RenderWindow* ventana_ = nullptr;
    sf::Vector2f      panelPos_{0.f, 0.f};
};
