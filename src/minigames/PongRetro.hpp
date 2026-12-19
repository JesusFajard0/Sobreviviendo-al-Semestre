#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include "minigames/Minijuego.hpp"

// Pong clasico, resolucion logica 640 x 360.
class PongRetro : public Minijuego
{
public:
    PongRetro(StateStack* pila, const sf::Font& fuente, AlTerminar alTerminar)
        : Minijuego(pila, "pc_prueba_1", std::move(alTerminar)),
          fuente_(fuente), rng_(std::random_device{}())
    {
        crtCargado_ = crt_.loadFromFile("assets/minijuegos/pong_crt.png");
        const std::array<const char*, 5> archivos{{
            "rebote.wav", "pared.wav", "punto.wav", "victoria.wav", "derrota.wav"}};
        for (std::size_t i = 0; i < archivos.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(
                std::string("assets/audio/minijuegos/pong_retro/") + archivos[i]))
                continue;
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(42.f);
        }
    }

    void handleEvent(const sf::Event& evento) override
    {
#if SFML_VERSION_MAJOR >= 3
        if (evento.is<sf::Event::FocusLost>()) { pausar(); pPresionada_ = false; return; }
        if (const auto* k = evento.getIf<sf::Event::KeyPressed>())
            tecla(k->code);
        if (const auto* k = evento.getIf<sf::Event::KeyReleased>())
            if (k->code == sf::Keyboard::Key::P) pPresionada_ = false;
#else
        if (evento.type == sf::Event::LostFocus) { pausar(); pPresionada_ = false; return; }
        if (evento.type == sf::Event::KeyPressed) tecla(evento.key.code);
        if (evento.type == sf::Event::KeyReleased &&
            evento.key.code == sf::Keyboard::Key::P) pPresionada_ = false;
#endif
    }

    void update(float dt) override
    {
        if (reportado_) return;
        dt = std::clamp(dt, 0.f, .08f);
        if (fase_ != Fase::Jugando && fase_ != Fase::Saque) return;
        using K = sf::Keyboard::Key;
        const bool arriba = sf::Keyboard::isKeyPressed(K::W) ||
                            sf::Keyboard::isKeyPressed(K::Up);
        const bool abajo = sf::Keyboard::isKeyPressed(K::S) ||
                           sf::Keyboard::isKeyPressed(K::Down);
        direccionJugador_ = static_cast<float>(abajo) - static_cast<float>(arriba);
        // Paso fijo: las colisiones no dependen de los FPS y la pelota
        // no puede atravesar la paleta durante un fotograma largo.
        acumulado_ += dt;
        while (acumulado_ >= PASO &&
               (fase_ == Fase::Jugando || fase_ == Fase::Saque))
        {
            acumulado_ -= PASO;
            simular(PASO);
        }
    }

    void draw(sf::RenderWindow& ventana) override
    {
        const sf::Color blanco(242, 242, 235);
        const sf::Color gris(164, 164, 157);
        caja(ventana, 0, 0, 640, 360, sf::Color(10, 10, 10));
        caja(ventana, 12, 12, 616, 336, sf::Color(21, 21, 21));
        caja(ventana, 19, 19, 602, 322, sf::Color(4, 4, 4));
        texto(ventana, "P O N G", 17, 320, 29, blanco);
        texto(ventana, "JUGADOR", 11, 245, 49, gris);
        texto(ventana, "CPU", 11, 395, 49, gris);
        digito(ventana, puntosJugador_, 245, 76);
        digito(ventana, puntosCPU_, 395, 76);
        caja(ventana, 30, ARRIBA-2, 580, 2, gris);
        caja(ventana, 30, ABAJO, 580, 2, gris);
        for (float y = ARRIBA + 4; y < ABAJO - 4; y += 13)
            caja(ventana, 319, y, 2, 7, sf::Color(115, 115, 115));
        caja(ventana, XJ, yJugador_-ALTO/2, ANCHO, ALTO, blanco);
        caja(ventana, XC, yCPU_-ALTO/2, ANCHO, ALTO, blanco);
        caja(ventana, pelota_.x-RADIO-2, pelota_.y-RADIO-2,
             2*RADIO+4, 2*RADIO+4, sf::Color(70,70,68));
        caja(ventana, pelota_.x-RADIO, pelota_.y-RADIO,
             2*RADIO, 2*RADIO, blanco);
        texto(ventana,
              puedeCancelarConEscape()
                  ? "W/S o FLECHAS   |   P: PAUSA   |   ESC: SALIR"
                  : "W/S o FLECHAS   |   P: PAUSA",
              11, 320, 328, gris);

        if (fase_ == Fase::Portada)
            panel(ventana, "PONG RETRO", "Primero en llegar a 7 puntos", "ESPACIO para empezar");
        else if (fase_ == Fase::Saque)
            texto(ventana, "SAQUE", 14, 320, 113, gris);
        else if (fase_ == Fase::Pausa)
            panel(ventana, "PAUSA", "Partida detenida", "P o ESPACIO para continuar");
        else if (fase_ == Fase::Resultado)
            panel(ventana, puntosJugador_ == META ? "VICTORIA" : "DERROTA",
                  std::to_string(puntosJugador_) + " - " + std::to_string(puntosCPU_),
                  "ESPACIO / ENTER para volver");

        if (crtCargado_)
        {
#if SFML_VERSION_MAJOR >= 3
            sf::Sprite capa(crt_);
#else
            sf::Sprite capa;
            capa.setTexture(crt_);
#endif
            ventana.draw(capa);
        }
        else
        {
            for (int y = 20; y < 341; y += 4)
                caja(ventana, 20, static_cast<float>(y), 600, 1, sf::Color(0,0,0,32));
        }
    }

