#include "Interactuable.hpp"
#include "core/CompatSFML.hpp"

Interactuable::Interactuable(sf::FloatRect area) : m_areaInteraccion(area), m_mostrarAviso(false)
{
}

bool Interactuable::puedeInteractuar(
    const sf::FloatRect& hitboxJugador)
{
    m_mostrarAviso = interseca(m_areaInteraccion, hitboxJugador);

    return m_mostrarAviso;
}

void Interactuable::dibujar(sf::RenderWindow&, const sf::Font&) const
{
    // La [E] se gestiona desde EstadoExploracion con los resaltes (y se ajusta con F4).
}

void Interactuable::ponerArea(const sf::FloatRect& nueva)
{
    m_areaInteraccion = nueva;
}