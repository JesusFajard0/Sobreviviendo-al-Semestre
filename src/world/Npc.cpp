#include "world/Npc.hpp"

#include <utility>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>

#include "core/CompatSFML.hpp"

namespace
{
    constexpr unsigned ESCALA_TEXTO     = 2;
    constexpr float    ALCANCE          = 28.f;   // antes 80.f: evita hablar desde muy lejos
    constexpr float    ALTO_IMAGEN      = 76.f;
    constexpr float    ALTO_IMAGEN_HOJA = 66.f;
    constexpr float    DURACION_FRAME   = 0.35f;
    constexpr float    DURACION_PASO    = 0.16f;

    // Caja de colisión en los pies (similar a Personaje) para pasar por huecos reales
    // con un ligero margen extra frente a bordes y muebles.
    constexpr float ANCHO_PIES_NPC = 20.f;
    constexpr float ALTO_PIES_NPC  = 15.f;

    // Filas en la hoja 4x4:
    // Fila 0 = Frente (col 0 = reposo / frente)
    // Fila 1 = Izquierda
    // Fila 2 = Derecha
    // Fila 3 = Espalda
    constexpr int FILA_FRENTE    = 0;
    constexpr int FILA_IZQUIERDA = 1;
    constexpr int FILA_DERECHA   = 2;
    constexpr int FILA_ESPALDA   = 3;

    constexpr int COL_REPOSO = 0;

    constexpr float    GROSOR_CONTORNO = 1.f;
    const sf::Color    COLOR_CONTORNO(255, 230, 0);

    sf::Shader* shaderContorno()
    {
        static std::unique_ptr<sf::Shader> shader;
        static bool intentado = false;

        if (!intentado)
        {
            intentado = true;

            if (sf::Shader::isAvailable())
            {
                const std::string fragmento =
                    "uniform sampler2D texture;"
                    "void main() {"
                    "  vec4 p = texture2D(texture, gl_TexCoord[0].xy);"
                    "  gl_FragColor = vec4(1.0, 0.9, 0.0, p.a);"
                    "}";

                auto nuevo = std::make_unique<sf::Shader>();
#if SFML_VERSION_MAJOR >= 3
                const bool ok = nuevo->loadFromMemory(fragmento, sf::Shader::Type::Fragment);
#else
                const bool ok = nuevo->loadFromMemory(fragmento, sf::Shader::Fragment);
#endif
                if (ok)
                {
                    nuevo->setUniform("texture", sf::Shader::CurrentTexture);
                    shader = std::move(nuevo);
                }
            }
        }

        return shader.get();
    }

    sf::FloatRect areaDeDialogo(const sf::FloatRect& cuerpo)
    {
        const sf::Vector2f p = posicionRect(cuerpo);
        const sf::Vector2f t = tamanoRect(cuerpo);
        return crearRect(p.x - ALCANCE, p.y - ALCANCE,
                         t.x + 2.f * ALCANCE, t.y + 2.f * ALCANCE);
    }

    sf::FloatRect hitboxPiesParaCuerpo(const sf::FloatRect& cuerpo)
    {
        const sf::Vector2f p = posicionRect(cuerpo);
        const sf::Vector2f t = tamanoRect(cuerpo);

        const float anchoPies = std::min(ANCHO_PIES_NPC, std::max(4.f, t.x));
        const float altoPies  = std::min(ALTO_PIES_NPC, std::max(4.f, t.y));

        const float xPies = p.x + (t.x - anchoPies) * 0.5f;
        const float yPies = (p.y + t.y) - altoPies;

        return crearRect(xPies, yPies, anchoPies, altoPies);
    }

    sf::FloatRect cuerpoDesplazado(const sf::FloatRect& cuerpo, float dx, float dy)
    {
        const sf::Vector2f p = posicionRect(cuerpo);
        const sf::Vector2f t = tamanoRect(cuerpo);
        return crearRect(p.x + dx, p.y + dy, t.x, t.y);
    }

