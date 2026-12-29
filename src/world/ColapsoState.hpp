#pragma once

#include <SFML/Graphics.hpp>

#include <functional>
#include <vector>

#include "core/State.hpp"

// Animacion del colapso del personaje. Se apila sobre EstadoExploracion:
// el jugador no puede moverse (solo el estado de arriba recibe teclas) y
// el personaje cae al suelo en la escena donde este, sea cual sea.
// Mientras cae sale el cartel "¡COLAPSO!" (rojo, amarillo y naranja) con
// un destello rojo en la pantalla.
// Al terminar se quita solo y llama a alTerminar (ahi se muestra el aviso).
class ColapsoState : public State
{
public:
    using AlTerminar = std::function<void()>;

    // fuente: la del juego (para el cartel).
    // frames: las texturas colapso_1..colapso_N, todas del mismo tamano.
    // pies:   punto del suelo (centro de los pies) donde se dibuja.
    ColapsoState(StateStack* pila,
                 const sf::Font& fuente,
                 const std::vector<const sf::Texture*>& frames,
                 const sf::Vector2f& pies,
                 AlTerminar alTerminar = {});

    void handleEvent(const sf::Event& event) override;   // bloquea la entrada
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    // Una capa del cartel (de afuera hacia adentro): borde de color + relleno.
    struct Capa
    {
        sf::Text  texto;
        sf::Color relleno;
        sf::Color borde;
    };

    float duracionTotal() const;
    std::size_t frameActual() const;
    void dibujarCartel(sf::RenderWindow& window) const;

    std::vector<sf::Sprite> sprites_;
    std::vector<float>      duraciones_;   // segundos que dura cada frame
    std::vector<Capa>       capas_;        // cartel "¡COLAPSO!"
    AlTerminar              alTerminar_;
    float                   transcurrido_ = 0.f;
};
