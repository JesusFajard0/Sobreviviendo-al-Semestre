#pragma once
#include <SFML/Graphics.hpp>
#include <string>

// Una instancia por EstadoExploracion. No forma parte de Partida.
class ModoAdmin
{
public:
    bool activo() const { return estado_ == Estado::Activo || estado_ == Estado::Ayuda; }
    bool modal() const { return estado_ == Estado::Acceso || estado_ == Estado::Ayuda; }
    bool procesar(const sf::Event& evento);
    void dibujar(sf::RenderWindow& ventana, const sf::Font& fuente) const;

private:
    enum class Estado { Normal, Acceso, Activo, Ayuda };
    Estado estado_ = Estado::Normal;
    std::string entrada_;
    bool error_ = false;
};