    Npc::DireccionSprite direccionDesdeVector(const sf::Vector2f& dir)
    {
        if (std::abs(dir.x) >= std::abs(dir.y))
            return (dir.x < 0.f) ? Npc::DireccionSprite::Izquierda : Npc::DireccionSprite::Derecha;
        return (dir.y < 0.f) ? Npc::DireccionSprite::Espalda : Npc::DireccionSprite::Frente;
    }

    bool rectanguloDentro(const sf::FloatRect& interior, const sf::FloatRect& exterior)
    {
        const sf::Vector2f pIn = posicionRect(interior);
        const sf::Vector2f tIn = tamanoRect(interior);
        const sf::Vector2f pEx = posicionRect(exterior);
        const sf::Vector2f tEx = tamanoRect(exterior);

        if (tEx.x <= 0.f || tEx.y <= 0.f)
            return true;

        return pIn.x >= pEx.x &&
               pIn.y >= pEx.y &&
               (pIn.x + tIn.x) <= (pEx.x + tEx.x) &&
               (pIn.y + tIn.y) <= (pEx.y + tEx.y);
    }
}

Npc::Npc(const sf::FloatRect& cuerpo,
         const std::string& nombre,
         const std::string& idDialogo,
         std::function<void(const std::string&)> alHablar)
    : Interactuable(areaDeDialogo(cuerpo)),
      nombre_(nombre),
      idDialogo_(idDialogo),
      alHablar_(std::move(alHablar)),
      cuerpo_(cuerpo)
{
    forma_.setSize(tamanoRect(cuerpo));
    forma_.setPosition(posicionRect(cuerpo));
    forma_.setFillColor(sf::Color(200, 140, 80, 230));
    forma_.setOutlineColor(sf::Color::White);
    forma_.setOutlineThickness(1.f);

    semillaLibre_ = static_cast<unsigned int>(std::hash<std::string>{}(nombre_ + "_" + idDialogo_));
    if (semillaLibre_ == 0u)
        semillaLibre_ = 1337u;
}

void Npc::ponerImagen(const sf::Texture& textura)
{
    const sf::Vector2u t = textura.getSize();
    if (t.x == 0 || t.y == 0)
        return;

    usaHojaDireccional_ = false;
    sprite_.emplace(textura);
    escalaBase_   = ALTO_IMAGEN / static_cast<float>(t.y);
    tieneTextura_ = true;

    sprite_->setOrigin(sf::Vector2f(static_cast<float>(t.x) / 2.f, static_cast<float>(t.y)));
    aplicarEscalaYDireccion();
    actualizarPosicionVisual();
}

void Npc::ponerAnimacionIdle(const sf::Texture& tira, int frames)
{
    const sf::Vector2u t = tira.getSize();
    if (frames < 1 || t.x == 0 || t.y == 0 || t.x < static_cast<unsigned>(frames))
        return;

    if (t.x % static_cast<unsigned>(frames) != 0)
    {
        std::cerr << "[Npc] La tira de '" << nombre_ << "' mide " << t.x
                  << " px de ancho y no se divide en " << frames
                  << " cuadros iguales: se pierden los pixeles sobrantes.\n";
    }

    usaHojaDireccional_ = false;
    framesIdle_ = frames;
    anchoFrame_ = static_cast<int>(t.x) / frames;
    altoFrame_  = static_cast<int>(t.y);

    sprite_.emplace(tira);
    escalaBase_   = ALTO_IMAGEN / static_cast<float>(altoFrame_);
    tieneTextura_ = true;

    sprite_->setOrigin(sf::Vector2f(static_cast<float>(anchoFrame_) / 2.f,
                                    static_cast<float>(altoFrame_)));
    aplicarEscalaYDireccion();
    actualizarPosicionVisual();

    pasoCiclo_   = 0;
    tiempoFrame_ = 0.f;

    mostrarFrame(0);
}

