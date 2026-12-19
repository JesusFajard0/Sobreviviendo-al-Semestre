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

// S2-8: Arcade de Bugs (estudio especifico de Programacion).
// Resolucion logica: 640 x 360. No requiere un archivo .cpp.
// Se integra con el mismo contrato de los otros minijuegos.
class ArcadeDeBugs : public Minijuego
{
public:
    ArcadeDeBugs(StateStack* pila, const sf::Font& fuente,
                 AlTerminar alTerminar)
        : Minijuego(pila, "estudio_programacion", std::move(alTerminar)),
          fuente_(fuente), azar_(std::random_device{}())
    {
        fondoCargado_ = fondo_.loadFromFile(
            "assets/minijuegos/arcade_bugs_fondo.png");
        if (!fondoCargado_)
            std::cerr << "[ArcadeDeBugs] No se cargo el fondo.\n";

        const std::string ruta = "assets/audio/minijuegos/arcade_bugs/";
        const std::array<std::string, 11> nombres = {{
            "inicio.wav", "clic.wav", "eliminar.wav", "armadura.wav",
            "combo.wav", "error.wav", "escape.wav", "pulso.wav",
            "victoria.wav", "derrota.wav", "alerta.wav"
        }};
        for (std::size_t i = 0; i < nombres.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(ruta + nombres[i]))
            {
                std::cerr << "[ArcadeDeBugs] Falta: " << nombres[i] << '\n';
                continue;
            }
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i == 10 ? 42.f : (i == 1 ? 40.f : 68.f));
        }

        musicaCargada_ = musica_.openFromFile(ruta + "arcade_ambiente.ogg");
        if (musicaCargada_)
        {
#if SFML_VERSION_MAJOR >= 3
            musica_.setLooping(true);
#else
            musica_.setLoop(true);
#endif
            musica_.setVolume(34.f);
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
        if (const auto* tecla = evento.getIf<sf::Event::KeyPressed>())
        {
            const auto k = tecla->code;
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
            if (k == sf::Keyboard::Key::Q) activarPulso();
        }
        if (const auto* tecla = evento.getIf<sf::Event::KeyReleased>())
        {
            if (tecla->code == sf::Keyboard::Key::P)
                pAbajo_ = false;
        }
        if (const auto* raton = evento.getIf<sf::Event::MouseButtonPressed>())
        {
            if (raton->button == sf::Mouse::Button::Left)
                clic(raton->position);
            else if (raton->button == sf::Mouse::Button::Right &&
                     fase_ == Fase::Jugando && !pausado_)
                activarPulso();
        }
#else
        if (evento.type == sf::Event::LostFocus)
        {
            pausarJuego();
            pAbajo_ = false;
            return;
        }
        if (evento.type == sf::Event::KeyPressed)
        {
            const auto k = evento.key.code;
            if (k == sf::Keyboard::Escape)
            {
                if (puedeCancelarConEscape() || fase_ == Fase::Resultados)
                    salir();
                return;
            }
            if (k == sf::Keyboard::P && !pAbajo_)
            {
                pAbajo_ = true;
                alternarPausaJuego();
                return;
            }
            if (pausado_)
            {
                if (k == sf::Keyboard::Return || k == sf::Keyboard::Space)
                    reanudarJuego();
                return;
            }
            if (fase_ != Fase::Jugando)
            {
                if (k == sf::Keyboard::Return || k == sf::Keyboard::Space)
                    confirmar();
                return;
            }
            if (k == sf::Keyboard::Q) activarPulso();
        }
        if (evento.type == sf::Event::KeyReleased &&
            evento.key.code == sf::Keyboard::P)
        {
            pAbajo_ = false;
        }
        if (evento.type == sf::Event::MouseButtonPressed)
        {
            const sf::Vector2i pixel(
                evento.mouseButton.x, evento.mouseButton.y);
            if (evento.mouseButton.button == sf::Mouse::Left)
                clic(pixel);
            else if (evento.mouseButton.button == sf::Mouse::Right &&
                     fase_ == Fase::Jugando && !pausado_)
                activarPulso();
        }
#endif
    }

    void update(float dt) override
    {
        dt = std::clamp(dt, 0.f, .05f);
        if (pausado_) return;

        tiempoAnimacion_ += dt;
        destello_ = std::max(0.f, destello_ - dt * 2.2f);
        avisoRestante_ = std::max(0.f, avisoRestante_ - dt);
        actualizarParticulas(dt);

        if (fase_ != Fase::Jugando) return;

        restante_ = std::max(0.f, restante_ - dt);
        const float progreso = 1.f - restante_ / DURACION;
        tiempoAparicion_ -= dt;
        if (tiempoAparicion_ <= 0.f)
        {
            generarEnemigo(progreso);
            // La velocidad de generacion sube progresivamente.
            tiempoAparicion_ += std::max(.48f, 1.00f - .47f * progreso);
        }

        for (int i = static_cast<int>(enemigos_.size()) - 1; i >= 0; --i)
        {
            Enemigo& e = enemigos_[static_cast<std::size_t>(i)];
            e.t += dt;
            e.y += e.velocidad * dt;
            e.x = e.baseX + std::sin(e.t * e.frecuencia) * e.amplitud;

            if (e.y < LIMITE_INFERIOR) continue;

            if (e.tipo != Tipo::CodigoSeguro)
            {
                integridad_ = std::max(0.f, integridad_ - 6.f);
                combo_ = 0;
                mostrarAviso("UN BUG ESCAPO  -6", sf::Color(255, 131, 154));
                reproducir(6);
                crearChispas({e.x, LIMITE_INFERIOR}, colorTipo(e.tipo), 10);
            }
            enemigos_.erase(enemigos_.begin() + i);
        }

        if (integridad_ <= 0.f || restante_ <= 0.f)
            terminar();
    }

    void draw(sf::RenderWindow& ventana) override
    {
        ventana_ = &ventana;
        vistaJuego_ = ventana.getView();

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
        else
        {
            rectangulo(ventana, 0.f, 0.f, 640.f, 360.f,
                        sf::Color(16, 10, 44));
        }

        // Monitor: el panel grafico mantiene el juego legible.
        rectangulo(ventana, 123.f, 53.f, 394.f, 221.f,
                   sf::Color(6, 13, 40, 190));
        for (int i = 0; i < 11; ++i)
            rectangulo(ventana, 135.f, 93.f + i * 14.f, 371.f, 1.f,
                       sf::Color(47, 75, 110, 30));

        rectangulo(ventana, 134.f, 80.f, 372.f, 2.f,
                   sf::Color(56, 210, 238, 170));
        rectangulo(ventana, 134.f, 245.f, 372.f, 2.f,
                   sf::Color(248, 93, 180, 190));
        texto(ventana, "ARCADE DE BUGS", 16, 145.f, 55.f,
              sf::Color(155, 251, 247));
        texto(ventana, "PROG", 11, 472.f, 60.f,
              sf::Color(255, 194, 139));

        if (fase_ == Fase::Jugando || fase_ == Fase::Resultados)
        {
            dibujarHUD(ventana);
            for (const Enemigo& e : enemigos_) dibujarEnemigo(ventana, e);
            for (const Particula& p : particulas_) dibujarParticula(ventana, p);

            // Escudo de la linea inferior y pequenas luces animadas.
            const float pulso = .6f + .4f * std::sin(tiempoAnimacion_ * 5.f);
            rectangulo(ventana, 135.f, LIMITE_INFERIOR, 371.f, 2.f,
                       sf::Color(255, 72, 147,
                           static_cast<std::uint8_t>(130 + 110 * pulso)));
            if (destello_ > 0.f)
                rectangulo(ventana, 135.f, 82.f, 371.f, 164.f,
                    sf::Color(92, 233, 255,
                        static_cast<std::uint8_t>(75.f * destello_)));

            if (avisoRestante_ > 0.f && !pausado_)
                texto(ventana, aviso_, 13, 320.f, 115.f, colorAviso_, true);
        }

        if (pausado_)
        {
            panel(ventana, "PAUSA",
                  "DEPURACION DETENIDA",
                  "LA MUSICA Y EL TEMPORIZADOR ESTAN EN PAUSA",
                  "P / ENTER / ESPACIO: CONTINUAR",
                  puedeCancelarConEscape() ? "ESC: SALIR (ADMIN)" : "",
                  "CONTINUAR");
        }
        else if (fase_ == Fase::Inicio)
        {
            panel(ventana, "ARCADE DE BUGS",
                  "ELIMINA LOS BUGS ANTES DE QUE CAIGAN",
                  "ROJO: NORMAL     AMBAR: RAPIDO",
                  "MORADO: 2 CLICS     CYAN OK: NO TOCAR",
                  "CLIC: ATACAR   Q: PULSO   P: PAUSA",
                  "ENTER PARA COMENZAR");
        }
        else if (fase_ == Fase::Resultados)
        {
            const bool aprobado = puntuacion_ >= NOTA_MINIMA;
            panel(ventana,
                  aprobado ? "CODIGO ESTABILIZADO" : "DEPURACION INCOMPLETA",
                  "BUGS ELIMINADOS: " + std::to_string(eliminados_) +
                      " / " + std::to_string(generadosHostiles_),
                  "PRECISION: " + std::to_string(porcentajePrecision()) +
                      "%     MEJOR COMBO: " + std::to_string(mejorCombo_),
                  "NOTA FINAL: " + std::to_string(puntuacion_) + " / 100",
                  aprobado ? "ESTUDIO EFICIENTE: APROBASTE"
                           : "ESTUDIO INEFICIENTE: NO APROBASTE",
                  "ENTER PARA CONTINUAR");
        }
    }

