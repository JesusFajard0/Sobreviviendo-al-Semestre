#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>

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

// S2-8: Frotar. Minijuego de la actividad domestica "lavar_platos".
// Resolucion logica 640 x 360. No participa en el sorteo de estudio.
class Frotar : public Minijuego
{
public:
    Frotar(StateStack* pila,
           const sf::Font& fuente,
           AlTerminar alTerminar)
        : Minijuego(pila, "lavar_platos", std::move(alTerminar)),
          fuente_(fuente), rng_(std::random_device{}())
    {
        fondoCargado_ = fondo_.loadFromFile(
            "assets/minijuegos/frotar_fondo.png");
        if (!fondoCargado_)
            std::cerr << "[Frotar] No se encontro frotar_fondo.png\n";

        const std::string carpeta = "assets/audio/minijuegos/frotar/";
        const std::array<const char*, 10> nombres = {{
            "frotar.wav", "jabon.wav", "burbuja.wav",
            "enjuagar.wav", "plato_limpio.wav", "inicio.wav",
            "error.wav", "tic.wav", "victoria.wav", "derrota.wav"
        }};

        for (std::size_t i = 0; i < nombres.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(carpeta + nombres[i]))
            {
                std::cerr << "[Frotar] Falta sonido: " << nombres[i] << '\n';
                continue;
            }
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i == Frotado ? 31.f :
                                  (i == Enjuague ? 58.f : 67.f));
        }

        musicaCargada_ = musica_.openFromFile(
            carpeta + "frotar_ambiente.ogg");
        if (musicaCargada_)
        {
#if SFML_VERSION_MAJOR >= 3
            musica_.setLooping(true);
#else
            musica_.setLoop(true);
#endif
            musica_.setVolume(34.f);
        }

        // Sprites independientes. Si falta alguno, hay dibujo de reserva.
        const std::array<const char*, 4> sprites = {{
            "assets/minijuegos/frotar_plato.png",
            "assets/minijuegos/frotar_taza.png",
            "assets/minijuegos/frotar_vaso.png",
            "assets/minijuegos/frotar_sarten.png"
        }};
        for (std::size_t i = 0; i < sprites.size(); ++i)
        {
            spritesCargados_[i] = utensilios_[i].loadFromFile(sprites[i]);
            if (!spritesCargados_[i])
                std::cerr << "[Frotar] No se encontro sprite: "
                          << sprites[i] << '\n';
        }

        generarPlato();
    }

    void handleEvent(const sf::Event& evento) override
    {
#if SFML_VERSION_MAJOR >= 3
        if (const auto* k = evento.getIf<sf::Event::KeyPressed>())
        {
            if (k->code == sf::Keyboard::Key::Escape)
            {
                salir();
                return;
            }
            if (k->code == sf::Keyboard::Key::Enter)
            {
                confirmar();
                return;
            }
            if (k->code == sf::Keyboard::Key::S)
                ponerJabon();
            if (k->code == sf::Keyboard::Key::Space)
                enjuagar();
        }
        if (const auto* m = evento.getIf<sf::Event::MouseButtonPressed>())
        {
            if (m->button == sf::Mouse::Button::Left)
                pulsarRaton(m->position);
        }
        if (const auto* m = evento.getIf<sf::Event::MouseButtonReleased>())
        {
            if (m->button == sf::Mouse::Button::Left)
                frotando_ = false;
        }
        if (const auto* m = evento.getIf<sf::Event::MouseMoved>())
            moverRaton(m->position);
#else
        if (evento.type == sf::Event::KeyPressed)
        {
            if (evento.key.code == sf::Keyboard::Escape)
            {
                salir();
                return;
            }
            if (evento.key.code == sf::Keyboard::Return)
            {
                confirmar();
                return;
            }
            if (evento.key.code == sf::Keyboard::S)
                ponerJabon();
            if (evento.key.code == sf::Keyboard::Space)
                enjuagar();
        }
        if (evento.type == sf::Event::MouseButtonPressed &&
            evento.mouseButton.button == sf::Mouse::Left)
        {
            pulsarRaton({evento.mouseButton.x, evento.mouseButton.y});
        }
        if (evento.type == sf::Event::MouseButtonReleased &&
            evento.mouseButton.button == sf::Mouse::Left)
        {
            frotando_ = false;
        }
        if (evento.type == sf::Event::MouseMoved)
            moverRaton({evento.mouseMove.x, evento.mouseMove.y});
#endif
    }

    void update(float dt) override
    {
        dt = std::clamp(dt, 0.f, .05f);
        animacion_ += dt;
        destello_ = std::max(0.f, destello_ - dt * 2.0f);
        avisoTiempo_ = std::max(0.f, avisoTiempo_ - dt);
        sonidoFrotado_ = std::max(0.f, sonidoFrotado_ - dt);
        burbujaSonido_ = std::max(0.f, burbujaSonido_ - dt);

        for (auto& p : particulas_)
        {
            p.pos.x += p.vel.x * dt;
            p.pos.y += p.vel.y * dt;
            p.vel.y -= 9.f * dt;
            p.vida -= dt;
        }
        particulas_.erase(
            std::remove_if(particulas_.begin(), particulas_.end(),
                           [](const Particula& p) { return p.vida <= 0.f; }),
            particulas_.end());

        // Los 15 segundos son totales: incluyen las transiciones.
        if (fase_ == Fase::Lavando || fase_ == Fase::Transicion)
        {
            restante_ = std::max(0.f, restante_ - dt);
            if (fase_ == Fase::Lavando)
                jabonTiempo_ = std::max(0.f, jabonTiempo_ - dt);
            if (restante_ <= 0.f)
            {
                terminar();
                return;
            }
        }
        if (fase_ == Fase::Transicion)
        {
            transicion_ -= dt;
            if (transicion_ <= 0.f)
            {
                ++platoActual_;
                if (platoActual_ >= TOTAL_PLATOS)
                    terminar();
                else
                {
                    generarPlato();
                    fase_ = Fase::Lavando;
                }
            }
        }
    }

    void draw(sf::RenderWindow& ventana) override
    {
        ventana_ = &ventana;
        vista_ = ventana.getView();

        if (fondoCargado_)
        {
#if SFML_VERSION_MAJOR >= 3
            sf::Sprite s(fondo_);
#else
            sf::Sprite s;
            s.setTexture(fondo_);
#endif
            ventana.draw(s);
        }
        else
            caja(ventana, 0.f, 0.f, 640.f, 360.f, sf::Color(44, 83, 100));

        // Controles siempre accesibles sin oscurecer el fregadero.
        dibujarHUD(ventana);
        dibujarPlato(ventana);
        dibujarParticulas(ventana);
        dibujarControles(ventana);

        if (fase_ == Fase::Transicion)
        {
            texto(ventana, "UTENSILIO LIMPIO!", 23, 320.f, 104.f,
                  sf::Color(248, 250, 195), true);
        }
        if (fase_ == Fase::Portada)
        {
            panel(ventana, "FROTAR: LAVA LOS UTENSILIOS",
                  {"Arrastra la esponja con el clic izquierdo.",
                   "S: jabon X2 durante 3 segundos.",
                   "ESPACIO: enjuaga al superar 95% de limpieza.",
                   "4 utensilios | 15 segundos | minimo 70/100."},
                  "ENTER O CLIC PARA EMPEZAR");
        }
        else if (fase_ == Fase::Resultado)
        {
            const bool aprobado = notaFinal_ >= NOTA_MINIMA;
            panel(ventana,
                  aprobado ? "COCINA IMPECABLE!" : "QUEDARON COSAS SUCIAS",
                  {"Utensilios: " + std::to_string(platosLavados_) + "/4",
                   "Puntuacion: " + std::to_string(notaFinal_) + "/100",
                   aprobado ? "Actividad completada correctamente."
                            : "Intento fallido: sin efectos de la actividad.",
                   "Vuelve al apartamento para continuar."},
                  "ENTER O CLIC PARA CONTINUAR");
        }
    }