private:
    enum class Fase { Portada, Saque, Jugando, Pausa, Resultado };
    enum Sonido : std::size_t { Rebote, Pared, Punto, Victoria, Derrota };
    static constexpr int META = 7;
    static constexpr float ARRIBA = 113.f, ABAJO = 310.f;
    static constexpr float XJ = 46.f, XC = 586.f;
    static constexpr float ANCHO = 8.f, ALTO = 43.f, RADIO = 3.f;
    static constexpr float CENTRO = (ARRIBA+ABAJO)/2.f;
    static constexpr float PASO = 1.f/240.f;
    static constexpr float PI = 3.14159265358979323846f;

    const sf::Font& fuente_;
    std::mt19937 rng_;
    sf::Texture crt_;
    bool crtCargado_ = false;
    std::array<sf::SoundBuffer,5> buffers_;
    std::array<std::unique_ptr<sf::Sound>,5> sonidos_;
    Fase fase_ = Fase::Portada, anterior_ = Fase::Saque;
    int puntosJugador_ = 0, puntosCPU_ = 0;
    float yJugador_ = CENTRO, yCPU_ = CENTRO;
    sf::Vector2f pelota_{320.f, CENTRO}, velocidad_{0.f,0.f};
    float direccionJugador_ = 0, acumulado_ = 0, espera_ = 0;
    float reaccionCPU_ = 0, objetivoCPU_ = CENTRO;
    bool pPresionada_ = false, reportado_ = false;

    void sonido(Sonido s)
    {
        if (sonidos_[s]) sonidos_[s]->play();
    }
    void detenerSonidos()
    {
        for (auto& s : sonidos_)
            if (s) s->stop();
    }
    float azar(float a, float b)
    {
        return std::uniform_real_distribution<float>(a,b)(rng_);
    }
    void tecla(sf::Keyboard::Key k)
    {
        using K = sf::Keyboard::Key;
        if (reportado_) return;
        if (k == K::Escape)
        {
            if (fase_ == Fase::Resultado) { confirmar(); return; }
            if (!puedeCancelarConEscape()) return;
            reportado_ = true;
            detenerSonidos();
            finalizar(EstadoMinijuego::Cancelado, nota());
            return;
        }
        if (k == K::P && !pPresionada_)
        {
            pPresionada_ = true;
            if (fase_ == Fase::Pausa) fase_ = anterior_;
            else pausar();
            return;
        }
        if (k != K::Space && k != K::Enter) return;
        if (fase_ == Fase::Portada)
        {
            prepararSaque(azar(0,1) < .5f ? -1.f : 1.f);
        }
        else if (fase_ == Fase::Pausa) fase_ = anterior_;
        else if (fase_ == Fase::Resultado) confirmar();
    }
    void pausar()
    {
        if (fase_ == Fase::Jugando || fase_ == Fase::Saque)
        {
            anterior_ = fase_;
            fase_ = Fase::Pausa;
            acumulado_ = 0;
        }
    }
    int nota() const { return puntosJugador_*100/META; }
    void confirmar()
    {
        if (reportado_) return;
        reportado_ = true;
        detenerSonidos();
        finalizar(puntosJugador_ == META ? EstadoMinijuego::Completado
                                         : EstadoMinijuego::Fallido, nota());
    }
    void prepararSaque(float sentido)
    {
        pelota_ = {320.f, CENTRO};
        yJugador_ = yCPU_ = objetivoCPU_ = CENTRO;
        reaccionCPU_ = 0;
        const float angulo = azar(.16f,.52f) * (azar(0,1)<.5f ? -1.f : 1.f);
        velocidad_ = {sentido*220.f*std::cos(angulo),220.f*std::sin(angulo)};
        espera_ = .85f;
        fase_ = Fase::Saque;
    }
    static float limitarPaleta(float y)
    {
        return std::clamp(y, ARRIBA+ALTO/2, ABAJO-ALTO/2);
    }
    void punto(bool jugador)
    {
        if (jugador) ++puntosJugador_; else ++puntosCPU_;
        if (puntosJugador_ == META || puntosCPU_ == META)
        {
            fase_ = Fase::Resultado;
            sonido(puntosJugador_ == META ? Victoria : Derrota);
        }
        else
        {
            sonido(Punto);
            // El siguiente saque va hacia quien acaba de perder el punto.
            prepararSaque(jugador ? 1.f : -1.f);
        }
    }
    void simular(float dt)
    {
        yJugador_ = limitarPaleta(yJugador_ + direccionJugador_*245.f*dt);
        if (fase_ == Fase::Saque)
        {
            espera_ -= dt;
            if (espera_ <= 0) fase_ = Fase::Jugando;
            return;
        }
        // CPU imperfecta: actualiza su objetivo con retraso, tiene error
        // de seguimiento y una velocidad inferior a la del jugador.
        reaccionCPU_ -= dt;
        if (reaccionCPU_ <= 0)
        {
            reaccionCPU_ = .16f;
            objetivoCPU_ = velocidad_.x > 0 ? pelota_.y + azar(-13.f,13.f) : CENTRO;
        }
        const float velocidadCPU = 150.f + 5.f*puntosJugador_;
        const float diferencia = objetivoCPU_ - yCPU_;
        if (std::abs(diferencia) > 3.f)
            yCPU_ = limitarPaleta(yCPU_ + std::clamp(diferencia,-velocidadCPU*dt,velocidadCPU*dt));

        const sf::Vector2f previa = pelota_;
        pelota_ += velocidad_*dt;
        if (pelota_.y < ARRIBA+RADIO)
        {
            pelota_.y = 2*(ARRIBA+RADIO)-pelota_.y;
            velocidad_.y = std::abs(velocidad_.y); sonido(Pared);
        }
        else if (pelota_.y > ABAJO-RADIO)
        {
            pelota_.y = 2*(ABAJO-RADIO)-pelota_.y;
            velocidad_.y = -std::abs(velocidad_.y); sonido(Pared);
        }
        const float caraJ = XJ+ANCHO+RADIO;
        const float caraC = XC-RADIO;
        if (velocidad_.x < 0 && previa.x >= caraJ && pelota_.x <= caraJ &&
            std::abs(pelota_.y-yJugador_) <= ALTO/2+RADIO)
        {
            pelota_.x = caraJ;
            rebotar(yJugador_,1.f);
        }
        else if (velocidad_.x > 0 && previa.x <= caraC && pelota_.x >= caraC &&
                 std::abs(pelota_.y-yCPU_) <= ALTO/2+RADIO)
        {
            pelota_.x = caraC;
            rebotar(yCPU_,-1.f);
        }
        if (pelota_.x < 23.f) punto(false);
        else if (pelota_.x > 617.f) punto(true);
    }
    void rebotar(float centroPaleta, float sentido)
    {
        const float impacto = std::clamp((pelota_.y-centroPaleta)/(ALTO/2),-1.f,1.f);
        const float angulo = impacto*(PI/3.f);
        const float rapidez = std::min(440.f,std::hypot(velocidad_.x,velocidad_.y)*1.075f);
        velocidad_ = {sentido*rapidez*std::cos(angulo),rapidez*std::sin(angulo)};
        sonido(Rebote);
    }
    static void caja(sf::RenderWindow& v, float x,float y,float w,float h,sf::Color c)
    {
        sf::RectangleShape r({w,h}); r.setPosition({x,y}); r.setFillColor(c); v.draw(r);
    }
    void texto(sf::RenderWindow& v,const std::string& s,unsigned tam,float x,float y,sf::Color c)
    {
#if SFML_VERSION_MAJOR >= 3
        sf::Text t(fuente_,s,tam);
#else
        sf::Text t(s,fuente_,tam);
#endif
        const auto b = t.getLocalBounds();
#if SFML_VERSION_MAJOR >= 3
        t.setOrigin({b.position.x+b.size.x/2,b.position.y+b.size.y/2});
#else
        t.setOrigin({b.left+b.width/2,b.top+b.height/2});
#endif
        t.setPosition({x,y}); t.setFillColor(c); v.draw(t);
    }
    static void digito(sf::RenderWindow& v,int n,float cx,float cy)
    {
        // Marcador pixelado 3 x 5: solo se necesitan digitos 0 a 7.
        static const char* mapas[] = {"111101101101111","010110010010111",
            "111001111100111","111001111001111","101101111001001",
            "111100111001111","111100111101111","111001001001001"};
        const int idx = std::clamp(n, 0, 7);
        for (int i=0;i<15;++i)
            if (mapas[idx][i]=='1') caja(v,cx-12+(i%3)*8,cy-20+(i/3)*8,8,8,sf::Color(242,242,235));
    }
    void panel(sf::RenderWindow& v,const std::string& titulo,const std::string& linea,const std::string& ayuda)
    {
        caja(v,126,151,388,122,sf::Color(180,180,180));
        caja(v,128,153,384,118,sf::Color(8,8,8));
        texto(v,titulo,26,320,179,sf::Color::White);
        texto(v,linea,14,320,211,sf::Color(200,200,200));
        texto(v,ayuda,12,320,244,sf::Color::White);
    }
};
 