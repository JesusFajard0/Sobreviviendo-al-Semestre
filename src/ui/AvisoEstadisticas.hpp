#pragma once

#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

// Aviso corto con los cambios de estadisticas de una actividad. Aparece sobre
// la cabeza del personaje (o debajo si no hay espacio arriba), sube un poco y
// se desvanece solo. No pausa el juego: el jugador puede seguir caminando.
// Si se activa en modo fijado, permanece visible hasta limpiarlo (p. ej. al
// cerrar un modal con ENTER).
//
// Se dibuja en la vista logica de 640x360. Si llega otro aviso mientras hay
// uno en pantalla, lo reemplaza.
class AvisoEstadisticas
{
public:
    struct Linea
    {
        std::string nombre;       // "Energía"
        std::string valor;        // "+6"
        bool sube      = true;    // flecha hacia arriba (true) o abajo (false)
        bool bueno     = true;    // verde (true) o rojo (false)
        bool conFlecha = true;    // false: linea neutra, solo texto
    };

    void mostrar(const std::string& titulo, std::vector<Linea> lineas, bool fijado = false);
    void actualizar(float dt);
    void fijar(bool estado) { fijado_ = estado; }
    void limpiar() { activo_ = false; fijado_ = false; }
    bool visible() const { return activo_; }
    bool estaFijado() const { return activo_ && fijado_; }

    // cabeza: punto justo sobre la cabeza del personaje (centrado en x).
    // pies:   punto bajo sus pies (se usa si arriba no cabe).
    void dibujar(sf::RenderWindow& ventana, const sf::Font& fuente,
                 sf::Vector2f cabeza, sf::Vector2f pies) const;

private:
    static constexpr float DURACION = 3.0f;   // segundos en pantalla
    static constexpr float ENTRADA  = 0.20f;
    static constexpr float SALIDA   = 0.60f;

    std::string        titulo_;
    std::vector<Linea> lineas_;
    float              tiempo_ = 0.f;
    bool               activo_ = false;
    bool               fijado_ = false;
};