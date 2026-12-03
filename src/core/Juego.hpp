#pragma once

#include <SFML/Graphics.hpp>

#include "core/GestorRecursos.hpp"
#include "core/Partida.hpp"
#include "core/StateStack.hpp"

// Clase principal del juego: crea la ventana y ejecuta el bucle principal.
// Orden del bucle en cada cuadro: procesarEventos -> actualizar(dt) -> dibujar.

enum class ModoEscala { Fraccionario, Entero };

class Juego
{
public:
    Juego();

    // Bucle principal; termina cuando se cierra la ventana.
    void ejecutar();

private:
    void procesarEventos();
    void actualizar(float dt);
    void dibujar();
    void crearVentana();
    void ajustarVista();
    void iniciarPartida();   // S3-8: lo llama el boton "Jugar" del menu
    void mostrarMenu();      // S3-5: pone el menu de inicio en la pila

    // La ventana se declara primero para que se destruya al final.
    sf::RenderWindow ventana_;
    bool pantallaCompleta_ = true;
    ModoEscala modoEscala_ = ModoEscala::Fraccionario;
    GestorRecursos recursos_;
    sf::View vista_;
    sf::Clock reloj_;

    // Datos de la partida (estadísticas, tiempo y actividades),
    // compartidos por los estados de la pila.
    Partida partida_;

    // Pila de estados (exploración, menús...). Va al final para que
    // se destruya antes que la ventana y los recursos que usa.
    StateStack pila_;

    // S3-7: musica de fondo (se transmite desde el disco, no se carga entera).
    // Baja a 0 mientras hay una animacion o un minijuego y vuelve despues.
    sf::Music musica_;
    float volumenMusica_ = VOLUMEN_MUSICA;
    static constexpr float VOLUMEN_MUSICA = 40.f;
};