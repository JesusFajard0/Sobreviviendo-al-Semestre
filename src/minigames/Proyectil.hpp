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

// S2-8 - Proyectil: minijuego especifico de estudio de Fisica.
// 640 x 360. Cinco lanzamientos con gravedad, viento y blanco movil.
// Usa el contrato Completado / Fallido / Cancelado de Minijuego.
class Proyectil : public Minijuego
{
public:
    Proyectil(StateStack* pila,
              const sf::Font& fuente,
              AlTerminar alTerminar)
        : Minijuego(pila, "estudio_fisica", std::move(alTerminar)),
          fuente_(fuente), azar_(std::random_device{}())
    {
        fondoCargado_ = fondo_.loadFromFile(
            "assets/minijuegos/proyectil_fondo.png");
        if (!fondoCargado_)
            std::cerr << "[Proyectil] No se cargo proyectil_fondo.png\n";

        const std::string carpeta = "assets/audio/minijuegos/proyectil/";
        const std::array<const char*, 10> archivos = {{
            "inicio.wav", "ajuste.wav", "disparo.wav", "vuelo.wav",
            "impacto.wav", "casi.wav", "fallo.wav", "ronda.wav",
            "victoria.wav", "derrota.wav"
        }};

        for (std::size_t i = 0; i < archivos.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(carpeta + archivos[i]))
            {
                std::cerr << "[Proyectil] Falta " << archivos[i] << '\n';
                continue;
            }
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i == 2 ? 68.f : (i == 3 ? 35.f : 61.f));
        }

        musicaCargada_ = musica_.openFromFile(
            carpeta + "proyectil_ambiente.ogg");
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

    void handleEvent(const sf::Event& e) override
    {
#if SFML_VERSION_MAJOR >= 3
        if (e.is<sf::Event::FocusLost>())
        {
            pausarJuego();
            pAbajo_ = false;
            return;
        }
        if (const auto* tecla = e.getIf<sf::Event::KeyPressed>())
        {
            const auto k = tecla->code;
            if (k == sf::Keyboard::Key::Escape) { salir(); return; }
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
            if (fase_ == Fase::Inicio || fase_ == Fase::Resultado)
            {
                if (k == sf::Keyboard::Key::Enter ||
                    k == sf::Keyboard::Key::Space) confirmar();
                return;
            }
            if (fase_ == Fase::Informe)
            {
                if (k == sf::Keyboard::Key::Enter ||
                    k == sf::Keyboard::Key::Space) siguienteRonda();
                return;
            }
            if (fase_ != Fase::Apuntar) return;

            if (k == sf::Keyboard::Key::Left || k == sf::Keyboard::Key::A)
                ajustarAngulo(-1.f);
            if (k == sf::Keyboard::Key::Right || k == sf::Keyboard::Key::D)
                ajustarAngulo(1.f);
            if (k == sf::Keyboard::Key::Up || k == sf::Keyboard::Key::W)
                ajustarPotencia(5.f);
            if (k == sf::Keyboard::Key::Down || k == sf::Keyboard::Key::S)
                ajustarPotencia(-5.f);
            if (k == sf::Keyboard::Key::H) ayuda_ = !ayuda_;
            if (k == sf::Keyboard::Key::Space) disparar();
        }
        if (const auto* tecla = e.getIf<sf::Event::KeyReleased>())
        {
            if (tecla->code == sf::Keyboard::Key::P)
                pAbajo_ = false;
        }
        if (const auto* raton = e.getIf<sf::Event::MouseButtonPressed>())
            if (raton->button == sf::Mouse::Button::Left)
                clic(raton->position);
#else
        if (e.type == sf::Event::LostFocus)
        {
            pausarJuego();
            pAbajo_ = false;
            return;
        }
        if (e.type == sf::Event::KeyPressed)
        {
            const auto k = e.key.code;
            if (k == sf::Keyboard::Escape) { salir(); return; }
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
            if (fase_ == Fase::Inicio || fase_ == Fase::Resultado)
            {
                if (k == sf::Keyboard::Return || k == sf::Keyboard::Space)
                    confirmar();
                return;
            }
            if (fase_ == Fase::Informe)
            {
                if (k == sf::Keyboard::Return || k == sf::Keyboard::Space)
                    siguienteRonda();
                return;
            }
            if (fase_ != Fase::Apuntar) return;
            if (k == sf::Keyboard::Left || k == sf::Keyboard::A)
                ajustarAngulo(-1.f);
            if (k == sf::Keyboard::Right || k == sf::Keyboard::D)
                ajustarAngulo(1.f);
            if (k == sf::Keyboard::Up || k == sf::Keyboard::W)
                ajustarPotencia(5.f);
            if (k == sf::Keyboard::Down || k == sf::Keyboard::S)
                ajustarPotencia(-5.f);
            if (k == sf::Keyboard::H) ayuda_ = !ayuda_;
            if (k == sf::Keyboard::Space) disparar();
        }
        if (e.type == sf::Event::KeyReleased && e.key.code == sf::Keyboard::P)
            pAbajo_ = false;
        if (e.type == sf::Event::MouseButtonPressed &&
            e.mouseButton.button == sf::Mouse::Left)
            clic({e.mouseButton.x, e.mouseButton.y});
#endif
    }

    void update(float dt) override
    {
        dt = std::clamp(dt, 0.f, .050f);
        if (pausado_) return;

        tiempoGlobal_ += dt;
        animacionBlanco_ += dt;
        destello_ = std::max(0.f, destello_ - dt * 2.3f);
        actualizarParticulas(dt);

        if (fase_ == Fase::Apuntar)
        {
            tiempoApuntar_ -= dt;
            if (tiempoApuntar_ <= 0.f) disparar();
        }
        else if (fase_ == Fase::Volando)
        {
            // Subpasos: la deteccion de impacto no depende de los FPS.
            const int pasos = std::max(1, static_cast<int>(std::ceil(dt / .009f)));
            const float subdt = dt / pasos;
            for (int i = 0; i < pasos && fase_ == Fase::Volando; ++i)
                actualizarVuelo(subdt);
        }
        else if (fase_ == Fase::Informe)
        {
            cuentaInforme_ -= dt;
            if (cuentaInforme_ <= 0.f) siguienteRonda();
        }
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
            rect(ventana, 0, 0, 640, 360, sf::Color(83, 104, 159));

        // Primer plano: suelo, sombras, cañon y diana dinamica.
        rect(ventana, 0, 303, 640, 4, sf::Color(66, 59, 79, 190));
        dibujarBlanco(ventana);
        dibujarTrayectoria(ventana);
        dibujarCanon(ventana);
        dibujarProyectil(ventana);
        dibujarParticulas(ventana);
        dibujarHUD(ventana);

        if (pausado_)
        {
            panel(ventana, "PAUSA",
                  "Laboratorio detenido.\n"
                  "La musica y el temporizador estan en pausa.\n"
                  "P / ENTER / ESPACIO para continuar.\n" +
                  std::string(puedeCancelarConEscape()
                                  ? "ESC para salir (admin)."
                                  : "Completa las 5 rondas para salir."),
                  "CONTINUAR");
        }
        else if (fase_ == Fase::Inicio)
        {
            panel(ventana, "PROYECTIL: LABORATORIO DE FISICA",
                  "Apunta el canon y alcanza las dianas.\n"
                  "IZQ / DER: angulo    ARR / ABA: potencia\n"
                  "ESPACIO: disparar     H: trayectoria guia\n"
                  "5 lanzamientos - 70 puntos para aprender.",
                  "ENTER PARA EMPEZAR");
        }
        else if (fase_ == Fase::Resultado)
        {
            const bool aprobado = notaFinal_ >= NOTA_MINIMA;
            panel(ventana,
                  aprobado ? "EXPERIMENTO APROBADO!" : "SIGUE PRACTICANDO!",
                  "Promedio de los 5 disparos: " +
                  std::to_string(notaFinal_) + "/100\n" +
                  "Dianas alcanzadas: " +
                  std::to_string(impactos_) + "/5\n" +
                  (aprobado
                     ? "Estudio eficiente: ganas conocimiento."
                     : "Estudio ineficiente: sin conocimiento."),
                  "ENTER PARA CONTINUAR");
        }
    }