void Npc::ponerHojaDireccional(const sf::Texture& hoja, int filas, int columnas)
{
    const sf::Vector2u t = hoja.getSize();
    if (filas < 1 || columnas < 1 || t.x == 0 || t.y == 0)
        return;

    usaHojaDireccional_ = true;
    filasHoja_          = filas;
    columnasHoja_       = columnas;
    anchoFrame_         = static_cast<int>(t.x) / columnas;
    altoFrame_          = static_cast<int>(t.y) / filas;
    direccionSprite_    = DireccionSprite::Frente;
    columnaAnim_        = COL_REPOSO;
    tiempoFrame_        = 0.f;

    sprite_.emplace(hoja);
    escalaBase_   = ALTO_IMAGEN_HOJA / static_cast<float>(altoFrame_);
    tieneTextura_ = true;

    sprite_->setOrigin(sf::Vector2f(static_cast<float>(anchoFrame_) / 2.f,
                                    static_cast<float>(altoFrame_)));
    aplicarEscalaYDireccion();
    actualizarPosicionVisual();
    mostrarFrameDireccional(DireccionSprite::Frente, COL_REPOSO);
}

void Npc::ponerEscalaExtra(float factor)
{
    escalaExtra_ = std::max(0.25f, factor);
    aplicarEscalaYDireccion();
}

void Npc::configurarPatrulla(float xMin,
                             float xMax,
                             float velocidadPxPorSeg,
                             float segundosDeFrente,
                             float distanciaTramo)
{
    if (xMax < xMin)
        std::swap(xMin, xMax);

    movimientoLibre_  = false;
    patrullaXMin_     = xMin;
    patrullaXMax_     = xMax;
    velocidadPatrulla_ = std::max(1.f, velocidadPxPorSeg);
    duracionFrente_   = std::max(0.1f, segundosDeFrente);
    distanciaTramo_   = std::max(4.f, distanciaTramo);
    recorridoTramo_   = 0.f;
    tiempoFrente_     = 0.f;

    if (patrullaXMax_ > patrullaXMin_)
    {
        const float xActual = posicionRect(cuerpo_).x;
        const float xClamped = std::clamp(xActual, patrullaXMin_, patrullaXMax_);
        if (xClamped != xActual)
        {
            const sf::Vector2f pos = posicionRect(cuerpo_);
            const sf::Vector2f tam = tamanoRect(cuerpo_);
            cuerpo_ = crearRect(xClamped, pos.y, tam.x, tam.y);
            actualizarPosicionVisual();
        }

        estadoPatrulla_ = EstadoPatrulla::Caminando;
        direccionX_     = (xClamped + distanciaTramo_ <= patrullaXMax_) ? 1 : -1;
        direccionSprite_ = (direccionX_ < 0) ? DireccionSprite::Izquierda : DireccionSprite::Derecha;
        aplicarEscalaYDireccion();
    }
    else
    {
        estadoPatrulla_ = EstadoPatrulla::Quieto;
        direccionX_     = 1;
        direccionSprite_ = DireccionSprite::Frente;
        aplicarEscalaYDireccion();
    }
}

void Npc::configurarMovimientoLibre(const sf::FloatRect& limitesEscena,
                                    float velocidadPxPorSeg,
                                    float segundosPausa,
                                    float distanciaTramo)
{
    movimientoLibre_     = true;
    estadoPatrulla_      = EstadoPatrulla::Quieto;
    limitesMovimiento_   = limitesEscena;
    velocidadLibre_      = std::max(1.f, velocidadPxPorSeg);
    duracionPausaLibre_  = std::max(0.1f, segundosPausa);
    distanciaTramoLibre_ = std::max(8.f, distanciaTramo);
    recorridoLibre_      = 0.f;
    tiempoPausaLibre_    = 0.f;
    enPausaLibre_        = false;

    elegirNuevoRumboLibre();
}

