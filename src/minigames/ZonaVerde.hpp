#pragma once

// S2-8 — ZONA VERDE: ejercicio en casa.
// C++17 / SFML 2.x y 3.x. Resolucion logica: 640 x 360.
// No necesita .cpp ni cambios en CMakeLists.txt.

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

class ZonaVerde : public Minijuego
{
public:
    ZonaVerde(StateStack* pila, const sf::Font& fuente,
              AlTerminar alTerminar)
        : Minijuego(pila, "ejercicio", std::move(alTerminar)),
          fuente_(fuente), azar_(std::random_device{}())
    {
        fondoCargado_ = fondo_.loadFromFile(
            "assets/minijuegos/zona_verde_fondo.png");
        if (!fondoCargado_)
            std::cerr << "[ZonaVerde] Falta zona_verde_fondo.png\n";

        const std::string carpeta = "assets/audio/minijuegos/zona_verde/";
        const std::array<const char*, 9> archivos = {{
            "inicio.wav", "impulso.wav", "en_zona.wav",
            "combo.wav", "salida.wav", "fatiga.wav",
            "etapa.wav", "victoria.wav", "derrota.wav"
        }};
        for (std::size_t i = 0; i < archivos.size(); ++i)
        {
            if (!buffers_[i].loadFromFile(carpeta + archivos[i]))
            {
                std::cerr << "[ZonaVerde] Falta sonido " << archivos[i] << '\n';
                continue;
            }
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i] = std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i] = std::make_unique<sf::Sound>();
            sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i == Impulso ? 26.f :
                                   (i == Salida ? 42.f : 58.f));
        }
        musicaCargada_ = musica_.openFromFile(
            carpeta + "zona_verde_ambiente.ogg");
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
            teclaAbajo_ = false;
            pAbajo_ = false;
            return;
        }
        if (const auto* k = evento.getIf<sf::Event::KeyPressed>())
        {
            if (k->code == sf::Keyboard::Key::Escape)
            {
                salir();
                return;
            }
            if (k->code == sf::Keyboard::Key::P && !pAbajo_)
            {
                pAbajo_ = true;
                alternarPausaJuego();
                return;
            }
            if (pausado_)
            {
                if (k->code == sf::Keyboard::Key::Enter ||
                    k->code == sf::Keyboard::Key::Space)
                    reanudarJuego();
                return;
            }
            if (k->code == sf::Keyboard::Key::Enter)
            {
                confirmar();
                return;
            }
            if (k->code == sf::Keyboard::Key::Space && !teclaAbajo_)
            {
                teclaAbajo_ = true;
                pulsar();
            }
        }
        if (const auto* k = evento.getIf<sf::Event::KeyReleased>())
        {
            if (k->code == sf::Keyboard::Key::Space)
                teclaAbajo_ = false;
            if (k->code == sf::Keyboard::Key::P)
                pAbajo_ = false;
        }
        if (const auto* m = evento.getIf<sf::Event::MouseButtonPressed>())
        {
            if (m->button == sf::Mouse::Button::Left)
                clic(m->position);
        }
#else
        if (evento.type == sf::Event::LostFocus)
        {
            pausarJuego();
            teclaAbajo_ = false;
            pAbajo_ = false;
            return;
        }
        if (evento.type == sf::Event::KeyPressed)
        {
            if (evento.key.code == sf::Keyboard::Escape)
            {
                salir();
                return;
            }
            if (evento.key.code == sf::Keyboard::P && !pAbajo_)
            {
                pAbajo_ = true;
                alternarPausaJuego();
                return;
            }
            if (pausado_)
            {
                if (evento.key.code == sf::Keyboard::Return ||
                    evento.key.code == sf::Keyboard::Space)
                    reanudarJuego();
                return;
            }
            if (evento.key.code == sf::Keyboard::Return)
            {
                confirmar();
                return;
            }
            if (evento.key.code == sf::Keyboard::Space && !teclaAbajo_)
            {
                teclaAbajo_ = true;
                pulsar();
            }
        }
        if (evento.type == sf::Event::KeyReleased)
        {
            if (evento.key.code == sf::Keyboard::Space)
                teclaAbajo_ = false;
            if (evento.key.code == sf::Keyboard::P)
                pAbajo_ = false;
        }
        if (evento.type == sf::Event::MouseButtonPressed &&
            evento.mouseButton.button == sf::Mouse::Left)
            clic({evento.mouseButton.x, evento.mouseButton.y});
