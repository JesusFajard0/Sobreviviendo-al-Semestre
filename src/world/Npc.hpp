#pragma once

#include <SFML/Graphics.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/CompatSFML.hpp"
#include "world/Interactuable.hpp"

class Npc : public Interactuable
{
public:
    enum class EstadoPatrulla
    {
        Quieto,
        Caminando,
        DeFrente
    };

    enum class DireccionSprite
    {
        Frente,
        Izquierda,
        Espalda,
        Derecha
    };

    Npc(const sf::FloatRect& cuerpo,
        const std::string& nombre,
        const std::string& idDialogo,
        std::function<void(const std::string&)> alHablar);

    void interactuar() override;

    void dibujar(sf::RenderWindow& ventana, const sf::Font& fuente) const override;

    const std::string& nombre() const { return nombre_; }
    const std::string& idDialogo() const { return idDialogo_; }
    const sf::FloatRect& cuerpo() const { return cuerpo_; }

    float yPies() const;

    void ponerImagen(const sf::Texture& textura);
    void ponerAnimacionIdle(const sf::Texture& tira, int frames);
    void ponerHojaDireccional(const sf::Texture& hoja, int filas = 4, int columnas = 4);
    void ponerEscalaExtra(float factor);

    void configurarPatrulla(float xMin,
                            float xMax,
                            float velocidadPxPorSeg = 22.f,
                            float segundosDeFrente = 2.8f,
                            float distanciaTramo = 65.f);

    void configurarMovimientoLibre(const sf::FloatRect& limitesEscena,
                                   float velocidadPxPorSeg = 24.f,
                                   float segundosPausa = 1.6f,
                                   float distanciaTramo = 70.f);

    void actualizar(float dt);
    void actualizar(float dt,
                    const std::vector<sf::RectangleShape>& obstaculos,
                    const sf::FloatRect* cuerpoJugador = nullptr);

private:
    void mostrarFrame(int indice);
    void mostrarFrameDireccional(DireccionSprite dir, int columna);
    void actualizarPosicionVisual();
    void aplicarEscalaYDireccion();
    bool puedeOcupar(const sf::FloatRect& candidato,
                     const std::vector<sf::RectangleShape>& obstaculos,
                     const sf::FloatRect* cuerpoJugador) const;
    void elegirNuevoRumboLibre();

    std::string nombre_;
    std::string idDialogo_;
    std::function<void(const std::string&)> alHablar_;
    sf::FloatRect cuerpo_;
    sf::RectangleShape forma_;
    std::optional<sf::Sprite> sprite_;

    float escalaBase_  = 1.f;
    float escalaExtra_ = 1.f;
    bool  tieneTextura_ = false;

    int   framesIdle_  = 1;
    int   anchoFrame_  = 0;
    int   altoFrame_   = 0;
    int   pasoCiclo_   = 0;
    float tiempoFrame_ = 0.f;

    bool            usaHojaDireccional_ = false;
    int             filasHoja_          = 4;
    int             columnasHoja_       = 4;
    DireccionSprite direccionSprite_    = DireccionSprite::Frente;
    int             columnaAnim_        = 0;

    EstadoPatrulla estadoPatrulla_   = EstadoPatrulla::Quieto;
    float          patrullaXMin_     = 0.f;
    float          patrullaXMax_     = 0.f;
    float          velocidadPatrulla_ = 22.f;
    float          duracionFrente_   = 2.8f;
    float          distanciaTramo_   = 65.f;
    float          recorridoTramo_   = 0.f;
    float          tiempoFrente_     = 0.f;
    int            direccionX_       = 1;

    bool          movimientoLibre_    = false;
    sf::FloatRect limitesMovimiento_  = crearRect(0.f, 0.f, 640.f, 360.f);
    sf::Vector2f  vectorMovimiento_{0.f, 0.f};
    float         velocidadLibre_     = 24.f;
    float         duracionPausaLibre_ = 1.6f;
    float         distanciaTramoLibre_= 70.f;
    float         recorridoLibre_     = 0.f;
    float         tiempoPausaLibre_   = 0.f;
    bool          enPausaLibre_       = false;
    unsigned int  semillaLibre_       = 1u;
};
 

 