void Npc::elegirNuevoRumboLibre()
{
    constexpr float diag = 0.70710678f;
    const std::array<sf::Vector2f, 8> rumbos = {
        sf::Vector2f( 0.f,  1.f),
        sf::Vector2f(-1.f,  0.f),
        sf::Vector2f( 0.f, -1.f),
        sf::Vector2f( 1.f,  0.f),
        sf::Vector2f(-diag,  diag),
        sf::Vector2f( diag,  diag),
        sf::Vector2f(-diag, -diag),
        sf::Vector2f( diag, -diag)
    };

    semillaLibre_ = semillaLibre_ * 1664525u + 1013904223u;
    const int idx = static_cast<int>(semillaLibre_ % rumbos.size());

    vectorMovimiento_ = rumbos[idx];
    direccionSprite_  = direccionDesdeVector(vectorMovimiento_);
    recorridoLibre_   = 0.f;
    enPausaLibre_     = false;
    aplicarEscalaYDireccion();
}

bool Npc::puedeOcupar(const sf::FloatRect& candidato,
                      const std::vector<sf::RectangleShape>& obstaculos,
                      const sf::FloatRect* cuerpoJugador) const
{
    const sf::FloatRect piesCandidato = hitboxPiesParaCuerpo(candidato);

    if (!rectanguloDentro(piesCandidato, limitesMovimiento_))
        return false;

    for (const sf::RectangleShape& obs : obstaculos)
    {
        if (interseca(piesCandidato, obs.getGlobalBounds()))
            return false;
    }

    if (cuerpoJugador != nullptr && interseca(piesCandidato, *cuerpoJugador))
        return false;

    return true;
}

void Npc::aplicarEscalaYDireccion()
{
    if (!sprite_ || !tieneTextura_)
        return;

    const float escalaTotal = escalaBase_ * escalaExtra_;

    if (usaHojaDireccional_)
    {
        sprite_->setScale(sf::Vector2f(escalaTotal, escalaTotal));
        return;
    }

    const float signoX = (estadoPatrulla_ == EstadoPatrulla::Caminando && direccionX_ < 0)
                             ? -escalaTotal
                             : escalaTotal;
    sprite_->setScale(sf::Vector2f(signoX, escalaTotal));
}

void Npc::actualizarPosicionVisual()
{
    const sf::Vector2f pos = posicionRect(cuerpo_);
    const sf::Vector2f tam = tamanoRect(cuerpo_);

    forma_.setPosition(pos);
    ponerArea(areaDeDialogo(cuerpo_));

    if (sprite_ && tieneTextura_)
    {
        sprite_->setPosition(sf::Vector2f(pos.x + tam.x / 2.f, pos.y + tam.y));
    }
}

void Npc::mostrarFrame(int indice)
{
    if (!sprite_)
        return;

    sprite_->setTextureRect(sf::IntRect(
        sf::Vector2i(indice * anchoFrame_, 0),
        sf::Vector2i(anchoFrame_, altoFrame_)));
}

void Npc::mostrarFrameDireccional(DireccionSprite dir, int columna)
{
    if (!sprite_ || !usaHojaDireccional_)
        return;

    int fila = FILA_FRENTE;
    switch (dir)
    {
    case DireccionSprite::Frente:    fila = FILA_FRENTE;    break;
    case DireccionSprite::Izquierda: fila = FILA_IZQUIERDA; break;
    case DireccionSprite::Espalda:   fila = FILA_ESPALDA;   break;
    case DireccionSprite::Derecha:   fila = FILA_DERECHA;   break;
    }

    fila = std::clamp(fila, 0, std::max(0, filasHoja_ - 1));
    columna = std::clamp(columna, 0, std::max(0, columnasHoja_ - 1));

    sprite_->setTextureRect(sf::IntRect(
        sf::Vector2i(columna * anchoFrame_, fila * altoFrame_),
        sf::Vector2i(anchoFrame_, altoFrame_)));
}

void Npc::actualizar(float dt)
{
    static const std::vector<sf::RectangleShape> sinObstaculos;
    actualizar(dt, sinObstaculos, nullptr);
}