private:
    static constexpr float DURACION = 15.f;
    static constexpr int TOTAL_PLATOS = 4; // Plato, taza, vaso, sarten.
    static constexpr int NOTA_MINIMA = 70;
    static constexpr float UMBRAL_ENJUAGUE = .95f;
    static constexpr float PI = 3.14159265358979f;
    static sf::Vector2f centroPlato() { return {320.f, 204.f}; }

    enum class Fase { Portada, Lavando, Transicion, Resultado };
    enum Efecto { Frotado, Jabon, Burbuja, Enjuague,
                  PlatoLimpio, Inicio, Error, Tic, Victoria, Derrota };

    struct Mancha
    {
        sf::Vector2f centro;   // Posicion relativa al centro del plato.
        float radio = 10.f;
        float suciedad = 1.f;
        float inicial = 1.f;
    };
    struct Particula
    {
        sf::Vector2f pos;
        sf::Vector2f vel;
        sf::Color color;
        float radio = 2.f;
        float vida = 1.f;
        float duracion = 1.f;
    };

    const sf::Font& fuente_;
    std::mt19937 rng_;
    sf::Texture fondo_;
    bool fondoCargado_ = false;
    std::array<sf::Texture, 4> utensilios_;
    std::array<bool, 4> spritesCargados_{{false, false, false, false}};
    sf::Music musica_;
    bool musicaCargada_ = false;
    std::array<sf::SoundBuffer, 10> buffers_;
    std::array<std::unique_ptr<sf::Sound>, 10> sonidos_;
    sf::RenderWindow* ventana_ = nullptr;
    sf::View vista_;

    Fase fase_ = Fase::Portada;
    std::vector<Mancha> manchas_;
    std::vector<Particula> particulas_;
    sf::Vector2f cursor_{320.f, 205.f};
    sf::Vector2f anterior_{320.f, 205.f};
    bool frotando_ = false;
    float restante_ = DURACION;
    float jabonTiempo_ = 0.f;
    float animacion_ = 0.f;
    float transicion_ = 0.f;
    float destello_ = 0.f;
    float sonidoFrotado_ = 0.f;
    float burbujaSonido_ = 0.f;
    float avisoTiempo_ = 0.f;
    std::string aviso_;
    int jabones_ = 3;
    int platoActual_ = 0;
    int platosLavados_ = 0;
    int notaFinal_ = 0;

    float aleatorio(float a, float b)
    {
        return std::uniform_real_distribution<float>(a, b)(rng_);
    }

    void sonido(int n)
    {
        if (sonidos_[n])
            sonidos_[n]->play();
    }

    void avisar(std::string m)
    {
        aviso_ = std::move(m);
        avisoTiempo_ = 1.35f;
    }

    static float distancia(sf::Vector2f a, sf::Vector2f b)
    {
        const float x = a.x - b.x;
        const float y = a.y - b.y;
        return std::sqrt(x*x + y*y);
    }

    // Centro y radios interiores de la zona que se puede frotar.
    // Se mantienen dentro de la ceramica/vidrio/metal del sprite.
    struct Zona
    {
        float dx;
        float dy;
        float rx;
        float ry;
    };

    Zona zonaActual() const
    {
        switch (platoActual_)
        {
        case 0: return {  0.f,   0.f, 59.f, 57.f}; // Plato.
        case 1: return {-10.f,   4.f, 39.f, 50.f}; // Taza, sin asa.
        case 2: return {  0.f,   5.f, 35.f, 58.f}; // Vaso.
        default:return {-30.f,  12.f, 55.f, 42.f}; // Interior sarten.
        }
    }

    static const char* nombreUtensilio(int indice)
    {
        const char* nombres[] = {"PLATO", "TAZA", "VASO", "SARTEN"};
        return nombres[std::clamp(indice, 0, 3)];
    }

    // La superficie de lavado es el interior del utensilio,
    // no todo su rectangulo ni, por ejemplo, el asa de la sarten.
    bool dentroUtensilio(sf::Vector2f p, float margen = 0.f) const
    {
        const Zona z = zonaActual();
        const sf::Vector2f c = centroPlato();
        const float x = (p.x - c.x - z.dx) / (z.rx + margen);
        const float y = (p.y - c.y - z.dy) / (z.ry + margen);
        return x*x + y*y <= 1.f;
    }

    void generarPlato()
    {
        manchas_.clear();
        frotando_ = false;
        jabonTiempo_ = 0.f;
        const Zona z = zonaActual();
        // Menos manchas por objeto para que cuatro sean posibles en 15 s.
        const int cantidad = 12 + platoActual_ * 2;
        for (int i = 0; i < cantidad; ++i)
        {
            Mancha m;
            const float ang = aleatorio(0.f, 2.f * PI);
            const float r = std::sqrt(aleatorio(0.f, 1.f)) * .77f;
            m.centro = {z.dx + std::cos(ang) * z.rx * r,
                        z.dy + std::sin(ang) * z.ry * r};
            m.radio = aleatorio(7.f, 11.f);
            m.inicial = aleatorio(.78f, 1.12f);
            m.suciedad = m.inicial;
            manchas_.push_back(m);
        }
        avisar(std::string(nombreUtensilio(platoActual_)) + " " +
               std::to_string(platoActual_ + 1) + " / 4");
    }

    float limpieza() const
    {
        float inicial = 0.f;
        float suciedad = 0.f;
        for (const auto& m : manchas_)
        {
            inicial += m.inicial;
            suciedad += m.suciedad;
        }
        if (inicial <= .001f) return 1.f;
        return std::clamp(1.f - suciedad / inicial, 0.f, 1.f);
    }

    int calcularNota() const
    {
        // El avance general vale 75%; el resto refleja la limpieza
        // del plato en curso. Los platos enjuagados cuentan completos.
        const float proporcion =
            (static_cast<float>(platosLavados_) +
             (platoActual_ < TOTAL_PLATOS ? limpieza() : 0.f)) /
            static_cast<float>(TOTAL_PLATOS);
        return static_cast<int>(std::lround(
            100.f * std::clamp(.75f * (platosLavados_ / 4.f) +
                                    .25f * proporcion, 0.f, 1.f)));
    }

    void empezar()
    {
        fase_ = Fase::Lavando;
        restante_ = DURACION;
        platoActual_ = 0;
        platosLavados_ = 0;
        jabones_ = 3;
        generarPlato();
        if (musicaCargada_) musica_.play();
        sonido(Inicio);
    }

    void confirmar()
    {
        if (fase_ == Fase::Portada)
        {
            empezar();
            return;
        }
        if (fase_ == Fase::Resultado)
        {
            const auto estado = notaFinal_ >= NOTA_MINIMA
                ? EstadoMinijuego::Completado
                : EstadoMinijuego::Fallido;
            finalizar(estado, notaFinal_);
        }
    }

    void salir()
    {
        if (fase_ == Fase::Resultado)
        {
            confirmar();
            return;
        }
        musica_.stop();
        finalizar(EstadoMinijuego::Cancelado, calcularNota());
    }

    void terminar()
    {
        if (fase_ == Fase::Resultado) return;
        notaFinal_ = calcularNota();
        fase_ = Fase::Resultado;
        frotando_ = false;
        musica_.stop();
        sonido(notaFinal_ >= NOTA_MINIMA ? Victoria : Derrota);
    }

    void emitirParticulas(sf::Vector2f pos, int cantidad, sf::Color c,
                          float velocidad = 28.f)
    {
        for (int i = 0; i < cantidad; ++i)
        {
            if (particulas_.size() > 130) break;
            const float ang = aleatorio(-PI, PI);
            const float v = aleatorio(10.f, velocidad);
            const float vida = aleatorio(.35f, .9f);
            particulas_.push_back({pos,
                {std::cos(ang)*v, std::sin(ang)*v},
                c, aleatorio(1.5f, 4.5f), vida, vida});
        }
    }

    void ponerJabon()
    {
        if (fase_ != Fase::Lavando) return;
        if (jabones_ <= 0)
        {
            sonido(Error);
            avisar("NO QUEDA JABON");
            return;
        }
        --jabones_;
        jabonTiempo_ = 3.f;
        sonido(Jabon);
        avisar("ESPUMA EXTRA: X2 LIMPIEZA");
        for (int i = 0; i < 8; ++i)
        {
            const Zona z = zonaActual();
            sf::Vector2f p = centroPlato();
            p.x += z.dx + aleatorio(-z.rx * .75f, z.rx * .75f);
            p.y += z.dy + aleatorio(-z.ry * .75f, z.ry * .75f);
            emitirParticulas(p, 3, sf::Color(210, 252, 255), 18.f);
        }
    }

    void enjuagar()
    {
        if (fase_ != Fase::Lavando) return;
        if (limpieza() + .0001f < UMBRAL_ENJUAGUE)
        {
            avisar("FROTA HASTA EL 95% PARA ENJUAGAR");
            sonido(Error);
            return;
        }
        ++platosLavados_;
        destello_ = 1.f;
        transicion_ = .30f;
        fase_ = Fase::Transicion;
        frotando_ = false;
        sonido(Enjuague);
        sonido(PlatoLimpio);
        for (int i = 0; i < 24; ++i)
        {
            const Zona z = zonaActual();
            sf::Vector2f p = centroPlato();
            p.x += z.dx + aleatorio(-z.rx * .80f, z.rx * .80f);
            p.y += z.dy + aleatorio(-z.ry * .80f, z.ry * .80f);
            emitirParticulas(p, 2, sf::Color(225, 251, 245), 60.f);
        }
    }

    sf::Vector2f coordenadas(sf::Vector2i pixel) const
    {
        return ventana_ ? ventana_->mapPixelToCoords(pixel, vista_)
                        : sf::Vector2f(static_cast<float>(pixel.x),
                                       static_cast<float>(pixel.y));
    }

    void pulsarRaton(sf::Vector2i pixel)
    {
        const auto p = coordenadas(pixel);
        cursor_ = p;
        anterior_ = p;
        if (fase_ == Fase::Portada || fase_ == Fase::Resultado)
        {
            confirmar();
            return;
        }
        if (fase_ != Fase::Lavando) return;
        if (p.x >= 18.f && p.x <= 153.f && p.y >= 318.f && p.y <= 356.f)
        {
            ponerJabon();
            return;
        }
        if (p.x >= 462.f && p.x <= 624.f && p.y >= 318.f && p.y <= 356.f)
        {
            enjuagar();
            return;
        }
        frotando_ = dentroUtensilio(p, 12.f);
    }

    void moverRaton(sf::Vector2i pixel)
    {
        const auto p = coordenadas(pixel);
        cursor_ = p;
        if (frotando_ && fase_ == Fase::Lavando)
            frotarSegmento(anterior_, p);
        anterior_ = p;
    }

    void frotarSegmento(sf::Vector2f a, sf::Vector2f b)
    {
        const float largo = distancia(a, b);
        if (largo < 1.f || largo > 180.f) return;
        const int muestras = std::max(1, static_cast<int>(std::ceil(largo / 4.f)));
        const float multiplicador = jabonTiempo_ > 0.f ? 2.f : 1.f;
        int tocadas = 0;
        for (int k = 0; k <= muestras; ++k)
        {
            const float t = static_cast<float>(k) / muestras;
            const sf::Vector2f p{a.x + (b.x-a.x)*t,
                                 a.y + (b.y-a.y)*t};
            if (!dentroUtensilio(p, 5.f)) continue;
            bool quito = false;
            for (auto& m : manchas_)
            {
                const sf::Vector2f centroM{
                    centroPlato().x + m.centro.x,
                    centroPlato().y + m.centro.y};
                if (m.suciedad > 0.f && distancia(p, centroM) < m.radio + 8.f)
                {
                    m.suciedad = std::max(0.f, m.suciedad - .047f * multiplicador);
                    quito = true;
                    ++tocadas;
                }
            }
            if (quito && k % 3 == 0)
            {
                emitirParticulas(p, 1,
                    jabonTiempo_ > 0.f ? sf::Color(228, 254, 255)
                                       : sf::Color(188, 235, 243), 16.f);
            }
        }
        if (tocadas > 0)
        {
            if (sonidoFrotado_ <= 0.f)
            {
                sonido(Frotado);
                sonidoFrotado_ = .18f;
            }
            if (burbujaSonido_ <= 0.f && jabonTiempo_ > 0.f)
            {
                sonido(Burbuja);
                burbujaSonido_ = 1.0f;
            }
            if (limpieza() >= UMBRAL_ENJUAGUE && avisoTiempo_ <= 0.f)
            {
                avisar("LISTO! PULSA ESPACIO PARA ENJUAGAR");
                sonido(Tic);
            }
        }
    }

    static void caja(sf::RenderWindow& w, float x, float y,
                     float ancho, float alto, sf::Color c)
    {
        sf::RectangleShape r({ancho, alto});
        r.setPosition({x, y});
        r.setFillColor(c);
        w.draw(r);
    }

    static void circulo(sf::RenderWindow& w, sf::Vector2f p,
                        float radio, sf::Color c)
    {
        sf::CircleShape s(radio, 48);
        s.setPosition({p.x - radio, p.y - radio});
        s.setFillColor(c);
        w.draw(s);
    }

    void texto(sf::RenderWindow& w, const std::string& cadena,
               unsigned tam, float x, float y, sf::Color c, bool centrado = false)
    {
        sf::Text t = crearTexto(fuente_, cadena, tam);
        t.setFillColor(c);
        t.setOutlineColor(sf::Color(18, 35, 47, 180));
        t.setOutlineThickness(.5f);
        if (centrado) x -= anchoTexto(t) * .5f;
        t.setPosition({x, y});
        w.draw(t);
    }

    void dibujarHUD(sf::RenderWindow& w)
    {
        caja(w, 0.f, 0.f, 640.f, 70.f, sf::Color(16, 34, 42, 228));
        caja(w, 0.f, 65.f, 640.f, 3.f, sf::Color(229, 190, 116, 235));
        texto(w, "FROTAR", 23, 21.f, 8.f, sf::Color(254, 224, 156));
        texto(w, std::string(nombreUtensilio(platoActual_)) + " " +
              std::to_string(std::min(4, platoActual_ + 1)) + "/4",
              12, 24.f, 41.f, sf::Color(223, 250, 253));
        texto(w, "LIMPIEZA", 12, 208.f, 12.f, sf::Color(225, 244, 247));
        caja(w, 208.f, 35.f, 176.f, 13.f, sf::Color(35, 64, 73));
        caja(w, 210.f, 37.f, 172.f * limpieza(), 9.f,
             limpieza() >= UMBRAL_ENJUAGUE ? sf::Color(102, 241, 167)
                                            : sf::Color(114, 203, 241));
        texto(w, std::to_string(static_cast<int>(std::lround(100.f*limpieza()))) + "%",
              11, 296.f, 49.f, sf::Color(242, 251, 255), true);
        texto(w, "TIEMPO", 12, 475.f, 10.f, sf::Color(250, 232, 200));
        texto(w, std::to_string(static_cast<int>(std::ceil(restante_))) + "s",
              22, 586.f, 8.f,
              restante_ < 11.f ? sf::Color(255, 115, 100)
                                : sf::Color(250, 245, 212));
        caja(w, 463.f, 39.f, 158.f, 11.f, sf::Color(67, 55, 56));
        caja(w, 465.f, 41.f, 154.f * restante_ / DURACION, 7.f,
             restante_ < 11.f ? sf::Color(255, 107, 105)
                               : sf::Color(253, 192, 110));
        if (avisoTiempo_ > 0.f && fase_ == Fase::Lavando)
        {
            caja(w, 150.f, 81.f, 340.f, 26.f, sf::Color(17, 45, 58, 210));
            texto(w, aviso_, 13, 320.f, 85.f, sf::Color(255, 241, 182), true);
        }
    }

    void dibujarPlato(sf::RenderWindow& w)
    {
        const sf::Vector2f p = centroPlato();
        const int tipo = std::clamp(platoActual_, 0, 3);
        if (spritesCargados_[tipo])
        {
#if SFML_VERSION_MAJOR >= 3
            sf::Sprite sprite(utensilios_[tipo]);
#else
            sf::Sprite sprite;
            sprite.setTexture(utensilios_[tipo]);
#endif
            const auto tam = utensilios_[tipo].getSize();
            sprite.setPosition({p.x - static_cast<float>(tam.x) * .5f,
                                p.y - static_cast<float>(tam.y) * .5f});
            w.draw(sprite);
        }
        else
        {
            // Imagen no encontrada: dibujo alternativo para poder jugar.
            if (tipo == 0)
            {
                circulo(w, {p.x + 5.f, p.y + 7.f}, 85.f,
                        sf::Color(10, 33, 43, 140));
                circulo(w, p, 80.f, sf::Color(230, 197, 144));
                circulo(w, p, 73.f, sf::Color(243, 241, 225));
                circulo(w, p, 64.f, sf::Color(190, 220, 208));
                circulo(w, p, 59.f, sf::Color(255, 249, 228));
            }
            else if (tipo == 1)
            {
                circulo(w, {p.x + 55.f, p.y - 3.f}, 23.f,
                        sf::Color(231, 191, 135));
                circulo(w, {p.x + 55.f, p.y - 3.f}, 15.f,
                        sf::Color(24, 94, 109));
                caja(w, p.x - 58.f, p.y - 68.f, 112.f, 142.f,
                     sf::Color(236, 223, 198));
                caja(w, p.x - 48.f, p.y - 58.f, 91.f, 119.f,
                     sf::Color(245, 237, 212));
                circulo(w, {p.x - 5.f, p.y - 58.f}, 51.f,
                        sf::Color(198, 157, 125));
                circulo(w, {p.x - 5.f, p.y - 58.f}, 42.f,
                        sf::Color(154, 122, 105));
            }
            else if (tipo == 2)
            {
                caja(w, p.x - 53.f, p.y - 77.f, 106.f, 155.f,
                     sf::Color(74, 177, 201, 205));
                caja(w, p.x - 45.f, p.y - 70.f, 90.f, 139.f,
                     sf::Color(161, 233, 228, 220));
                caja(w, p.x - 30.f, p.y - 67.f, 14.f, 125.f,
                     sf::Color(235, 255, 250, 170));
            }
            else
            {
                caja(w, p.x + 18.f, p.y - 9.f, 101.f, 18.f,
                     sf::Color(181, 108, 61));
                circulo(w, {p.x - 30.f, p.y + 12.f}, 74.f,
                        sf::Color(29, 31, 46));
                circulo(w, {p.x - 30.f, p.y + 12.f}, 63.f,
                        sf::Color(104, 104, 117));
                circulo(w, {p.x - 30.f, p.y + 12.f}, 56.f,
                        sf::Color(57, 57, 72));
            }
        }
        for (const auto& m : manchas_)
        {
            const float a = std::clamp(m.suciedad / m.inicial, 0.f, 1.f);
            if (a < .02f) continue;
            const sf::Vector2f c{p.x + m.centro.x, p.y + m.centro.y};
            const auto alfa = static_cast<std::uint8_t>(std::min(240.f, 230.f*a));
            circulo(w, c, m.radio, sf::Color(109, 66, 35, alfa));
            circulo(w, {c.x - 2.f, c.y + 2.f}, m.radio*.61f,
                    sf::Color(174, 104, 55, alfa));
            circulo(w, {c.x + 3.f, c.y - 2.f}, m.radio*.24f,
                    sf::Color(73, 51, 29, alfa));
        }
        if (jabonTiempo_ > 0.f && fase_ == Fase::Lavando)
        {
            const float op = std::min(1.f, jabonTiempo_ / 2.f);
            for (int i = 0; i < 16; ++i)
            {
                const float ang = animacion_ * .48f + (2.f*PI*i/16.f);
                const Zona z = zonaActual();
                const float r = .30f + static_cast<float>((i*19)%42)/75.f;
                circulo(w, {p.x + z.dx + std::cos(ang)*z.rx*r,
                            p.y + z.dy + std::sin(ang)*z.ry*r},
                        3.f + static_cast<float>(i%4),
                        sf::Color(227, 252, 255,
                                  static_cast<std::uint8_t>(105.f*op)));
            }
        }
        if (destello_ > 0.f)
            circulo(w, p, 79.f, sf::Color(240, 255, 236,
                static_cast<std::uint8_t>(85.f*destello_)));

        if (frotando_ && fase_ == Fase::Lavando)
        {
            // Esponja animada, separada del fondo.
            const sf::Vector2f c = cursor_;
            caja(w, c.x - 15.f, c.y - 6.f, 32.f, 19.f,
                 sf::Color(35, 91, 75, 230));
            caja(w, c.x - 15.f, c.y - 13.f, 32.f, 12.f,
                 sf::Color(255, 211, 75));
            caja(w, c.x - 11.f, c.y - 11.f, 24.f, 3.f,
                 sf::Color(255, 243, 138));
        }
    }

    void dibujarParticulas(sf::RenderWindow& w)
    {
        for (const auto& p : particulas_)
        {
            sf::Color c = p.color;
            c.a = static_cast<std::uint8_t>(
                210.f * std::clamp(p.vida / p.duracion, 0.f, 1.f));
            circulo(w, p.pos, p.radio, c);
        }
    }

    void dibujarControles(sf::RenderWindow& w)
    {
        caja(w, 0.f, 314.f, 640.f, 46.f, sf::Color(17, 35, 46, 222));
        caja(w, 0.f, 314.f, 640.f, 2.f, sf::Color(221, 187, 115));
        const bool activo = fase_ == Fase::Lavando;
        caja(w, 18.f, 320.f, 135.f, 34.f,
             activo && jabones_ > 0 ? sf::Color(38, 130, 141)
                                    : sf::Color(65, 84, 96));
        texto(w, "S  JABON x" + std::to_string(jabones_),
              12, 85.f, 328.f, sf::Color(250, 250, 233), true);
        texto(w, "ARRASTRA EL MOUSE", 12, 307.f, 324.f,
              sf::Color(254, 231, 191), true);
        texto(w, "PARA FROTAR", 11, 307.f, 340.f,
              sf::Color(226, 244, 237), true);
        caja(w, 462.f, 320.f, 162.f, 34.f,
             activo && limpieza() >= UMBRAL_ENJUAGUE
                  ? sf::Color(51, 165, 120)
                  : sf::Color(65, 84, 96));
        texto(w, "ESPACIO ENJUAGAR", 12, 543.f, 328.f,
              sf::Color(248, 253, 236), true);
    }

    void panel(sf::RenderWindow& w, const std::string& titulo,
               const std::array<std::string,4>& lineas,
               const std::string& accion)
    {
        caja(w, 89.f, 76.f, 462.f, 230.f, sf::Color(5, 26, 34, 240));
        caja(w, 94.f, 81.f, 452.f, 220.f, sf::Color(223, 175, 107));
        caja(w, 97.f, 84.f, 446.f, 214.f, sf::Color(25, 55, 64));
        caja(w, 98.f, 84.f, 444.f, 4.f, sf::Color(113, 222, 212));
        texto(w, titulo, 21, 320.f, 101.f, sf::Color(255, 228, 172), true);
        for (int i = 0; i < 4; ++i)
        {
            texto(w, lineas[i], 14, 320.f, 150.f + i*20.f,
                  sf::Color(224, 244, 235), true);
        }
        caja(w, 165.f, 254.f, 310.f, 31.f, sf::Color(61, 167, 149));
        caja(w, 168.f, 257.f, 304.f, 25.f, sf::Color(82, 190, 160));
        texto(w, accion, 14, 320.f, 259.f, sf::Color(253, 255, 246), true);
    }
};