#endif
    }

    void update(float dt) override
    {
        dt = std::clamp(dt, 0.f, .06f);
        if (pausado_)
            return;

        animacion_ += dt;
        brillo_ = std::max(0.f, brillo_ - dt * 2.5f);
        sacudida_ = std::max(0.f, sacudida_ - dt * 3.f);
        avisoDuracion_ = std::max(0.f, avisoDuracion_ - dt);
        cooldownPulso_ = std::max(0.f, cooldownPulso_ - dt);
        cooldownSonidos_ = std::max(0.f, cooldownSonidos_ - dt);

        for (auto& p : particulas_)
        {
            p.pos.x += p.vel.x * dt;
            p.pos.y += p.vel.y * dt;
            p.vel.y += 28.f * dt;
            p.vida -= dt;
        }
        particulas_.erase(
            std::remove_if(particulas_.begin(), particulas_.end(),
                [](const Particula& p) { return p.vida <= 0.f; }),
            particulas_.end());

        if (fase_ != Fase::Jugando)
            return;

        tiempo_ = std::min(DURACION, tiempo_ + dt);
        desdeUltimaPulsacion_ += dt;
        fatiga_ = std::max(0.f, fatiga_ - 7.0f * dt);

        const int etapaNueva = tiempo_ < 8.f ? 0 : (tiempo_ < 17.f ? 1 : 2);
        if (etapaNueva != etapa_)
        {
            etapa_ = etapaNueva;
            sonido(Etapa);
            avisar(etapa_ == 1 ? "SUBE EL RITMO" : "ULTIMO ESFUERZO");
            brillo_ = .75f;
        }

        // El indicador pierde fuerza constantemente.
        const float caida = (etapa_ == 0 ? 23.f :
                              (etapa_ == 1 ? 27.f : 31.f));
        fuerza_ = std::clamp(
            fuerza_ - caida * (1.f + fatiga_ * .0015f) * dt,
            0.f, 100.f);

        const bool ahoraDentro = enZona();
        if (ahoraDentro)
        {
            segundosEnVerde_ += dt;
            rachaActual_ += dt;
            mejorRacha_ = std::max(mejorRacha_, rachaActual_);
            tiempoCombo_ += dt;
            if (tiempoCombo_ >= 3.f)
            {
                tiempoCombo_ -= 3.f;
                ++combos_;
                sonido(Combo);
                brillo_ = 1.f;
                emitirParticulas({490.f, 169.f}, 9,
                                 sf::Color(118, 253, 179));
                avisar("RITMO PERFECTO!");
            }
            if (!estabaDentro_ && cooldownSonidos_ <= 0.f)
            {
                sonido(EnZona);
                cooldownSonidos_ = .55f;
                emitirParticulas({490.f, 173.f}, 5,
                                 sf::Color(141, 248, 189));
            }
        }
        else
        {
            if (estabaDentro_ && tiempo_ > 1.f)
            {
                ++salidas_;
                sonido(Salida);
                sacudida_ = .35f;
            }
            rachaActual_ = 0.f;
            tiempoCombo_ = 0.f;
        }
        estabaDentro_ = ahoraDentro;

        if (tiempo_ >= DURACION)
            terminar();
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
        else
        {
            caja(ventana, 0.f, 0.f, 640.f, 360.f,
                 sf::Color(40, 34, 63));
        }

        dibujarPersonaje(ventana);
        dibujarPanel(ventana);

        if (pausado_)
        {
            panel(ventana, "PAUSA",
                  {"Rutina detenida.",
                   "La musica y el temporizador estan en pausa.",
                   "P / ENTER / ESPACIO para continuar.",
                   puedeCancelarConEscape()
                       ? "ESC para salir (admin)."
                       : "Completa los 25 segundos para salir."},
                  "CONTINUAR");
        }
        else if (fase_ == Fase::Portada)
        {
            panel(ventana, "ZONA VERDE",
                  {"Pulsa ESPACIO repetidamente para subir la fuerza.",
                   "La fuerza baja sola: mantenla en el VERDE.",
                   "No pulses demasiado rapido: acumulas fatiga.",
                   "25 segundos | nota minima 70/100"},
                  "ENTER O CLIC PARA EMPEZAR");
        }
        else if (fase_ == Fase::Resultado)
        {
            const bool aprobado = notaFinal_ >= NOTA_MINIMA;
            panel(ventana,
                  aprobado ? "ENTRENAMIENTO COMPLETADO" : "SIN CONTROL DEL RITMO",
                  {"Nota: " + std::to_string(notaFinal_) + "/100",
                   "Tiempo en verde: " +
                    std::to_string(static_cast<int>(std::lround(segundosEnVerde_))) +
                    " de 25 segundos",
                   "Mejor racha: " +
                    std::to_string(static_cast<int>(std::lround(mejorRacha_))) +
                    " segundos | Salidas: " + std::to_string(salidas_),
                   aprobado ? "Actividad completada." : "Intento sin recompensa."},
                  "ENTER O CLIC PARA CONTINUAR");
        }
    }