void Npc::actualizar(float dt,
                     const std::vector<sf::RectangleShape>& obstaculos,
                     const sf::FloatRect* cuerpoJugador)
{
    if (dt <= 0.f)
        return;

    bool estaCaminando = false;

    if (movimientoLibre_)
    {
        constexpr float diag = 0.70710678f;
        const std::array<sf::Vector2f, 8> rumbos = {
            sf::Vector2f( 0.f,  1.f),
            sf::Vector2f(-1.f,  0.f),
            sf::Vector2f( 0.f, -1.f),
            sf::Vector2f( 1.f,  0.f),
            sf::Vector2f(-diag,  diag),
            sf::Vector2f( diag,  diag),
            sf::Vector2f(-diag, -diag),
            sf::Vector2f( diag, -diag)
        };

        const sf::Vector2f posAntes = posicionRect(cuerpo_);

        if (enPausaLibre_)
        {
            estaCaminando = false;
            direccionSprite_ = DireccionSprite::Frente;
            tiempoPausaLibre_ += dt;
            if (tiempoPausaLibre_ >= duracionPausaLibre_)
            {
                tiempoPausaLibre_ = 0.f;

                semillaLibre_ = semillaLibre_ * 1664525u + 1013904223u;
                const int inicio = static_cast<int>(semillaLibre_ % rumbos.size());
                bool encontro = false;

                for (int offset = 0; offset < static_cast<int>(rumbos.size()); ++offset)
                {
                    const int idx = (inicio + offset) % static_cast<int>(rumbos.size());
                    const sf::Vector2f dir = rumbos[idx];
                    const sf::FloatRect pruebaCorta = cuerpoDesplazado(cuerpo_, dir.x * 2.f, dir.y * 2.f);

                    if (puedeOcupar(pruebaCorta, obstaculos, cuerpoJugador))
                    {
                        vectorMovimiento_ = dir;
                        direccionSprite_  = direccionDesdeVector(dir);
                        recorridoLibre_   = 0.f;
                        enPausaLibre_     = false;
                        columnaAnim_      = 0;
                        tiempoFrame_      = 0.f;
                        aplicarEscalaYDireccion();
                        encontro = true;
                        break;
                    }
                }

                if (!encontro)
                {
                    elegirNuevoRumboLibre();
                }
            }
        }
        else
        {
            const float paso = velocidadLibre_ * dt;
            float dx = vectorMovimiento_.x * paso;
            float dy = vectorMovimiento_.y * paso;

            sf::FloatRect cuerpoActual = cuerpo_;
            bool avanzoEnEstePaso = false;

            const sf::FloatRect ambos = cuerpoDesplazado(cuerpoActual, dx, dy);
            if (puedeOcupar(ambos, obstaculos, cuerpoJugador))
            {
                cuerpoActual = ambos;
                avanzoEnEstePaso = true;
            }
            else
            {
                // Deslizar por ejes (igual que Personaje) cuando choca en diagonal o con una esquina.
                if (dx != 0.f)
                {
                    const sf::FloatRect soloX = cuerpoDesplazado(cuerpoActual, dx, 0.f);
                    if (puedeOcupar(soloX, obstaculos, cuerpoJugador))
                    {
                        cuerpoActual = soloX;
                        avanzoEnEstePaso = true;
                    }
                }

                if (dy != 0.f)
                {
                    const sf::FloatRect soloY = cuerpoDesplazado(cuerpoActual, 0.f, dy);
                    if (puedeOcupar(soloY, obstaculos, cuerpoJugador))
                    {
                        cuerpoActual = soloY;
                        avanzoEnEstePaso = true;
                    }
                }
            }

            if (avanzoEnEstePaso)
            {
                cuerpo_ = cuerpoActual;
                const sf::Vector2f posDespues = posicionRect(cuerpo_);
                const float recorridoReal = std::hypot(posDespues.x - posAntes.x, posDespues.y - posAntes.y);
                recorridoLibre_ += recorridoReal;
                estaCaminando = (recorridoReal > 0.001f);
                actualizarPosicionVisual();

                const float tramoActual = distanciaTramoLibre_ *
                    (0.75f + 0.5f * static_cast<float>((semillaLibre_ >> 8) % 100u) / 100.f);

                if (recorridoLibre_ >= tramoActual)
                {
                    recorridoLibre_ = 0.f;
                    tiempoPausaLibre_ = 0.f;
                    enPausaLibre_ = true;
                    estaCaminando = false;
                    direccionSprite_ = DireccionSprite::Frente;
                    columnaAnim_ = COL_REPOSO;
                    tiempoFrame_ = 0.f;
                }
            }
            else
            {
                semillaLibre_ = semillaLibre_ * 1664525u + 1013904223u;
                const int inicio = static_cast<int>(semillaLibre_ % rumbos.size());
                bool giroExitoso = false;

                for (int offset = 0; offset < static_cast<int>(rumbos.size()); ++offset)
                {
                    const int idx = (inicio + offset) % static_cast<int>(rumbos.size());
                    const sf::Vector2f dir = rumbos[idx];
                    const float pDir = std::max(2.f, paso);
                    const sf::FloatRect prueba = cuerpoDesplazado(cuerpo_, dir.x * pDir, dir.y * pDir);

                    if (puedeOcupar(prueba, obstaculos, cuerpoJugador))
                    {
                        vectorMovimiento_ = dir;
                        direccionSprite_  = direccionDesdeVector(dir);
                        cuerpo_           = prueba;
                        recorridoLibre_   = pDir;
                        enPausaLibre_     = false;
                        estaCaminando     = true;
                        actualizarPosicionVisual();
                        aplicarEscalaYDireccion();
                        giroExitoso = true;
                        break;
                    }
                }

                if (!giroExitoso)
                {
                    recorridoLibre_ = 0.f;
                    tiempoPausaLibre_ = 0.f;
                    enPausaLibre_ = true;
                    estaCaminando = false;
                    direccionSprite_ = DireccionSprite::Frente;
                    columnaAnim_ = COL_REPOSO;
                    tiempoFrame_ = 0.f;
                }
            }
        }
    }
    else if (estadoPatrulla_ == EstadoPatrulla::Caminando)
    {
        sf::Vector2f pos = posicionRect(cuerpo_);
        const sf::Vector2f tam = tamanoRect(cuerpo_);

        const float deltaX = static_cast<float>(direccionX_) * velocidadPatrulla_ * dt;
        float nuevoX = pos.x + deltaX;
        bool llegoAlLimite = false;

        if (nuevoX <= patrullaXMin_)
        {
            nuevoX = patrullaXMin_;
            llegoAlLimite = true;
        }
        else if (nuevoX >= patrullaXMax_)
        {
            nuevoX = patrullaXMax_;
            llegoAlLimite = true;
        }

        const sf::FloatRect candidato = crearRect(nuevoX, pos.y, tam.x, tam.y);
        if (!puedeOcupar(candidato, obstaculos, cuerpoJugador))
        {
            llegoAlLimite = true;
            nuevoX = pos.x;
        }

        const float avanzado = std::abs(nuevoX - pos.x);
        recorridoTramo_ += avanzado;
        pos.x = nuevoX;
        cuerpo_ = crearRect(pos.x, pos.y, tam.x, tam.y);
        estaCaminando = (avanzado > 0.f);
        actualizarPosicionVisual();

        if (llegoAlLimite || recorridoTramo_ >= distanciaTramo_)
        {
            recorridoTramo_ = 0.f;
            tiempoFrente_   = 0.f;
            estadoPatrulla_ = EstadoPatrulla::DeFrente;
            direccionSprite_ = DireccionSprite::Frente;
            aplicarEscalaYDireccion();
        }
        else
        {
            direccionSprite_ = (direccionX_ < 0) ? DireccionSprite::Izquierda : DireccionSprite::Derecha;
            aplicarEscalaYDireccion();
        }
    }
    else if (estadoPatrulla_ == EstadoPatrulla::DeFrente)
    {
        direccionSprite_ = DireccionSprite::Frente;
        tiempoFrente_ += dt;
        if (tiempoFrente_ >= duracionFrente_)
        {
            tiempoFrente_ = 0.f;
            estadoPatrulla_ = EstadoPatrulla::Caminando;

            const float xActual = posicionRect(cuerpo_).x;
            if (xActual <= patrullaXMin_ + 0.5f)
                direccionX_ = 1;
            else if (xActual >= patrullaXMax_ - 0.5f)
                direccionX_ = -1;
            else
                direccionX_ = -direccionX_;

            direccionSprite_ = (direccionX_ < 0) ? DireccionSprite::Izquierda : DireccionSprite::Derecha;
            aplicarEscalaYDireccion();
        }
    }

    if (!sprite_)
        return;

    if (usaHojaDireccional_)
    {
        if (estaCaminando)
        {
            const int totalCols = std::max(1, columnasHoja_);
            tiempoFrame_ += dt;
            if (tiempoFrame_ >= DURACION_PASO)
            {
                const int pasos = static_cast<int>(tiempoFrame_ / DURACION_PASO);
                tiempoFrame_ -= static_cast<float>(pasos) * DURACION_PASO;
                columnaAnim_ = (columnaAnim_ + pasos) % totalCols;
            }
            mostrarFrameDireccional(direccionSprite_, columnaAnim_);
        }
        else
        {
            columnaAnim_ = COL_REPOSO;
            tiempoFrame_ = 0.f;
            mostrarFrameDireccional(DireccionSprite::Frente, COL_REPOSO);
        }
        return;
    }

    if (framesIdle_ <= 1)
        return;

    tiempoFrame_ += dt;
    if (tiempoFrame_ < DURACION_FRAME)
        return;

    const int pasos = static_cast<int>(tiempoFrame_ / DURACION_FRAME);
    tiempoFrame_ -= static_cast<float>(pasos) * DURACION_FRAME;

    pasoCiclo_ = (pasoCiclo_ + pasos) % framesIdle_;

    mostrarFrame(pasoCiclo_);
}

