#pragma once

#include <SFML/Graphics.hpp>

#include <functional>
#include <string>

#include "core/State.hpp"

// S3-10: pide el nombre para el ranking al terminar el semestre.
// Escribir: letras sin acento, numeros, espacio, "-" y "_" (maximo 12).
// ENTER guarda, ESC omite el ranking. No cambia la pila por su cuenta: avisa
// por los callbacks (igual que ResumenState).
class PedirNombreState : public State
{
public:
    using AlConfirmar = std::function<void(const std::string& nombre)>;
    using Accion      = std::function<void()>;

    PedirNombreState(StateStack* pila,
                     const sf::Font& fuente,
                     const std::string& nombreFinal,
                     int promedio,
                     AlConfirmar alConfirmar,
                     Accion alOmitir);

    void handleEvent(const sf::Event& event) override;
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    sf::Text hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const;

    const sf::Font& fuente_;
    std::string nombreFinal_;
    int         promedio_;
    AlConfirmar alConfirmar_;
    Accion      alOmitir_;

    std::string nombre_;
    float reloj_  = 0.f;
    float espera_ = 0.3f;    // ignora el texto un momento: la tecla que abrio esta pantalla (E, D, espacio...) no debe colarse
    bool  listo_  = false;
};