private:
    static constexpr float DURACION = 42.f;
    static constexpr float LIMITE_INFERIOR = 238.f;
    static constexpr int NOTA_MINIMA = 70;

    enum class Fase { Inicio, Jugando, Resultados };
    enum class Tipo { Normal, Rapido, Blindado, CodigoSeguro };

    struct Enemigo
    {
        Tipo tipo = Tipo::Normal;
        float baseX = 0.f, x = 0.f, y = 0.f;
        float velocidad = 40.f;
        float t = 0.f, frecuencia = 1.f, amplitud = 0.f;
        int vida = 1;
    };
    struct Particula
    {
        sf::Vector2f posicion{};
        sf::Vector2f velocidad{};
        sf::Color color{};
        float vida = 0.f, total = 0.f;
    };

    const sf::Font& fuente_;
    std::mt19937 azar_;
    sf::Texture fondo_;
    bool fondoCargado_ = false;
    std::array<sf::SoundBuffer, 11> buffers_;
    std::array<std::unique_ptr<sf::Sound>, 11> sonidos_;
    sf::Music musica_;
    bool musicaCargada_ = false;
    bool pAbajo_ = false;

    sf::RenderWindow* ventana_ = nullptr;
    sf::View vistaJuego_;
    Fase fase_ = Fase::Inicio;
    std::vector<Enemigo> enemigos_;
    std::vector<Particula> particulas_;
    float restante_ = DURACION;
    float tiempoAparicion_ = .65f;
    float integridad_ = 100.f;
    float cargaPulso_ = 0.f;
    float tiempoAnimacion_ = 0.f;
    float destello_ = 0.f;
    float avisoRestante_ = 0.f;
    sf::Color colorAviso_ = sf::Color::White;
    std::string aviso_;
    int generadosHostiles_ = 0;
    int eliminados_ = 0;
    int clics_ = 0;
    int clicsCorrectos_ = 0;
    int combo_ = 0;
    int mejorCombo_ = 0;
    int puntuacion_ = 0;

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

    float aleatorio(float minimo, float maximo)
    {
        return std::uniform_real_distribution<float>(minimo, maximo)(azar_);
    }

    void reproducir(int i)
    {
        if (sonidos_[static_cast<std::size_t>(i)])
            sonidos_[static_cast<std::size_t>(i)]->play();
    }

    void mostrarAviso(const std::string& mensaje, sf::Color color)
    {
        aviso_ = mensaje;
        colorAviso_ = color;
        avisoRestante_ = 1.0f;
    }

    void iniciar()
    {
        pausado_ = false;
        enemigos_.clear();
        particulas_.clear();
        restante_ = DURACION;
        tiempoAparicion_ = .55f;
        integridad_ = 100.f;
        cargaPulso_ = 0.f;
        generadosHostiles_ = eliminados_ = 0;
        clics_ = clicsCorrectos_ = combo_ = mejorCombo_ = 0;
        puntuacion_ = 0;
        fase_ = Fase::Jugando;
        reproducir(0);
        if (musicaCargada_) musica_.play();
        mostrarAviso("DEPURACION INICIADA", sf::Color(122, 245, 229));
    }

    void confirmar()
    {
        if (fase_ == Fase::Inicio) { iniciar(); return; }
        if (fase_ == Fase::Resultados)
        {
            pausado_ = false;
            musica_.stop();
            const EstadoMinijuego estado = puntuacion_ >= NOTA_MINIMA
                ? EstadoMinijuego::Completado
                : EstadoMinijuego::Fallido;
            finalizar(estado, puntuacion_);
        }
    }

    void salir()
    {
        pausado_ = false;
        musica_.stop();
        if (fase_ == Fase::Resultados) confirmar();
        else finalizar(EstadoMinijuego::Cancelado);
    }

    int porcentajePrecision() const
    {
        if (clics_ == 0) return 0;
        return static_cast<int>(std::lround(
            100.f * clicsCorrectos_ / clics_));
    }

    void terminar()
    {
        if (fase_ != Fase::Jugando) return;
        pausado_ = false;
        fase_ = Fase::Resultados;
        musica_.stop();
        const float control = generadosHostiles_ > 0
            ? static_cast<float>(eliminados_) / generadosHostiles_ : 0.f;
        const float precision = clics_ > 0
            ? static_cast<float>(clicsCorrectos_) / clics_ : 0.f;
        const float salud = integridad_ / 100.f;
        puntuacion_ = std::clamp(static_cast<int>(std::lround(
            100.f * (.72f * control + .13f * precision + .15f * salud))), 0, 100);
        reproducir(puntuacion_ >= NOTA_MINIMA ? 8 : 9);
    }

    void generarEnemigo(float progreso)
    {
        Enemigo e;
        const int sorteo = static_cast<int>(aleatorio(0.f, 100.f));
        if (sorteo < 12) e.tipo = Tipo::CodigoSeguro;
        else if (sorteo < 32) e.tipo = Tipo::Rapido;
        else if (sorteo < 51) e.tipo = Tipo::Blindado;
        else e.tipo = Tipo::Normal;
        e.baseX = aleatorio(171.f, 469.f);
        e.x = e.baseX;
        e.y = 100.f;
        e.t = aleatorio(0.f, 6.28f);
        e.frecuencia = e.tipo == Tipo::Rapido ? 3.5f : 2.3f;
        e.amplitud = e.tipo == Tipo::Rapido ? 13.f : 4.f;
        e.velocidad = 28.f + 23.f * progreso + aleatorio(0.f, 7.f);
        if (e.tipo == Tipo::Rapido) e.velocidad *= 1.33f;
        e.vida = e.tipo == Tipo::Blindado ? 2 : 1;
        if (e.tipo != Tipo::CodigoSeguro) ++generadosHostiles_;
        enemigos_.push_back(e);
        if (e.tipo == Tipo::Rapido && aleatorio(0.f, 1.f) < .28f)
            reproducir(10);
    }

    void clic(sf::Vector2i pixel)
    {
        if (!ventana_) return;
        const sf::Vector2f punto = ventana_->mapPixelToCoords(pixel, vistaJuego_);
        if (pausado_)
        {
            if (punto.x >= 196.f && punto.x <= 444.f &&
                punto.y >= 231.f && punto.y <= 264.f)
                reanudarJuego();
            return;
        }
        if (fase_ != Fase::Jugando)
        {
            if (punto.x >= 196.f && punto.x <= 444.f &&
                punto.y >= 231.f && punto.y <= 264.f)
                confirmar();
            return;
        }
        if (punto.x < 134.f || punto.x > 507.f ||
            punto.y < 91.f || punto.y > LIMITE_INFERIOR) return;
        ++clics_;
        for (int i = static_cast<int>(enemigos_.size()) - 1; i >= 0; --i)
        {
            Enemigo& e = enemigos_[static_cast<std::size_t>(i)];
            const float dx = punto.x - e.x;
            const float dy = punto.y - e.y;
            const float radio = e.tipo == Tipo::Blindado ? 16.f : 15.f;
            if (dx * dx + dy * dy > radio * radio) continue;

            if (e.tipo == Tipo::CodigoSeguro)
            {
                integridad_ = std::max(0.f, integridad_ - 11.f);
                combo_ = 0;
                crearChispas({e.x, e.y}, sf::Color(105, 247, 226), 10);
                enemigos_.erase(enemigos_.begin() + i);
                reproducir(5);
                mostrarAviso("ERA CODIGO SEGURO! -11", sf::Color(255, 134, 162));
            }
            else
            {
                ++clicsCorrectos_;
                --e.vida;
                if (e.vida > 0)
                {
                    reproducir(3);
                    crearChispas({e.x, e.y}, sf::Color(188, 142, 255), 6);
                    mostrarAviso("ESCUDO ROTO", sf::Color(192, 166, 255));
                }
                else
                {
                    ++eliminados_;
                    ++combo_;
                    mejorCombo_ = std::max(mejorCombo_, combo_);
                    cargaPulso_ = std::min(100.f, cargaPulso_ + 13.f);
                    crearChispas({e.x, e.y}, colorTipo(e.tipo), 15);
                    enemigos_.erase(enemigos_.begin() + i);
                    reproducir(combo_ % 5 == 0 ? 4 : 2);
                    if (combo_ % 5 == 0)
                        mostrarAviso("COMBO x" + std::to_string(combo_),
                                     sf::Color(255, 217, 124));
                }
            }
            if (integridad_ <= 0.f) terminar();
            return;
        }
        // Clic fallido: el jugador pierde precision e integridad.
        combo_ = 0;
        integridad_ = std::max(0.f, integridad_ - 2.f);
        reproducir(1);
        if (integridad_ <= 0.f) terminar();
    }

    void activarPulso()
    {
        if (fase_ != Fase::Jugando || pausado_ || cargaPulso_ < 100.f) return;
        cargaPulso_ = 0.f;
        destello_ = 1.f;
        reproducir(7);
        mostrarAviso("PULSO DE DEPURACION!", sf::Color(130, 249, 248));
        // Pulso: limpia hasta tres bugs mas cercanos al limite inferior.
        int limpiados = 0;
        for (int n = 0; n < 3; ++n)
        {
            int elegido = -1;
            float mayorY = -1.f;
            for (int i = 0; i < static_cast<int>(enemigos_.size()); ++i)
                if (enemigos_[static_cast<std::size_t>(i)].tipo != Tipo::CodigoSeguro &&
                    enemigos_[static_cast<std::size_t>(i)].y > mayorY)
                {
                    elegido = i;
                    mayorY = enemigos_[static_cast<std::size_t>(i)].y;
                }
            if (elegido < 0) break;
            const Enemigo e = enemigos_[static_cast<std::size_t>(elegido)];
            crearChispas({e.x, e.y}, sf::Color(126, 244, 255), 21);
            enemigos_.erase(enemigos_.begin() + elegido);
            ++eliminados_;
            ++limpiados;
        }
        if (limpiados > 0)
        {
            combo_ += limpiados;
            mejorCombo_ = std::max(mejorCombo_, combo_);
        }
    }

    void crearChispas(sf::Vector2f centro, sf::Color color, int cantidad)
    {
        for (int j = 0; j < cantidad; ++j)
        {
            const float angulo = aleatorio(0.f, 6.28318f);
            const float rapidez = aleatorio(19.f, 84.f);
            Particula p;
            p.posicion = centro;
            p.velocidad = {std::cos(angulo) * rapidez,
                          std::sin(angulo) * rapidez};
            p.color = color;
            p.vida = p.total = aleatorio(.28f, .73f);
            particulas_.push_back(p);
        }
        if (particulas_.size() > 160)
            particulas_.erase(particulas_.begin(),
                              particulas_.begin() + (particulas_.size() - 160));
    }

    void actualizarParticulas(float dt)
    {
        for (int i = static_cast<int>(particulas_.size()) - 1; i >= 0; --i)
        {
            Particula& p = particulas_[static_cast<std::size_t>(i)];
            p.posicion.x += p.velocidad.x * dt;
            p.posicion.y += p.velocidad.y * dt;
            p.velocidad.y += 22.f * dt;
            p.vida -= dt;
            if (p.vida <= 0.f) particulas_.erase(particulas_.begin() + i);
        }
    }

    static sf::Color colorTipo(Tipo tipo)
    {
        switch (tipo)
        {
            case Tipo::Normal:       return sf::Color(255, 105, 151);
            case Tipo::Rapido:       return sf::Color(255, 199, 91);
            case Tipo::Blindado:     return sf::Color(188, 141, 255);
            case Tipo::CodigoSeguro: return sf::Color(94, 238, 222);
        }
        return sf::Color::White;
    }

    static void rectangulo(sf::RenderWindow& v, float x, float y,
                           float w, float h, sf::Color color)
    {
        sf::RectangleShape r({w, h});
        r.setPosition({x, y});
        r.setFillColor(color);
        v.draw(r);
    }

    void texto(sf::RenderWindow& v, const std::string& contenido,
               unsigned tam, float x, float y, sf::Color color,
               bool centrado = false) const
    {
        sf::Text t = crearTexto(fuente_, contenido, tam);
        t.setFillColor(color);
        if (centrado) x -= anchoTexto(t) / 2.f;
        t.setPosition({x, y});
        v.draw(t);
    }

    void dibujarEnemigo(sf::RenderWindow& v, const Enemigo& e)
    {
        const sf::Color color = colorTipo(e.tipo);
        const float cx = e.x, cy = e.y;
        sf::CircleShape halo(16.f);
        halo.setOrigin({16.f, 16.f});
        halo.setPosition({cx, cy});
        halo.setFillColor(sf::Color(color.r, color.g, color.b, 34));
        v.draw(halo);

        if (e.tipo == Tipo::CodigoSeguro)
        {
            rectangulo(v, cx - 11.f, cy - 10.f, 22.f, 20.f,
                       sf::Color(17, 87, 93));
            rectangulo(v, cx - 10.f, cy - 9.f, 20.f, 2.f, color);
            rectangulo(v, cx - 10.f, cy + 7.f, 20.f, 2.f, color);
            texto(v, "OK", 11, cx, cy - 7.f, color, true);
            return;
        }

        // Silueta pixel-art de un insecto electronico.
        rectangulo(v, cx - 7.f, cy - 7.f, 14.f, 14.f,
                   sf::Color(21, 22, 55));
        rectangulo(v, cx - 5.f, cy - 8.f, 10.f, 16.f, color);
        rectangulo(v, cx - 9.f, cy - 4.f, 18.f, 9.f, color);
        rectangulo(v, cx - 4.f, cy - 11.f, 2.f, 5.f, color);
        rectangulo(v, cx + 2.f, cy - 11.f, 2.f, 5.f, color);
        rectangulo(v, cx - 13.f, cy - 3.f, 5.f, 2.f, color);
        rectangulo(v, cx + 8.f, cy - 3.f, 5.f, 2.f, color);
        rectangulo(v, cx - 13.f, cy + 4.f, 5.f, 2.f, color);
        rectangulo(v, cx + 8.f, cy + 4.f, 5.f, 2.f, color);
        rectangulo(v, cx - 4.f, cy - 2.f, 3.f, 3.f,
                   sf::Color(17, 25, 61));
        rectangulo(v, cx + 2.f, cy - 2.f, 3.f, 3.f,
                   sf::Color(17, 25, 61));

        if (e.tipo == Tipo::Blindado && e.vida > 1)
        {
            rectangulo(v, cx - 12.f, cy - 13.f, 24.f, 2.f,
                       sf::Color(200, 169, 255));
            rectangulo(v, cx - 12.f, cy + 12.f, 24.f, 2.f,
                       sf::Color(200, 169, 255));
        }
        if (e.tipo == Tipo::Rapido)
        {
            rectangulo(v, cx - 5.f, cy - 16.f, 10.f, 2.f,
                       sf::Color(255, 214, 116, 170));
        }
    }

    static void dibujarParticula(sf::RenderWindow& v, const Particula& p)
    {
        const float op = std::clamp(p.vida / p.total, 0.f, 1.f);
        const float tam = 1.f + op * 2.5f;
        rectangulo(v, p.posicion.x - tam / 2.f,
                   p.posicion.y - tam / 2.f, tam, tam,
                   sf::Color(p.color.r, p.color.g, p.color.b,
                       static_cast<std::uint8_t>(op * 255.f)));
    }

    void dibujarHUD(sf::RenderWindow& v)
    {
        // Datos superiores, compactos para la resolucion de 640 x 360.
        texto(v, "TIEMPO " + std::to_string(
              static_cast<int>(std::ceil(restante_))) + "s",
              11, 146.f, 82.f, sf::Color(245, 215, 146));
        texto(v, "BUGS " + std::to_string(eliminados_) + "/" +
              std::to_string(generadosHostiles_), 11, 259.f, 82.f,
              sf::Color(184, 238, 255));
        texto(v, "COMBO x" + std::to_string(combo_),
              11, 399.f, 82.f, sf::Color(248, 189, 238));

        texto(v, "INTEGRIDAD", 10, 146.f, 251.f,
              sf::Color(201, 232, 249));
        rectangulo(v, 225.f, 254.f, 112.f, 6.f, sf::Color(45, 37, 79));
        rectangulo(v, 225.f, 254.f, 112.f * integridad_ / 100.f,
                   6.f, integridad_ > 30.f ? sf::Color(88, 236, 180)
                                           : sf::Color(255, 113, 139));
        texto(v, "PULSO Q", 10, 344.f, 251.f,
              sf::Color(201, 232, 249));
        rectangulo(v, 401.f, 254.f, 93.f, 6.f, sf::Color(45, 37, 79));
        rectangulo(v, 401.f, 254.f, 93.f * cargaPulso_ / 100.f,
                   6.f, sf::Color(118, 218, 255));
        if (cargaPulso_ >= 100.f)
            texto(v, "LISTO!", 10, 448.f, 264.f,
                  sf::Color(141, 254, 245), true);
    }

    void panel(sf::RenderWindow& v,
               const std::string& titulo,
               const std::string& linea1,
               const std::string& linea2,
               const std::string& linea3,
               const std::string& linea4,
               const std::string& boton)
    {
        rectangulo(v, 142.f, 95.f, 356.f, 176.f,
                   sf::Color(7, 10, 31, 248));
        rectangulo(v, 145.f, 98.f, 350.f, 170.f,
                   sf::Color(22, 28, 65));
        rectangulo(v, 145.f, 98.f, 350.f, 3.f,
                   sf::Color(92, 235, 250));
        rectangulo(v, 145.f, 265.f, 350.f, 3.f,
                   sf::Color(230, 100, 236));
        texto(v, titulo, 19, 320.f, 107.f,
              sf::Color(255, 212, 145), true);
        texto(v, linea1, 12, 320.f, 141.f,
              sf::Color(226, 234, 255), true);
        texto(v, linea2, 12, 320.f, 164.f,
              sf::Color(211, 233, 251), true);
        texto(v, linea3, 12, 320.f, 187.f,
              sf::Color(211, 233, 251), true);
        texto(v, linea4, 12, 320.f, 210.f,
              sf::Color(225, 197, 250), true);
        rectangulo(v, 196.f, 231.f, 248.f, 31.f,
                   sf::Color(53, 143, 159));
        rectangulo(v, 199.f, 234.f, 242.f, 25.f,
                   sf::Color(66, 192, 192));
        texto(v, boton, 12, 320.f, 240.f,
              sf::Color::White, true);
    }
};