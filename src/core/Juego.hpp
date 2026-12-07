#pragma once

#include <random>
#include <SFML/Graphics.hpp>

#include "core/GestorRecursos.hpp"
#include "core/Partida.hpp"
#include "core/StateStack.hpp"

class MenuState;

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

    // S3-7: musica de fondo aleatoria (se transmite desde el disco).
    // Fondo: fondo1..4 (exploracion). Disco: disc1..4 (animacion de la discoteca).
    // Baja a 0 mientras hay otra animacion o un minijuego y vuelve despues.
    enum class ListaMusica { Fondo = 0, Disco = 1 };

    void ponerSiguientePista();
    void continuarPartida();                // S3-9: carga saves/partida.txt
    void configurarMenu(MenuState& menu);   // S3-7: fondo y boton Opciones

    sf::Music musica_;
    float volumenMusica_ = 0.f;                       // entra con fundido
    static constexpr float VOLUMEN_MUSICA = 100.f;    // escala del fundido; el nivel lo da GestorRecursos
    ListaMusica listaMusica_ = ListaMusica::Fondo;
    int  ultimaPista_[2]  = { -1, -1 };
    bool listaFallida_[2] = { false, false };
    std::mt19937 azar_{ std::random_device{}() };
    const sf::Texture* ultimoFondoMenu_ = nullptr;   // para no repetir el fondo del menu
    bool enBusPrevio_ = false;
    bool enFinSemanaPrevio_ = false;
    bool enAnimacionPrevia_ = false;   // para cortar los efectos al terminar una animacion
};