private:
    static constexpr int TOTAL_RONDAS = 5;
    static constexpr int NOTA_MINIMA = 70;
    static constexpr float GRAVEDAD = 300.f; // unidades/pixeles del juego
    static constexpr float PI = 3.14159265f;
    static constexpr float SUELO_Y = 304.f;
    static constexpr float MAX_TIEMPO_APUNTAR = 22.f;

    enum class Fase { Inicio, Apuntar, Volando, Informe, Resultado };
    enum Sonido { Inicio = 0, Ajuste, Disparo, Vuelo, Impacto,
                  Casi, Fallo, Ronda, Victoria, Derrota };

    struct Particula
    {
        sf::Vector2f pos;
        sf::Vector2f vel;
        float vida = 0.f;
        float duracion = 1.f;
        float radio = 2.f;
        sf::Color color;
    };

    const sf::Font& fuente_;
    std::mt19937 azar_;
    sf::Texture fondo_;
    bool fondoCargado_ = false;
    sf::Music musica_;
    bool musicaCargada_ = false;
    std::array<sf::SoundBuffer, 10> buffers_;
    std::array<std::unique_ptr<sf::Sound>, 10> sonidos_;
    sf::RenderWindow* ventana_ = nullptr;
    sf::View vistaJuego_;

    bool pAbajo_ = false;
    Fase fase_ = Fase::Inicio;
    int ronda_ = 1;
    std::array<int, TOTAL_RONDAS> notas_{{0, 0, 0, 0, 0}};
    int notaDisparo_ = 0;
    int notaFinal_ = 0;
    int impactos_ = 0;
    float angulo_ = 43.f;
    float potencia_ = 355.f;
    float viento_ = 0.f;
    float tiempoApuntar_ = MAX_TIEMPO_APUNTAR;
    float animacionBlanco_ = 0.f;
    float tiempoGlobal_ = 0.f;
    float tiempoVuelo_ = 0.f;
    float cuentaInforme_ = 0.f;
    float mejorDistancia_ = 10000.f;
    float destello_ = 0.f;
    bool ayuda_ = true;
    bool impactoReal_ = false;

    sf::Vector2f posicionBala_{84.f, 278.f};
    sf::Vector2f velocidadBala_{0.f, 0.f};
    std::vector<sf::Vector2f> estela_;
    std::vector<Particula> particulas_;

    float blancoX_ = 400.f;
    float blancoY_ = 210.f;
    float radioBlanco_ = 19.f;
    float oscilacionX_ = 0.f;
    float oscilacionY_ = 0.f;

    bool puedePausar() const
    {
        return fase_ == Fase::Apuntar ||
               fase_ == Fase::Volando ||
               fase_ == Fase::Informe;
    }

    void pausarJuego()
    {
        if (!puedePausar() || pausado_) return;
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

    void detenerSonidos()
    {
        for (auto& s : sonidos_)
            if (s) s->stop();
    }

    float aleatorio(float a, float b)
    {
        return std::uniform_real_distribution<float>(a, b)(azar_);
    }

    void sonido(int indice)
    {
        if (indice >= 0 && indice < static_cast<int>(sonidos_.size()) &&
            sonidos_[indice])
            sonidos_[indice]->play();
    }

    static sf::Vector2f centroCanon() { return {81.f, 281.f}; }

    sf::Vector2f direccionCanon() const
    {
        const float rad = angulo_ * PI / 180.f;
        return {std::cos(rad), -std::sin(rad)};
    }

    sf::Vector2f bocaCanon() const
    {
        const auto u = direccionCanon();
        return {centroCanon().x + u.x * 47.f,
                centroCanon().y + u.y * 47.f};
    }

    sf::Vector2f centroBlanco() const
    {
        return {blancoX_ + oscilacionX_ * std::sin(animacionBlanco_ * 1.6f),
                blancoY_ + oscilacionY_ * std::sin(animacionBlanco_ * 2.1f)};
    }

    void comenzar()
    {
        pausado_ = false;
        ronda_ = 1;
        impactos_ = 0;
        notas_.fill(0);
        notaFinal_ = 0;
        angulo_ = 43.f;
        potencia_ = 355.f;
        if (musicaCargada_) musica_.play();
        sonido(Inicio);
        prepararRonda();
    }

    void prepararRonda()
    {
        fase_ = Fase::Apuntar;
        tiempoApuntar_ = MAX_TIEMPO_APUNTAR;
        tiempoVuelo_ = 0.f;
        impactoReal_ = false;
        destello_ = 0.f;
        estela_.clear();
        particulas_.clear();
        mejorDistancia_ = 10000.f;
        animacionBlanco_ = 0.f;
        blancoX_ = 380.f + (ronda_ - 1) * 40.f + aleatorio(-14.f, 14.f);
        blancoY_ = aleatorio(183.f, 230.f);
        radioBlanco_ = 21.f - (ronda_ - 1) * 1.7f;
        oscilacionX_ = ronda_ >= 4 ? 13.f : 0.f;
        oscilacionY_ = ronda_ >= 3 ? 12.f + ronda_ * 1.2f : 0.f;
        viento_ = ronda_ == 1 ? 0.f : aleatorio(-9.f, 9.f) * (ronda_ - 1);
    }

    void confirmar()
    {
        if (fase_ == Fase::Inicio) comenzar();
        else if (fase_ == Fase::Resultado)
        {
            pausado_ = false;
            musica_.stop();
            detenerSonidos();
            const EstadoMinijuego estado = notaFinal_ >= NOTA_MINIMA
                ? EstadoMinijuego::Completado : EstadoMinijuego::Fallido;
            finalizar(estado, notaFinal_);
        }
    }

    void salir()
    {
        if (fase_ == Fase::Resultado) confirmar();
        else if (puedeCancelarConEscape())
        {
            pausado_ = false;
            musica_.stop();
            detenerSonidos();
            finalizar(EstadoMinijuego::Cancelado);
        }
    }

    void ajustarAngulo(float cambio)
    {
        const float nuevo = std::clamp(angulo_ + cambio, 18.f, 70.f);
        if (nuevo != angulo_) { angulo_ = nuevo; sonido(Ajuste); }
    }

    void ajustarPotencia(float cambio)
    {
        const float nueva = std::clamp(potencia_ + cambio, 255.f, 440.f);
        if (nueva != potencia_) { potencia_ = nueva; sonido(Ajuste); }
    }

    void disparar()
    {
        if (fase_ != Fase::Apuntar) return;
        fase_ = Fase::Volando;
        posicionBala_ = bocaCanon();
        const auto u = direccionCanon();
        velocidadBala_ = {u.x * potencia_, u.y * potencia_};
        tiempoVuelo_ = 0.f;
        mejorDistancia_ = 10000.f;
        estela_.clear();
        estela_.push_back(posicionBala_);
        destello_ = .45f;
        sonido(Disparo);
        sonido(Vuelo);
        crearParticulas(posicionBala_, sf::Color(255, 214, 130), 12);
    }

    void actualizarVuelo(float dt)
    {
        tiempoVuelo_ += dt;
        posicionBala_.x += velocidadBala_.x * dt + .5f * viento_ * dt * dt;
        posicionBala_.y += velocidadBala_.y * dt + .5f * GRAVEDAD * dt * dt;
        velocidadBala_.x += viento_ * dt;
        velocidadBala_.y += GRAVEDAD * dt;

        estela_.push_back(posicionBala_);
        if (estela_.size() > 22) estela_.erase(estela_.begin());

        const auto objetivo = centroBlanco();
        const float dx = posicionBala_.x - objetivo.x;
        const float dy = posicionBala_.y - objetivo.y;
        const float distancia = std::sqrt(dx * dx + dy * dy);
        mejorDistancia_ = std::min(mejorDistancia_, distancia);

        if (distancia <= radioBlanco_)
        {
            impactoReal_ = true;
            crearParticulas(objetivo, sf::Color(255, 235, 134), 36);
            sonido(Impacto);
            concluirDisparo();
            return;
        }

        if ((posicionBala_.y >= SUELO_Y && velocidadBala_.y > 0.f) ||
            posicionBala_.x > 638.f || posicionBala_.y < -90.f ||
            tiempoVuelo_ >= 5.f)
        {
            crearParticulas({std::clamp(posicionBala_.x, 0.f, 630.f),
                             std::clamp(posicionBala_.y, 38.f, SUELO_Y)},
                            sf::Color(242, 225, 188), 15);
            concluirDisparo();
        }
    }

    void concluirDisparo()
    {
        if (fase_ != Fase::Volando) return;
        fase_ = Fase::Informe;
        cuentaInforme_ = 1.9f;
        notaDisparo_ = impactoReal_ ? 100 : static_cast<int>(std::lround(
            std::clamp(100.f - 1.45f *
                std::max(0.f, mejorDistancia_ - radioBlanco_), 0.f, 100.f)));
        notas_[ronda_ - 1] = notaDisparo_;
        if (impactoReal_) ++impactos_;
        if (!impactoReal_)
            sonido(notaDisparo_ >= 65 ? Casi : Fallo);
        if (notaDisparo_ >= 70) sonido(Ronda);
    }

    void siguienteRonda()
    {
        if (fase_ != Fase::Informe) return;
        if (ronda_ < TOTAL_RONDAS)
        {
            ++ronda_;
            prepararRonda();
            return;
        }
        int suma = 0;
        for (int nota : notas_) suma += nota;
        notaFinal_ = static_cast<int>(std::lround(
            static_cast<float>(suma) / TOTAL_RONDAS));
        pausado_ = false;
        musica_.stop();
        fase_ = Fase::Resultado;
        sonido(notaFinal_ >= NOTA_MINIMA ? Victoria : Derrota);
    }

    void clic(sf::Vector2i pixel)
    {
        if (!ventana_) return;
        const auto p = ventana_->mapPixelToCoords(pixel, vistaJuego_);
        if (pausado_)
        {
            if (p.x >= 187.f && p.x <= 453.f &&
                p.y >= 256.f && p.y <= 285.f) reanudarJuego();
            return;
        }
        if (fase_ == Fase::Inicio || fase_ == Fase::Resultado)
        {
            if (p.x >= 187.f && p.x <= 453.f &&
                p.y >= 256.f && p.y <= 285.f) confirmar();
        }
        else if (fase_ == Fase::Informe)
        {
            if (p.x >= 220.f && p.x <= 420.f &&
                p.y >= 67.f && p.y <= 103.f) siguienteRonda();
        }
        else if (fase_ == Fase::Apuntar)
        {
            if (p.y >= 314.f && p.y <= 358.f)
            {
                if (p.x >= 20.f && p.x < 160.f) ajustarAngulo(p.x < 82.f ? -1.f : 1.f);
                else if (p.x >= 162.f && p.x < 338.f) ajustarPotencia(p.x < 245.f ? -5.f : 5.f);
                else if (p.x >= 490.f && p.x <= 635.f) disparar();
            }
        }
    }

    void crearParticulas(sf::Vector2f centro, sf::Color color, int cantidad)
    {
        for (int i = 0; i < cantidad; ++i)
        {
            const float a = aleatorio(0.f, 2.f * PI);
            const float v = aleatorio(25.f, 125.f);
            const float vida = aleatorio(.32f, .85f);
            particulas_.push_back({centro,
                {std::cos(a) * v, std::sin(a) * v},
                vida, vida, aleatorio(1.1f, 3.3f), color});
        }
    }

    void actualizarParticulas(float dt)
    {
        for (auto& p : particulas_)
        {
            p.pos.x += p.vel.x * dt;
            p.pos.y += p.vel.y * dt;
            p.vel.y += 85.f * dt;
            p.vida -= dt;
        }
        particulas_.erase(
            std::remove_if(particulas_.begin(), particulas_.end(),
                           [](const Particula& p) { return p.vida <= 0.f; }),
            particulas_.end());
    }

    // -------------------- Interfaz y arte en tiempo real --------------------
    static void rect(sf::RenderWindow& v, float x, float y,
                     float w, float h, sf::Color color)
    {
        sf::RectangleShape r({w, h});
        r.setPosition({x, y});
        r.setFillColor(color);
        v.draw(r);
    }

    static void circulo(sf::RenderWindow& v, float x, float y,
                        float radio, sf::Color color,
                        float borde = 0.f,
                        sf::Color colorBorde = sf::Color::Transparent)
    {
        sf::CircleShape c(radio, 32);
        c.setPosition({x - radio, y - radio});
        c.setFillColor(color);
        if (borde != 0.f)
        {
            c.setOutlineThickness(borde);
            c.setOutlineColor(colorBorde);
        }
        v.draw(c);
    }

    void texto(sf::RenderWindow& v, const std::string& contenido,
               unsigned tam, float x, float y,
               sf::Color color, bool centrado = false)
    {
        sf::Text t = crearTexto(fuente_, contenido, tam);
        t.setFillColor(color);
        if (centrado) x -= anchoTexto(t) / 2.f;
        t.setPosition({x, y});
        v.draw(t);
    }

    void dibujarBlanco(sf::RenderWindow& v)
    {
        if (fase_ == Fase::Inicio || fase_ == Fase::Resultado) return;
        const auto p = centroBlanco();
        const float pulso = 1.7f * std::sin(tiempoGlobal_ * 4.f);
        circulo(v, p.x + 2, p.y + 3, radioBlanco_ + 8.f,
                sf::Color(12, 28, 54, 80));
        circulo(v, p.x, p.y, radioBlanco_ + 5.f + pulso,
                sf::Color(24, 81, 103, 55), 1.5f,
                sf::Color(124, 250, 237, 160));
        circulo(v, p.x, p.y, radioBlanco_ + 1.f,
                sf::Color(40, 76, 126), 2.f, sf::Color(252, 225, 144));
        circulo(v, p.x, p.y, radioBlanco_ * .70f,
                sf::Color(255, 242, 191));
        circulo(v, p.x, p.y, radioBlanco_ * .40f,
                sf::Color(238, 111, 121));
        circulo(v, p.x, p.y, radioBlanco_ * .14f,
                sf::Color(255, 254, 235));
        // Soporte de la diana: se desplaza con ella.
        rect(v, p.x - 2.f, p.y + radioBlanco_ + 4.f, 4.f,
             std::max(3.f, SUELO_Y - (p.y + radioBlanco_ + 4.f)),
             sf::Color(69, 55, 76, 175));
    }

    void dibujarCanon(sf::RenderWindow& v)
    {
        const auto c = centroCanon();
        const auto u = direccionCanon();
        const sf::Vector2f n{-u.y, u.x};
        auto punto = [&](float largo, float ancho) -> sf::Vector2f {
            return {c.x + u.x * largo + n.x * ancho,
                    c.y + u.y * largo + n.y * ancho};
        };
        // Sombra y base mecanica.
        rect(v, 48.f, 297.f, 78.f, 5.f, sf::Color(21, 30, 42, 155));
        rect(v, 46.f, 281.f, 70.f, 13.f, sf::Color(58, 62, 95));
        rect(v, 50.f, 282.f, 64.f, 4.f, sf::Color(225, 174, 99));
        sf::ConvexShape tubo(4);
        tubo.setPoint(0, punto(5.f, -9.f));
        tubo.setPoint(1, punto(47.f, -9.f));
        tubo.setPoint(2, punto(47.f, 9.f));
        tubo.setPoint(3, punto(5.f, 9.f));
        tubo.setFillColor(sf::Color(53, 71, 102));
        tubo.setOutlineColor(sf::Color(244, 190, 107));
        tubo.setOutlineThickness(2.f);
        v.draw(tubo);
        sf::ConvexShape brillo(4);
        brillo.setPoint(0, punto(7.f, -7.f));
        brillo.setPoint(1, punto(44.f, -7.f));
        brillo.setPoint(2, punto(44.f, -3.f));
        brillo.setPoint(3, punto(7.f, -3.f));
        brillo.setFillColor(sf::Color(131, 195, 201, 210));
        v.draw(brillo);
        circulo(v, c.x - 21.f, 292.f, 11.f, sf::Color(46, 43, 71),
                2.f, sf::Color(239, 178, 104));
        circulo(v, c.x + 18.f, 292.f, 11.f, sf::Color(46, 43, 71),
                2.f, sf::Color(239, 178, 104));
        circulo(v, c.x - 21.f, 292.f, 3.f, sf::Color(115, 224, 220));
        circulo(v, c.x + 18.f, 292.f, 3.f, sf::Color(115, 224, 220));
        if (destello_ > 0.f)
        {
            const auto b = bocaCanon();
            circulo(v, b.x, b.y, 17.f * destello_,
                    sf::Color(255, 242, 177,
                              static_cast<std::uint8_t>(190.f * destello_)));
        }
    }

    void dibujarTrayectoria(sf::RenderWindow& v)
    {
        if (fase_ != Fase::Apuntar || !ayuda_) return;
        auto p = bocaCanon();
        const auto u = direccionCanon();
        const float vx = u.x * potencia_;
        const float vy = u.y * potencia_;
        // Asistencia parcial: primeros 1.25 s de la parabola.
        for (int i = 1; i <= 19; ++i)
        {
            const float t = i * .065f;
            const float x = p.x + vx * t + .5f * viento_ * t * t;
            const float y = p.y + vy * t + .5f * GRAVEDAD * t * t;
            if (x > 625.f || y > SUELO_Y || y < 52.f) break;
            circulo(v, x, y, i % 3 == 0 ? 2.8f : 1.7f,
                    sf::Color(254, 248, 219, 190 - i * 6));
        }
    }

    void dibujarProyectil(sf::RenderWindow& v)
    {
        if (fase_ != Fase::Volando) return;
        for (std::size_t i = 0; i < estela_.size(); ++i)
        {
            const float a = static_cast<float>(i + 1) / estela_.size();
            circulo(v, estela_[i].x, estela_[i].y,
                    1.f + 3.f * a,
                    sf::Color(250, 211, 125,
                              static_cast<std::uint8_t>(155.f * a)));
        }
        circulo(v, posicionBala_.x, posicionBala_.y, 7.f,
                sf::Color(255, 235, 143, 110));
        circulo(v, posicionBala_.x, posicionBala_.y, 4.5f,
                sf::Color(248, 248, 242), 1.f, sf::Color(59, 62, 82));
    }

    void dibujarParticulas(sf::RenderWindow& v)
    {
        for (const auto& p : particulas_)
        {
            auto color = p.color;
            color.a = static_cast<std::uint8_t>(
                255.f * std::clamp(p.vida / p.duracion, 0.f, 1.f));
            circulo(v, p.pos.x, p.pos.y, p.radio, color);
        }
    }

    void dibujarHUD(sf::RenderWindow& v)
    {
        if (fase_ == Fase::Inicio || fase_ == Fase::Resultado) return;
        // HUD superior: rondas, nota acumulada y tiempo.
        rect(v, 13.f, 10.f, 614.f, 44.f, sf::Color(14, 24, 53, 227));
        rect(v, 13.f, 10.f, 614.f, 2.f, sf::Color(252, 204, 122));
        texto(v, "PROYECTIL", 15, 25.f, 18.f, sf::Color(255, 233, 177));
        texto(v, "RONDA " + std::to_string(ronda_) + "/5", 13,
              220.f, 19.f, sf::Color(205, 235, 251));
        texto(v, "NOTA " + std::to_string(promedioParcial()), 13,
              355.f, 19.f, sf::Color(181, 244, 207));
        if (fase_ == Fase::Apuntar)
            texto(v, "TIEMPO " + std::to_string(static_cast<int>(
                      std::ceil(tiempoApuntar_))) + "s", 13,
                  490.f, 19.f, sf::Color(250, 221, 185));
        else if (fase_ == Fase::Volando)
            texto(v, "EN VUELO", 13, 505.f, 19.f, sf::Color(243, 223, 164));
        else
            texto(v, "+" + std::to_string(notaDisparo_) + " PTS", 13,
                  495.f, 19.f, sf::Color(249, 225, 148));

        for (int i = 0; i < TOTAL_RONDAS; ++i)
        {
            circulo(v, 266.f + i * 18.f, 43.f, 4.f,
                i < ronda_ - 1 || (fase_ == Fase::Informe && i == ronda_ - 1)
                    ? sf::Color(244, 192, 105) : sf::Color(84, 99, 123));
        }

        // Banner de resultado de un disparo.
        if (fase_ == Fase::Informe)
        {
            rect(v, 199.f, 69.f, 242.f, 38.f, sf::Color(12, 29, 56, 231));
            rect(v, 199.f, 69.f, 242.f, 2.f, sf::Color(255, 221, 139));
            texto(v, impactoReal_ ? "DIANA ALCANZADA!" :
                      (notaDisparo_ >= 70 ? "MUY CERCA!" : "AJUSTA TU TIRO"),
                  16, 320.f, 77.f, sf::Color(255, 232, 172), true);
            texto(v, "+" + std::to_string(notaDisparo_) + " PUNTOS",
                  14, 320.f, 112.f, sf::Color(255, 255, 245), true);
        }

        // Barra inferior interactiva.
        rect(v, 8.f, 312.f, 624.f, 44.f, sf::Color(16, 22, 51, 238));
        rect(v, 8.f, 312.f, 624.f, 2.f, sf::Color(237, 180, 105));
        texto(v, "ANGULO", 10, 18.f, 317.f, sf::Color(205, 232, 252));
        texto(v, std::to_string(static_cast<int>(angulo_)) + " grados", 13,
              18.f, 332.f, sf::Color(255, 232, 177));
        texto(v, "POTENCIA", 10, 162.f, 317.f, sf::Color(205, 232, 252));
        texto(v, std::to_string(static_cast<int>(potencia_)) + "", 13,
              166.f, 332.f, sf::Color(255, 232, 177));
        rect(v, 220.f, 338.f, 108.f, 7.f, sf::Color(60, 70, 91));
        rect(v, 220.f, 338.f, 108.f * (potencia_ - 255.f) / 185.f, 7.f,
             sf::Color(113, 219, 196));
        texto(v, "VIENTO", 10, 350.f, 317.f, sf::Color(205, 232, 252));
        const int magnitud = static_cast<int>(std::abs(viento_));
        const std::string signo = viento_ > 1.f ? "> " :
                                   (viento_ < -1.f ? "< " : "= ");
        texto(v, signo + std::to_string(magnitud), 13,
              354.f, 332.f, sf::Color(255, 232, 177));
        if (fase_ == Fase::Apuntar)
        {
            rect(v, 490.f, 319.f, 132.f, 30.f, sf::Color(57, 152, 138));
            rect(v, 493.f, 322.f, 126.f, 24.f, sf::Color(83, 190, 160));
            texto(v, "ESPACIO: DISPARAR", 11, 556.f, 328.f,
                  sf::Color(255, 255, 241), true);
        }
        else
            texto(v,
                  puedeCancelarConEscape()
                      ? "H = GUIA  |  ESC = SALIR"
                      : "H = GUIA",
                  10, 545.f, 331.f, sf::Color(226, 229, 249), true);
    }

    int promedioParcial() const
    {
        int total = 0;
        const int completadas = ronda_ - 1 + (fase_ == Fase::Informe ? 1 : 0);
        for (int i = 0; i < completadas; ++i) total += notas_[i];
        return completadas ? static_cast<int>(std::lround(
            static_cast<float>(total) / completadas)) : 0;
    }

    void panel(sf::RenderWindow& v, const std::string& titulo,
               const std::string& descripcion,
               const std::string& accion)
    {
        rect(v, 105.f, 53.f, 430.f, 247.f, sf::Color(5, 15, 43, 225));
        rect(v, 112.f, 60.f, 416.f, 233.f, sf::Color(20, 36, 74, 245));
        rect(v, 112.f, 60.f, 416.f, 3.f, sf::Color(242, 191, 109));
        rect(v, 112.f, 290.f, 416.f, 3.f, sf::Color(242, 191, 109));
        texto(v, titulo, 19, 320.f, 75.f, sf::Color(254, 226, 166), true);
        rect(v, 172.f, 106.f, 296.f, 1.f, sf::Color(126, 185, 190, 140));
        texto(v, descripcion, 14, 320.f, 129.f,
              sf::Color(224, 239, 249), true);
        rect(v, 187.f, 256.f, 266.f, 29.f, sf::Color(58, 146, 147));
        rect(v, 190.f, 259.f, 260.f, 23.f, sf::Color(97, 201, 180));
        texto(v, accion, 13, 320.f, 262.f,
              sf::Color(251, 255, 250), true);
    }
};