void Npc::interactuar()
{
    if (alHablar_)
        alHablar_(idDialogo_);
}

float Npc::yPies() const
{
    return posicionRect(cuerpo_).y + tamanoRect(cuerpo_).y;
}

void Npc::dibujar(sf::RenderWindow& ventana, const sf::Font& fuente) const
{
    if (sprite_)
    {
        if (m_mostrarAviso)
        {
            sf::RenderStates estados;
            sf::Shader* shader = shaderContorno();
            if (shader != nullptr)
                estados.shader = shader;

            const float d  = GROSOR_CONTORNO;
            const float di = d * 0.7071f;
            const sf::Vector2f desfases[8] = {
                {-d, 0.f}, {d, 0.f}, {0.f, -d}, {0.f, d},
                {-di, -di}, {di, -di}, {-di, di}, {di, di}
            };

            for (const sf::Vector2f& desfase : desfases)
            {
                sf::Sprite contorno = *sprite_;
                contorno.move(desfase);
                if (shader == nullptr)
                    contorno.setColor(COLOR_CONTORNO);
                ventana.draw(contorno, estados);
            }
        }

        ventana.draw(*sprite_);
    }
    else
    {
        sf::RectangleShape forma = forma_;
        if (m_mostrarAviso)
        {
            forma.setOutlineColor(COLOR_CONTORNO);
            forma.setOutlineThickness(2.f);
        }
        ventana.draw(forma);
    }

    sf::Text texto = crearTexto(fuente, nombre_, 10 * ESCALA_TEXTO);
    texto.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
    texto.setFillColor(sf::Color::White);

    const sf::Vector2f posicion = posicionRect(cuerpo_);
    const sf::Vector2f tamano   = tamanoRect(cuerpo_);
    const sf::Vector2f tamanoTexto = tamanoRect(texto.getGlobalBounds());

    texto.setPosition(sf::Vector2f(
        posicion.x + (tamano.x - tamanoTexto.x) / 2.f,
        posicion.y + tamano.y + 4.f
    ));

    ventana.draw(texto);

    // No llamar a Interactuable::dibujar: ya dibujamos el contorno amarillo aquí
    // y el [E] arriba de la cabeza se dibuja desde EstadoExploracion.
}