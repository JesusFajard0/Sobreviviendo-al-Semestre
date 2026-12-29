#pragma once

#include <SFML/Graphics.hpp>

#include <functional>
#include <vector>

#include "core/State.hpp"
#include "systems/Ranking.hpp"

// S3-10: tabla con las 10 mejores partidas (carga saves/ranking.txt al abrirse).
// "resaltar" es la fila (0 = primera) a marcar en amarillo, o -1 para ninguna.
// "alCerrar" se llama al pulsar ENTER, ESC o hacer clic; si esta vacio, la
// pantalla se saca sola de la pila.
class RankingState : public State
{
public:
    using Accion = std::function<void()>;

    RankingState(StateStack* pila, const sf::Font& fuente, int resaltar, Accion alCerrar);

    void handleEvent(const sf::Event& event) override;
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    void cerrar();
    sf::Text hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const;

    const sf::Font& fuente_;
    std::vector<EntradaRanking> lista_;
    int    resaltar_;
    Accion alCerrar_;
    bool   cerrado_ = false;
    float  espera_  = 0.3f;   // evita cerrarla con la misma tecla que la abrio
};