private:
    static constexpr float DURACION = 25.f;
    static constexpr int NOTA_MINIMA = 70;
    static constexpr float PI = 3.14159265359f;

    enum class Fase { Portada, Jugando, Resultado };
    enum Audio { Inicio, Impulso, EnZona, Combo, Salida, Fatiga, Etapa,
                 Victoria, Derrota };

    struct Particula
    {
        sf::Vector2f pos;
        sf::Vector2f vel;
        sf::Color color;
        float vida = 1.f;
        float maxima = 1.f;
        float tam = 2.f;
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
    Fase fase_ = Fase::Portada;
    std::vector<Particula> particulas_;

    bool teclaAbajo_ = false;
    bool pAbajo_ = false;
    bool estabaDentro_ = true;
    float tiempo_ = 0.f;
    float fuerza_ = 52.f;
    float fatiga_ = 0.f;
    float segundosEnVerde_ = 0.f;
    float rachaActual_ = 0.f;
    float mejorRacha_ = 0.f;
    float tiempoCombo_ = 0.f;
    float desdeUltimaPulsacion_ = 1.f;
    float cooldownPulso_ = 0.f;
    float cooldownSonidos_ = 0.f;
    float animacion_ = 0.f;
    float brillo_ = 0.f;
    float sacudida_ = 0.f;
    float avisoDuracion_ = 0.f;
    std::string aviso_;
    int etapa_ = 0;
    int salidas_ = 0;
    int combos_ = 0;
    int pulsaciones_ = 0;
    int notaFinal_ = 0;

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

    void detenerSonidos()
    {
        for (auto& s : sonidos_)
            if (s) s->stop();
    }

    static void caja(sf::RenderWindow& w, float x, float y,
                     float a, float h, sf::Color c)
    {
        sf::RectangleShape r({a, h});
        r.setPosition({x, y});
        r.setFillColor(c);
        w.draw(r);
    }

    static void circulo(sf::RenderWindow& w, sf::Vector2f p,
                        float r, sf::Color c)
    {
        sf::CircleShape forma(r, 24);
        forma.setPosition({p.x-r, p.y-r});
        forma.setFillColor(c);
        w.draw(forma);
    }

    // Dibuja un brazo o una pierna como una banda de cuatro vertices.
    static void segmento(sf::RenderWindow& w,
                         sf::Vector2f a, sf::Vector2f b,
                         float grosor, sf::Color c)
    {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float mag = std::max(.001f, std::sqrt(dx*dx + dy*dy));
        const float px = -dy / mag * grosor * .5f;
        const float py =  dx / mag * grosor * .5f;
        sf::ConvexShape s(4);
        s.setPoint(0, {a.x+px, a.y+py});
        s.setPoint(1, {a.x-px, a.y-py});
        s.setPoint(2, {b.x-px, b.y-py});
        s.setPoint(3, {b.x+px, b.y+py});
        s.setFillColor(c);
        w.draw(s);
    }

    void texto(sf::RenderWindow& w, const std::string& s,
               unsigned tam, float x, float y, sf::Color color,
               bool centro = false)
    {
        sf::Text t = crearTexto(fuente_, s, tam);
        t.setFillColor(color);
        t.setOutlineThickness(.5f);
        t.setOutlineColor(sf::Color(10, 18, 36));
        if (centro) x -= anchoTexto(t) * .5f;
        t.setPosition({x, y});
        w.draw(t);
    }

    void sonido(int indice)
    {
        if (sonidos_[indice])
            sonidos_[indice]->play();
    }

    void avisar(const std::string& mensaje)
    {
        aviso_ = mensaje;
        avisoDuracion_ = 1.15f;
    }

    float centroZona() const
    {
        if (etapa_ == 0) return 53.f;
        if (etapa_ == 1)
            return 51.f + 4.f * std::sin(tiempo_ * .55f);
        return 55.f + 6.5f * std::sin(tiempo_ * 1.15f);
    }

    float anchoZona() const
    {
        return etapa_ == 0 ? 30.f : (etapa_ == 1 ? 24.f : 19.f);
    }

    bool enZona() const
    {
        return std::fabs(fuerza_ - centroZona()) <= anchoZona() * .5f;
    }

    void emitirParticulas(sf::Vector2f origen, int cantidad, sf::Color color)
    {
        std::uniform_real_distribution<float> a(-42.f, 42.f);
        std::uniform_real_distribution<float> b(-70.f, -16.f);
        for (int i = 0; i < cantidad && particulas_.size() < 100; ++i)
        {
            Particula p;
            p.pos = origen;
            p.vel = {a(azar_), b(azar_)};
            p.color = color;
            p.maxima = .4f + static_cast<float>(i % 5) * .09f;
            p.vida = p.maxima;
            p.tam = 1.3f + static_cast<float>(i % 3);
            particulas_.push_back(p);
        }
    }

    void pulsar()
    {
        if (fase_ != Fase::Jugando || pausado_ || cooldownPulso_ > 0.f)
            return;

        // Una sola pulsacion por pulsado fisico; limite contra auto-repeat.
        cooldownPulso_ = .08f;
        const bool apresurado = desdeUltimaPulsacion_ < .17f;
        desdeUltimaPulsacion_ = 0.f;
        fatiga_ = std::clamp(fatiga_ + (apresurado ? 8.5f : 2.4f), 0.f, 100.f);

        // La fatiga excesiva resta eficacia a cada pulsacion.
        const float empuje = 10.5f * (1.f - .27f * fatiga_ / 100.f);
        fuerza_ = std::clamp(fuerza_ + empuje, 0.f, 100.f);
        ++pulsaciones_;
        sonido(Impulso);

        if (apresurado && fatiga_ >= 72.f)
        {
            sonido(Fatiga);
            avisar("BAJA EL RITMO!");
            sacudida_ = .5f;
        }
        if (fuerza_ >= 96.f)
        {
            avisar("DEMASIADA FUERZA!");
            sacudida_ = .5f;
        }
    }

    void iniciar()
    {
        pausado_ = false;
        fase_ = Fase::Jugando;
        tiempo_ = 0.f;
        fuerza_ = 52.f;
        fatiga_ = 0.f;
        segundosEnVerde_ = 0.f;
        rachaActual_ = 0.f;
        mejorRacha_ = 0.f;
        tiempoCombo_ = 0.f;
        desdeUltimaPulsacion_ = 1.f;
        teclaAbajo_ = false;
        estabaDentro_ = true;
        etapa_ = salidas_ = combos_ = pulsaciones_ = notaFinal_ = 0;
        particulas_.clear();
        sonido(Inicio);
        avisar("ENCUENTRA TU RITMO!");
        if (musicaCargada_) musica_.play();
    }

    void terminar()
    {
        // Nota: porcentaje de tiempo en zona menos penalizaciones suaves.
        const float base = 100.f * segundosEnVerde_ / DURACION;
        const float penalizacion = std::min(8.f, .55f * salidas_);
        notaFinal_ = std::clamp(
            static_cast<int>(std::lround(base - penalizacion)), 0, 100);
        pausado_ = false;
        fase_ = Fase::Resultado;
        musica_.stop();
        sonido(notaFinal_ >= NOTA_MINIMA ? Victoria : Derrota);
    }

    void confirmar()
    {
        if (fase_ == Fase::Portada) iniciar();
        else if (fase_ == Fase::Resultado)
        {
            pausado_ = false;
            musica_.stop();
            detenerSonidos();
            const auto estado = notaFinal_ >= NOTA_MINIMA
                ? EstadoMinijuego::Completado : EstadoMinijuego::Fallido;
            finalizar(estado, notaFinal_);
        }
    }

    void salir()
    {
        if (fase_ == Fase::Resultado)
            confirmar();
        else if (puedeCancelarConEscape())
        {
            pausado_ = false;
            musica_.stop();
            detenerSonidos();
            finalizar(EstadoMinijuego::Cancelado);
        }
    }

    void clic(sf::Vector2i pixel)
    {
        if (ventana_ == nullptr) return;
        const sf::Vector2f p = ventana_->mapPixelToCoords(pixel, vista_);
        if (pausado_)
        {
            if (p.x >= 175.f && p.x <= 467.f &&
                p.y >= 261.f && p.y <= 287.f)
                reanudarJuego();
            return;
        }
        if (fase_ == Fase::Portada || fase_ == Fase::Resultado)
        {
            confirmar();
            return;
        }
        // Alternativa a ESPACIO: pulsar el boton de la pantalla.
        if (p.x >= 410.f && p.x <= 581.f &&
            p.y >= 264.f && p.y <= 291.f)
            pulsar();
    }

    void dibujarPersonaje(sf::RenderWindow& w)
    {
        // Personaje original dibujado por geometria: animacion funcional,
        // no sprite fijo. El brazo sube con la fuerza indicada.
        const float t = fuerza_ / 100.f;
        const float bob = fase_ == Fase::Jugando ? std::sin(animacion_*5.f)*1.5f : 0.f;
        const float yH = 207.f - 64.f * t + bob;

        // Sombra, zapatillas y piernas.
        caja(w, 153.f, 308.f, 139.f, 7.f, sf::Color(23, 48, 54, 110));
        segmento(w, {201.f, 262.f}, {187.f, 295.f}, 15.f,
                 sf::Color(43, 49, 91));
        segmento(w, {226.f, 262.f}, {238.f, 295.f}, 15.f,
                 sf::Color(43, 49, 91));
        caja(w, 169.f, 292.f, 28.f, 10.f, sf::Color(239, 235, 221));
        caja(w, 230.f, 292.f, 30.f, 10.f, sf::Color(239, 235, 221));
        caja(w, 170.f, 298.f, 28.f, 3.f, sf::Color(54, 178, 173));
        caja(w, 230.f, 298.f, 30.f, 3.f, sf::Color(54, 178, 173));

        // Torso, camiseta y cintura.
        caja(w, 186.f, 211.f + bob, 55.f, 56.f,
             sf::Color(26, 39, 74));
        caja(w, 191.f, 216.f + bob, 45.f, 45.f,
             sf::Color(60, 193, 165));
        caja(w, 202.f, 220.f + bob, 22.f, 5.f,
             sf::Color(148, 246, 202));
        caja(w, 192.f, 259.f + bob, 46.f, 7.f,
             sf::Color(39, 62, 91));

        // Cabeza y cabello.
        caja(w, 199.f, 177.f + bob, 27.f, 36.f,
             sf::Color(239, 170, 119));
        caja(w, 195.f, 171.f + bob, 34.f, 12.f,
             sf::Color(42, 33, 53));
        caja(w, 195.f, 178.f + bob, 7.f, 13.f,
             sf::Color(42, 33, 53));
        caja(w, 219.f, 188.f + bob, 3.f, 3.f,
             sf::Color(32, 32, 49));
        caja(w, 208.f, 188.f + bob, 3.f, 3.f,
             sf::Color(32, 32, 49));
        if (fatiga_ > 55.f)
            circulo(w, {232.f, 192.f+bob}, 3.5f,
                    sf::Color(124, 233, 251, 190));

        // Brazos articulados y pesa que sube/baja.
        segmento(w, {188.f, 223.f+bob}, {174.f, 237.f+bob},
                 12.f, sf::Color(240, 174, 128));
        segmento(w, {174.f, 237.f+bob}, {181.f, yH+5.f},
                 11.f, sf::Color(240, 174, 128));
        segmento(w, {238.f, 223.f+bob}, {255.f, 237.f+bob},
                 12.f, sf::Color(240, 174, 128));
        segmento(w, {255.f, 237.f+bob}, {249.f, yH+5.f},
                 11.f, sf::Color(240, 174, 128));
        caja(w, 172.f, yH+1.f, 85.f, 5.f, sf::Color(201, 207, 225));
        caja(w, 171.f, yH-5.f, 12.f, 18.f, sf::Color(41, 44, 63));
        caja(w, 244.f, yH-5.f, 12.f, 18.f, sf::Color(41, 44, 63));
        caja(w, 167.f, yH-2.f, 6.f, 12.f, sf::Color(84, 91, 120));
        caja(w, 256.f, yH-2.f, 6.f, 12.f, sf::Color(84, 91, 120));

        if (enZona() && fase_ == Fase::Jugando)
        {
            circulo(w, {215.f, yH-15.f}, 2.2f,
                    sf::Color(148, 251, 179, 195));
        }
    }

    void dibujarPanel(sf::RenderWindow& w)
    {
        // La ilustracion ya trae un tablero al lado derecho.
        const sf::Color claro(243, 241, 232);
        const sf::Color tenue(193, 212, 225);
        texto(w, "ZONA VERDE", 19, 485.f, 67.f,
              sf::Color(255, 224, 166), true);
        texto(w, etapa_ == 0 ? "CALENTAMIENTO" :
                  (etapa_ == 1 ? "MANTEN EL RITMO" : "ULTIMO ESFUERZO"),
              11, 484.f, 97.f, sf::Color(120, 237, 205), true);
        texto(w, "FUERZA", 11, 387.f, 122.f, tenue);
        texto(w, std::to_string(static_cast<int>(fuerza_)) + "%", 12,
              580.f, 122.f, claro, true);

        const float x = 383.f, y = 145.f, ancho = 201.f;
        caja(w, x-3.f, y-4.f, ancho+6.f, 32.f,
             sf::Color(18, 15, 39));
        caja(w, x, y, ancho, 23.f, sf::Color(61, 62, 94));
        // Zona verde se mueve y estrecha segun la etapa.
        const float z0 = std::clamp(
            centroZona() - anchoZona()*.5f, 0.f, 100.f);
        const float z1 = std::clamp(
            centroZona() + anchoZona()*.5f, 0.f, 100.f);
        caja(w, x + ancho * z0/100.f, y,
             ancho * (z1-z0)/100.f, 23.f,
             sf::Color(43, 170, 103));
        caja(w, x + ancho * z0/100.f+1.f, y+2.f,
             std::max(0.f, ancho*(z1-z0)/100.f-2.f), 5.f,
             sf::Color(145, 245, 167));
        const float mx = x + ancho * fuerza_ / 100.f;
        caja(w, mx-2.5f, y-7.f, 5.f, 36.f,
             sf::Color(12, 18, 41));
        caja(w, mx-1.5f, y-5.f, 3.f, 32.f, sf::Color::White);
        if (brillo_ > 0.f)
            caja(w, x, y+24.f, ancho, 3.f,
                 sf::Color(130, 242, 190,
                           static_cast<std::uint8_t>(brillo_ * 190)));
        texto(w, "0", 9, x, 174.f, tenue);
        texto(w, "100", 9, x+ancho, 174.f, tenue, true);

        // Fatiga y progreso de tiempo en verde.
        texto(w, "FATIGA", 10, 384.f, 194.f, tenue);
        caja(w, 428.f, 198.f, 145.f, 7.f, sf::Color(41, 44, 70));
        caja(w, 428.f, 198.f, 145.f*fatiga_/100.f, 7.f,
             fatiga_ >= 70.f ? sf::Color(242, 94, 111) :
                                sf::Color(231, 178, 103));
        texto(w, "EN VERDE " +
              std::to_string(static_cast<int>(segundosEnVerde_)) + "s",
              11, 386.f, 217.f, sf::Color(153, 244, 190));
        texto(w, "TIEMPO " +
              std::to_string(static_cast<int>(std::ceil(DURACION-tiempo_))) + "s",
              11, 533.f, 217.f, claro, true);
        caja(w, 384.f, 236.f, 198.f, 5.f, sf::Color(52, 58, 86));
        caja(w, 384.f, 236.f, 198.f*tiempo_/DURACION, 5.f,
             sf::Color(115, 216, 226));

        // Zona de clic equivalente a ESPACIO.
        caja(w, 411.f, 263.f, 171.f, 29.f,
             sf::Color(22, 75, 77));
        caja(w, 415.f, 266.f, 163.f, 23.f,
             sf::Color(60, 163, 138));
        texto(w, "ESPACIO = EMPUJAR", 12, 496.f, 269.f,
              sf::Color::White, true);
        texto(w, "Pulsa con ritmo, no sin parar", 10,
              490.f, 309.f, sf::Color(255, 240, 211), true);
        texto(w,
              puedeCancelarConEscape() ? "P: pausa | ESC: salir" : "P: pausa",
              10, 491.f, 327.f,
              sf::Color(255, 240, 211), true);

        if (avisoDuracion_ > 0.f && fase_ == Fase::Jugando && !pausado_)
        {
            caja(w, 367.f, 345.f, 249.f, 14.f,
                 sf::Color(31, 46, 59, 210));
            texto(w, aviso_, 10, 490.f, 345.f,
                  sf::Color(247, 232, 160), true);
        }
        for (const auto& p : particulas_)
        {
            const float alpha = std::clamp(p.vida / p.maxima, 0.f, 1.f);
            circulo(w, p.pos, p.tam,
                    sf::Color(p.color.r, p.color.g, p.color.b,
                              static_cast<std::uint8_t>(220.f*alpha)));
        }
    }

    void panel(sf::RenderWindow& w, const std::string& titulo,
               const std::array<std::string, 4>& lineas,
               const std::string& accion)
    {
        caja(w, 55.f, 67.f, 535.f, 228.f, sf::Color(5, 14, 29, 248));
        caja(w, 59.f, 71.f, 527.f, 220.f, sf::Color(24, 34, 60));
        caja(w, 59.f, 71.f, 527.f, 3.f, sf::Color(231, 179, 91));
        texto(w, titulo, 21, 323.f, 88.f,
              sf::Color(255, 223, 157), true);
        for (std::size_t i = 0; i < lineas.size(); ++i)
            texto(w, lineas[i], 13, 323.f, 133.f+i*25.f,
                  sf::Color(227, 231, 244), true);
        caja(w, 175.f, 261.f, 292.f, 26.f,
             sf::Color(53, 137, 124));
        texto(w, accion, 12, 321.f, 265.f,
              sf::Color::White, true);
    }
};