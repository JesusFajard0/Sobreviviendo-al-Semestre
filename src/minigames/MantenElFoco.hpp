#pragma once

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "core/CompatSFML.hpp"
#include "minigames/Minijuego.hpp"

// S2-8: minijuego generico de estudio.
// Resolucion logica: 640x360. Usa el mismo contrato de MataLaIntegral.
class MantenElFoco : public Minijuego
{
public:
    MantenElFoco(StateStack* pila, const sf::Font& fuente, AlTerminar alTerminar)
        : Minijuego(pila, "estudio_generico_1", std::move(alTerminar)),
          fuente_(fuente), azar_(std::random_device{}())
    {
        fondoCargado_ = fondo_.loadFromFile("assets/minijuegos/foco_fondo.png");
        if (!fondoCargado_)
            std::cerr << "[MantenElFoco] Falta foco_fondo.png\n";

        const std::string carpeta = "assets/audio/minijuegos/foco/";
        const std::array<std::string, 9> nombres = {{
            "enfocar_bien.wav", "enfocar_perfecto.wav", "error.wav",
            "aviso.wav", "disipar.wav", "distraccion_vencida.wav",
            "inicio.wav", "victoria.wav", "derrota.wav"
        }};

        for (std::size_t i = 0; i < nombres.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(carpeta + nombres[i]))
            {
                std::cerr << "[MantenElFoco] Falta " << nombres[i] << '\n';
                continue;
            }
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i == 3 ? 45.f : 67.f);
        }

        musicaCargada_ = musica_.openFromFile(carpeta + "foco_ambiente.ogg");
        if (musicaCargada_)
        {
#if SFML_VERSION_MAJOR >= 3
            musica_.setLooping(true);
#else
            musica_.setLoop(true);
#endif
            musica_.setVolume(32.f);
        }
    }

    void handleEvent(const sf::Event& evento) override
    {
#if SFML_VERSION_MAJOR >= 3
        if (evento.is<sf::Event::FocusLost>())
        {
            pausarJuego();
            pAbajo_ = false;
            return;
        }
        if (const auto* t = evento.getIf<sf::Event::KeyPressed>())
        {
            const auto k = t->code;
            if (k == sf::Keyboard::Key::Escape)
            {
                if (puedeCancelarConEscape() || fase_ == Fase::Resultados)
                    salir();
                return;
            }
            if (k == sf::Keyboard::Key::P && !pAbajo_)
            {
                pAbajo_ = true;
                alternarPausaJuego();
                return;
            }
            if (pausado_)
            {
                if (k == sf::Keyboard::Key::Enter ||
                    k == sf::Keyboard::Key::Space)
                    reanudarJuego();
                return;
            }
            if (fase_ != Fase::Jugando)
            {
                if (k == sf::Keyboard::Key::Enter ||
                    k == sf::Keyboard::Key::Space) confirmar();
                return;
            }
            if (k == sf::Keyboard::Key::Space) { enfocar(); return; }
            if (k == sf::Keyboard::Key::Num1 || k == sf::Keyboard::Key::Numpad1) quitarDistraccion(0);
            if (k == sf::Keyboard::Key::Num2 || k == sf::Keyboard::Key::Numpad2) quitarDistraccion(1);
            if (k == sf::Keyboard::Key::Num3 || k == sf::Keyboard::Key::Numpad3) quitarDistraccion(2);
            if (k == sf::Keyboard::Key::Num4 || k == sf::Keyboard::Key::Numpad4) quitarDistraccion(3);
        }
        if (const auto* t = evento.getIf<sf::Event::KeyReleased>())
        {
            if (t->code == sf::Keyboard::Key::P)
                pAbajo_ = false;
        }
        if (const auto* r = evento.getIf<sf::Event::MouseButtonPressed>())
            if (r->button == sf::Mouse::Button::Left) clic(r->position);
#else
        if (evento.type == sf::Event::LostFocus)
        {
            pausarJuego();
            pAbajo_ = false;
            return;
        }
        if (evento.type == sf::Event::KeyPressed)
        {
            const auto t = evento.key.code;
            if (t == sf::Keyboard::Escape)
            {
                if (puedeCancelarConEscape() || fase_ == Fase::Resultados)
                    salir();
                return;
            }
            if (t == sf::Keyboard::P && !pAbajo_)
            {
                pAbajo_ = true;
                alternarPausaJuego();
                return;
            }
            if (pausado_)
            {
                if (t == sf::Keyboard::Return || t == sf::Keyboard::Space)
                    reanudarJuego();
                return;
            }
            if (fase_ != Fase::Jugando)
            {
                if (t == sf::Keyboard::Return || t == sf::Keyboard::Space) confirmar();
                return;
            }
            if (t == sf::Keyboard::Space) { enfocar(); return; }
            if (t == sf::Keyboard::Num1 || t == sf::Keyboard::Numpad1) quitarDistraccion(0);
            if (t == sf::Keyboard::Num2 || t == sf::Keyboard::Numpad2) quitarDistraccion(1);
            if (t == sf::Keyboard::Num3 || t == sf::Keyboard::Numpad3) quitarDistraccion(2);
            if (t == sf::Keyboard::Num4 || t == sf::Keyboard::Numpad4) quitarDistraccion(3);
        }
        if (evento.type == sf::Event::KeyReleased &&
            evento.key.code == sf::Keyboard::P)
        {
            pAbajo_ = false;
        }
        if (evento.type == sf::Event::MouseButtonPressed &&
            evento.mouseButton.button == sf::Mouse::Left)
            clic({evento.mouseButton.x, evento.mouseButton.y});
#endif
    }

    void update(float dt) override
    {
        dt = std::clamp(dt, 0.f, 0.10f);
        if (pausado_) return;

        pulsoVisual_ += dt;
        if (fase_ != Fase::Jugando) return;

        restante_ = std::max(0.f, restante_ - dt);
        const float progreso = 1.f - restante_ / DURACION;
        const float velocidad = 0.62f + progreso * 0.30f;
        marcador_ = 0.5f + 0.485f * std::sin(pulsoVisual_ * 6.2831853f * velocidad);
        objetivo_ = 0.5f + 0.24f * std::sin(pulsoVisual_ * 0.65f + 0.8f);
        margen_ = 0.105f - 0.038f * progreso; // Se estrecha gradualmente.

        enfriamiento_ = std::max(0.f, enfriamiento_ - dt);
        brillo_ = std::max(0.f, brillo_ - dt * 2.6f);
        temblor_ = std::max(0.f, temblor_ - dt * 3.f);
        mensajeTiempo_ = std::max(0.f, mensajeTiempo_ - dt);

        foco_ = std::max(0.f, foco_ - dt * 0.14f);
        siguienteAviso_ -= dt;
        if (siguienteAviso_ <= 0.f)
        {
            crearDistraccion();
            siguienteAviso_ = 5.7f - 1.1f * progreso;
        }
        for (auto& d : distracciones_)
        {
            if (!d.activa) continue;
            d.tiempo -= dt;
            if (d.tiempo <= 0.f)
            {
                d.activa = false;
                foco_ = std::max(0.f, foco_ - 11.f);
                combo_ = 0;
                fallo_++;
                temblor_ = 0.55f;
                avisoTexto_ = "DISTRACCION! -11";
                mensajeTiempo_ = 1.2f;
                sonar(5);
            }
        }
        for (auto& p : particulas_)
        {
            p.vida -= dt;
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            p.vy += 25.f * dt;
        }
        particulas_.erase(
            std::remove_if(particulas_.begin(), particulas_.end(),
                           [](const Particula& p) { return p.vida <= 0.f; }),
            particulas_.end());

        if (restante_ <= 0.f) terminar();
    }

    void draw(sf::RenderWindow& ventana) override
    {
        ventana_ = &ventana;
        vista_ = ventana.getView();

        if (fondoCargado_)
        {
#if SFML_VERSION_MAJOR >= 3
            sf::Sprite fondo(fondo_);
#else
            sf::Sprite fondo;
            fondo.setTexture(fondo_);
#endif
            ventana.draw(fondo);
        }
        else rect(ventana, 0.f, 0.f, 640.f, 360.f, sf::Color(20, 23, 55));

        // Capa sutil para que el texto destaque sobre el pixel art.
        rect(ventana, 136.f, 61.f, 368.f, 228.f, sf::Color(13, 17, 44, 110));
        texto(ventana, "MANTEN EL FOCO", 21, 320.f, 67.f,
              sf::Color(255, 219, 163), true);
        rect(ventana, 211.f, 96.f, 218.f, 2.f, sf::Color(220, 174, 104));

        texto(ventana, "CONCENTRACION", 11, 190.f, 105.f,
              sf::Color(187, 222, 242), true);
        texto(ventana, "TIEMPO", 11, 454.f, 105.f,
              sf::Color(187, 222, 242), true);
        texto(ventana, std::to_string(static_cast<int>(std::round(foco_))) + "/100",
              17, 190.f, 120.f, sf::Color(145, 236, 199), true);
        texto(ventana, std::to_string(static_cast<int>(std::ceil(restante_))) + "s",
              17, 454.f, 120.f, sf::Color(255, 217, 166), true);
        texto(ventana, "COMBO x" + std::to_string(combo_), 11, 320.f, 118.f,
              sf::Color(238, 205, 255), true);

        // Carril de concentracion: zona verde y cursor oscilante.
        rect(ventana, 169.f, 154.f, 302.f, 42.f, sf::Color(5, 9, 32));
        rect(ventana, 174.f, 159.f, 292.f, 32.f, sf::Color(43, 45, 84));
        const float extremoX = 183.f, ancho = 274.f;
        const float centroObjetivo = extremoX + objetivo_ * ancho;
        const float radio = margen_ * ancho;
        rect(ventana, centroObjetivo - radio - 3.f, 157.f, radio * 2.f + 6.f,
             36.f, sf::Color(72, 224, 175, 70));
        rect(ventana, centroObjetivo - radio, 159.f, radio * 2.f, 32.f,
             sf::Color(68, 184, 154, 165));
        rect(ventana, centroObjetivo - 4.f, 159.f, 8.f, 32.f,
             sf::Color(166, 255, 224, 195));

        const float cursorX = extremoX + marcador_ * ancho;
        rect(ventana, cursorX - 3.f, 150.f, 6.f, 49.f,
             sf::Color(255, 231, 151));
        rect(ventana, cursorX - 1.f, 148.f, 2.f, 52.f, sf::Color::White);
        if (brillo_ > 0.f)
            rect(ventana, 174.f, 159.f, 292.f, 32.f,
                 sf::Color(113, 241, 193,
                    static_cast<std::uint8_t>(brillo_ * 75.f)));
        if (temblor_ > 0.f)
            rect(ventana, 169.f, 154.f, 302.f, 4.f,
                 sf::Color(244, 94, 123,
                    static_cast<std::uint8_t>(temblor_ * 250.f)));

        texto(ventana, "ESPACIO O CLIC EN LA BARRA", 10, 320.f, 199.f,
              sf::Color(210, 217, 242), true);

        // Cuatro notificaciones que pueden cerrarse con 1..4 o clic.
        for (int i = 0; i < 4; ++i) dibujarDistraccion(ventana, i);

        texto(ventana, "1-4 O CLIC: CIERRA LAS DISTRACCIONES", 10,
              320.f, 243.f, sf::Color(210, 217, 242), true);

        // Barra de progreso de enfoque (la nota final).
        rect(ventana, 170.f, 263.f, 300.f, 12.f, sf::Color(12, 17, 42));
        rect(ventana, 173.f, 266.f, 294.f, 6.f, sf::Color(56, 61, 94));
        rect(ventana, 173.f, 266.f, 294.f * foco_ / 100.f, 6.f,
             foco_ >= 70.f ? sf::Color(120, 241, 177) : sf::Color(246, 192, 106));
        rect(ventana, 173.f + 294.f * 0.70f, 263.f, 2.f, 12.f,
             sf::Color(255, 242, 206));
        texto(ventana, "META: 70 PUNTOS", 11, 320.f, 278.f,
              sf::Color(236, 222, 185), true);

        for (const auto& p : particulas_)
            rect(ventana, p.x, p.y, p.tamano, p.tamano,
                 sf::Color(p.color.r, p.color.g, p.color.b,
                           static_cast<std::uint8_t>(210.f *
                               std::clamp(p.vida / 0.75f, 0.f, 1.f))));

        if (mensajeTiempo_ > 0.f && fase_ == Fase::Jugando && !pausado_)
            texto(ventana, avisoTexto_, 14, 320.f, 299.f,
                  temblor_ > 0.f ? sf::Color(255, 138, 151)
                                  : sf::Color(176, 255, 211), true);

        if (pausado_)
            panel(ventana, "PAUSA",
                  "Sesion de estudio detenida.\n"
                  "La musica y el temporizador estan en pausa.\n"
                  "P / ENTER / ESPACIO para continuar.\n" +
                  std::string(puedeCancelarConEscape()
                                  ? "ESC para salir (admin)."
                                  : "Completa la sesion para salir."),
                  "CONTINUAR");
        else if (fase_ == Fase::Instrucciones)
            panel(ventana, "MANTEN EL FOCO",
                  "Pulsa ESPACIO cuando la barra entre\n"
                  "en la zona verde. Cierra avisos con 1-4\n"
                  "o clic antes de que desaparezcan.\n"
                  "En 40 segundos consigue 70 puntos.",
                  "ENTER O CLIC PARA EMPEZAR");
        else if (fase_ == Fase::Resultados)
            panel(ventana, puntuacion_ >= NOTA_MINIMA
                    ? "ESTUDIO EFICIENTE!" : "ESTUDIO INEFICIENTE",
                  "Concentracion final: " + std::to_string(puntuacion_) + "/100\n"
                  "Aciertos precisos: " + std::to_string(perfectos_) +
                  "  |  Fallos: " + std::to_string(fallo_) + "\n"
                  "Distracciones cerradas: " + std::to_string(cerradas_) + "\n" +
                  (puntuacion_ >= NOTA_MINIMA
                      ? "APROBADO: ganaste conocimiento."
                      : "NO APROBADO: no ganaste conocimiento."),
                  "ENTER O CLIC PARA CONTINUAR");
    }

private:
    static constexpr float DURACION = 40.f;
    static constexpr int NOTA_MINIMA = 70;
    enum class Fase { Instrucciones, Jugando, Resultados };
    struct Distraccion { bool activa = false; float tiempo = 0.f; int tipo = 0; };
    struct Particula {
        float x = 0.f, y = 0.f, vx = 0.f, vy = 0.f;
        float vida = 0.f, tamano = 0.f;
        sf::Color color;
    };

    const sf::Font& fuente_;
    std::mt19937 azar_;
    sf::Texture fondo_;
    bool fondoCargado_ = false;
    sf::Music musica_;
    bool musicaCargada_ = false;
    std::array<sf::SoundBuffer, 9> buffers_;
    std::array<std::unique_ptr<sf::Sound>, 9> sonidos_;
    sf::RenderWindow* ventana_ = nullptr;
    sf::View vista_;
    bool pAbajo_ = false;
    Fase fase_ = Fase::Instrucciones;
    std::array<Distraccion, 4> distracciones_{};
    std::vector<Particula> particulas_;
    float foco_ = 0.f, restante_ = DURACION;
    float pulsoVisual_ = 0.f, marcador_ = 0.5f;
    float objetivo_ = 0.5f, margen_ = 0.105f;
    float siguienteAviso_ = 4.5f, enfriamiento_ = 0.f;
    float brillo_ = 0.f, temblor_ = 0.f, mensajeTiempo_ = 0.f;
    int combo_ = 0, perfectos_ = 0, fallo_ = 0, cerradas_ = 0;
    int puntuacion_ = 0;
    std::string avisoTexto_;

    void pausarJuego()
    {
        if (fase_ != Fase::Jugando || pausado_) return;
        pausado_ = true;
        if (musicaCargada_) musica_.pause();
    }

    void reanudarJuego()
    {
        if (!pausado_) return;
        pausado_ = false;
        if (musicaCargada_) musica_.play();
    }

    void alternarPausaJuego()
    {
        if (pausado_) reanudarJuego();
        else pausarJuego();
    }

    void sonar(int i)
    {
        if (sonidos_[i]) sonidos_[i]->play();
    }

    void comenzar()
    {
        pausado_ = false;
        foco_ = 0.f;
        restante_ = DURACION;
        pulsoVisual_ = 0.f;
        siguienteAviso_ = 4.5f;
        enfriamiento_ = 0.f;
        combo_ = perfectos_ = fallo_ = cerradas_ = 0;
        particulas_.clear();
        for (auto& d : distracciones_) d = Distraccion{};
        fase_ = Fase::Jugando;
        sonar(6);
        if (musicaCargada_) musica_.play();
    }

    void confirmar()
    {
        if (fase_ == Fase::Instrucciones) comenzar();
        else if (fase_ == Fase::Resultados)
        {
            pausado_ = false;
            musica_.stop();
            finalizar(puntuacion_ >= NOTA_MINIMA
                          ? EstadoMinijuego::Completado
                          : EstadoMinijuego::Fallido, puntuacion_);
        }
    }

    void salir()
    {
        pausado_ = false;
        musica_.stop();
        if (fase_ == Fase::Resultados) confirmar();
        else finalizar(EstadoMinijuego::Cancelado);
    }

    void terminar()
    {
        if (fase_ != Fase::Jugando) return;
        pausado_ = false;
        puntuacion_ = std::clamp(static_cast<int>(std::lround(foco_)), 0, 100);
        fase_ = Fase::Resultados;
        musica_.stop();
        sonar(puntuacion_ >= NOTA_MINIMA ? 7 : 8);
    }

    void decir(const std::string& mensaje, bool error = false)
    {
        avisoTexto_ = mensaje;
        mensajeTiempo_ = 1.25f;
        temblor_ = error ? 0.5f : 0.f;
    }

    void enfocar()
    {
        if (fase_ != Fase::Jugando || pausado_ || enfriamiento_ > 0.f) return;
        enfriamiento_ = 0.38f;
        const float distancia = std::fabs(marcador_ - objetivo_);
        if (distancia <= margen_)
        {
            const bool perfecto = distancia <= margen_ * 0.32f;
            ++combo_;
            if (perfecto) ++perfectos_;
            const int puntos = (perfecto ? 12 : 9) + std::min(4, combo_ - 1);
            foco_ = std::min(100.f, foco_ + static_cast<float>(puntos));
            brillo_ = perfecto ? 1.f : 0.65f;
            sonar(perfecto ? 1 : 0);
            decir(std::string(perfecto ? "PERFECTO +" : "BIEN +") +
                  std::to_string(puntos));
            explosionar(183.f + marcador_ * 274.f, 174.f);
        }
        else
        {
            foco_ = std::max(0.f, foco_ - 8.f);
            combo_ = 0;
            ++fallo_;
            sonar(2);
            decir("FUERA DE LA ZONA -8", true);
        }
    }

    void crearDistraccion()
    {
        std::array<int, 4> libres{};
        int cantidad = 0;
        for (int i = 0; i < 4; ++i)
            if (!distracciones_[i].activa) libres[cantidad++] = i;
        if (cantidad == 0) return;
        const int eleccion = std::uniform_int_distribution<int>(0, cantidad - 1)(azar_);
        const int posicion = libres[eleccion];
        distracciones_[posicion] = {true, 5.5f, posicion};
        sonar(3);
    }

    void quitarDistraccion(int i)
    {
        if (fase_ != Fase::Jugando || pausado_ || i < 0 || i >= 4 ||
            !distracciones_[i].activa) return;
        distracciones_[i].activa = false;
        ++cerradas_;
        foco_ = std::min(100.f, foco_ + 3.f);
        sonar(4);
        decir("DISTRACCION ELIMINADA +3");
        explosionar(155.f + 91.f * i, 220.f);
    }

    void clic(sf::Vector2i pixel)
    {
        if (!ventana_) return;
        const sf::Vector2f p = ventana_->mapPixelToCoords(pixel, vista_);
        if (pausado_)
        {
            if (p.x >= 194.f && p.x <= 446.f &&
                p.y >= 251.f && p.y <= 288.f) reanudarJuego();
            return;
        }
        if (fase_ != Fase::Jugando)
        {
            if (p.x >= 194.f && p.x <= 446.f &&
                p.y >= 251.f && p.y <= 288.f) confirmar();
            return;
        }
        for (int i = 0; i < 4; ++i)
        {
            const float x = 141.f + i * 91.f;
            if (distracciones_[i].activa && p.x >= x && p.x <= x + 85.f &&
                p.y >= 211.f && p.y <= 238.f)
            { quitarDistraccion(i); return; }
        }
        if (p.x >= 169.f && p.x <= 471.f && p.y >= 147.f && p.y <= 199.f)
            enfocar();
    }

    void explosionar(float x, float y)
    {
        constexpr float PI = 3.14159265f;
        for (int i = 0; i < 12; ++i)
        {
            const float angulo = 2.f * PI * static_cast<float>(i) / 12.f;
            const float velocidad = 19.f + static_cast<float>(i % 4) * 11.f;
            particulas_.push_back({x, y,
                std::cos(angulo) * velocidad, std::sin(angulo) * velocidad,
                0.75f, (i % 3 == 0 ? 3.f : 2.f),
                (i % 2 == 0 ? sf::Color(117, 241, 196)
                             : sf::Color(255, 213, 137))});
        }
    }

    static void rect(sf::RenderWindow& v, float x, float y,
                     float w, float h, sf::Color c)
    {
        sf::RectangleShape r({w, h});
        r.setPosition({x, y});
        r.setFillColor(c);
        v.draw(r);
    }

    void texto(sf::RenderWindow& v, const std::string& s, unsigned tam,
               float x, float y, sf::Color c, bool centrado = false)
    {
        sf::Text t = crearTexto(fuente_, s, tam);
        t.setFillColor(c);
        if (centrado) x -= anchoTexto(t) / 2.f;
        t.setPosition({x, y});
        v.draw(t);
    }

    void dibujarDistraccion(sf::RenderWindow& v, int i)
    {
        const float x = 141.f + i * 91.f, y = 211.f;
        const auto& d = distracciones_[i];
        if (!d.activa)
        {
            rect(v, x, y, 85.f, 27.f, sf::Color(18, 28, 52, 180));
            rect(v, x + 2.f, y + 2.f, 81.f, 2.f, sf::Color(63, 84, 109));
            texto(v, std::to_string(i + 1) + " LIBRE", 9,
                  x + 42.f, y + 9.f, sf::Color(117, 154, 170), true);
            return;
        }
        static const std::array<const char*, 4> nombres = {{
            "MENSAJES", "RED SOCIAL", "RUIDOS", "CANSANCIO"
        }};
        const sf::Color color = (d.tiempo < 2.f)
            ? sf::Color(242, 104, 132) : sf::Color(224, 159, 98);
        rect(v, x, y, 85.f, 27.f, sf::Color(63, 31, 61, 242));
        rect(v, x, y, 85.f, 3.f, color);
        texto(v, std::to_string(i + 1) + " " + nombres[i], 9,
              x + 42.f, y + 6.f, sf::Color(255, 231, 218), true);
        rect(v, x + 6.f, y + 21.f, 73.f, 3.f, sf::Color(91, 61, 90));
        rect(v, x + 6.f, y + 21.f, 73.f * std::clamp(d.tiempo / 5.5f, 0.f, 1.f),
             3.f, color);
    }

    void panel(sf::RenderWindow& v, const std::string& titulo,
               const std::string& contenido, const std::string& accion)
    {
        rect(v, 124.f, 71.f, 392.f, 224.f, sf::Color(8, 11, 30, 247));
        rect(v, 128.f, 75.f, 384.f, 216.f, sf::Color(58, 40, 83));
        rect(v, 131.f, 78.f, 378.f, 210.f, sf::Color(21, 28, 59));
        rect(v, 131.f, 78.f, 378.f, 2.f, sf::Color(245, 184, 104));
        texto(v, titulo, 21, 320.f, 96.f, sf::Color(255, 217, 155), true);
        texto(v, contenido, 14, 320.f, 151.f,
              sf::Color(219, 233, 244), true);
        rect(v, 194.f, 251.f, 252.f, 37.f, sf::Color(26, 97, 111));
        rect(v, 197.f, 254.f, 246.f, 31.f, sf::Color(65, 169, 169));
        texto(v, accion, 12, 320.f, 261.f, sf::Color::White, true);
    }
};