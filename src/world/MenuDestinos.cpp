#include "world/MenuDestinos.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "core/CompatSFML.hpp"
#include "core/StateStack.hpp"

namespace
{
    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA  = 360.f;

    // Medidas del panel.
    constexpr float ANCHO_MIN    = 330.f;
    constexpr float MARGEN_X     = 14.f;   // entre el borde del panel y las filas
    constexpr float ALTO_FILA    = 30.f;
    constexpr float ALTO_TITULO  = 40.f;
    constexpr float ALTO_AYUDA   = 32.f;
    constexpr float SANGRIA      = 30.f;   // espacio del indicador antes del nombre
    constexpr float PAD_ETIQUETA = 6.f;    // relleno a cada lado del texto de la etiqueta

    // La vista (640x360) se amplia x2 en la ventana (1280x720).
    // El texto se crea al doble de tamano y se reduce a la mitad
    // para que las letras salgan nitidas.
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float    K            = 1.f / static_cast<float>(ESCALA_TEXTO);

    const sf::Color COLOR_PANEL(20, 22, 40, 250);
    const sf::Color COLOR_CABECERA(32, 36, 68);
    const sf::Color COLOR_BORDE(140, 165, 255);
    const sf::Color COLOR_BORDE_INT(48, 54, 98);
    const sf::Color COLOR_FILA_SEL(62, 94, 190);
    const sf::Color COLOR_FILA_SEL_LUZ(96, 130, 230);
    const sf::Color COLOR_BARRA_SEL(190, 215, 255);
    const sf::Color COLOR_TEXTO(232, 234, 246);
    const sf::Color COLOR_BLOQUEADO(112, 114, 135);
    const sf::Color COLOR_FIESTA(232, 160, 255);
    const sf::Color COLOR_LINEA(52, 56, 92);
    const sf::Color COLOR_AYUDA(150, 154, 185);
    const sf::Color COLOR_PUNTO(80, 88, 140);

    sf::Text hacerTexto(const sf::Font& fuente, const std::string& s,
                        unsigned tamano, const sf::Color& color)
    {
        sf::Text t = crearTexto(fuente, s, tamano * ESCALA_TEXTO);
        t.setScale(sf::Vector2f(K, K));
        t.setFillColor(color);
        return t;
    }

    float anchoReal(const sf::Text& t)
    {
        return tamanoRect(t.getLocalBounds()).x * K;
    }

    // Coloca el texto en x, centrado verticalmente en la franja [y, y + alto].
    void colocarCentradoV(sf::Text& t, float x, float y, float alto)
    {
        const sf::FloatRect lb = t.getLocalBounds();
        const sf::Vector2f p = posicionRect(lb);
        const sf::Vector2f s = tamanoRect(lb);
        t.setPosition(sf::Vector2f(x - p.x * K,
                                   y + (alto - s.y * K) / 2.f - p.y * K));
    }

    // Etiqueta que se muestra a la derecha de la fila (nullptr = ninguna).
    const char* etiquetaDe(const Destino& d)
    {
        if (d.esAnimacion)
            return d.bloqueado ? "Solo viernes (noche y madrugada)" : "Abierta";
        if (d.bloqueado)
            return "Bloqueado";
        return nullptr;
    }

    sf::Color fondoEtiqueta(const Destino& d)
    {
        if (d.esAnimacion)
            return d.bloqueado ? sf::Color(64, 52, 100) : sf::Color(112, 62, 160);
        return sf::Color(104, 48, 60);
    }

    sf::Color bordeEtiqueta(const Destino& d)
    {
        if (d.esAnimacion)
            return d.bloqueado ? sf::Color(110, 96, 160) : sf::Color(186, 120, 230);
        return sf::Color(170, 90, 104);
    }

    // Una "tecla" de la ayuda: recuadro con la tecla y su accion al lado.
    struct AyudaTecla
    {
        const char* tecla;
        const char* accion;
    };
}

MenuDestinos::MenuDestinos(
    StateStack* pila,
    const sf::Font& fuente,
    std::vector<Destino> destinos,
    std::function<void(const std::string&)> alElegir)
    : State(pila),
      fuente_(fuente),
      destinos_(std::move(destinos)),
      alElegir_(std::move(alElegir)),
      seleccion_(0)
{
}

void MenuDestinos::handleEvent(const sf::Event& event)
{
    const auto* tecla = event.getIf<sf::Event::KeyPressed>();

    if (tecla == nullptr)
        return;

    using Tecla = sf::Keyboard::Key;
    const int total = static_cast<int>(destinos_.size());

    switch (tecla->code)
    {
    case Tecla::W:
    case Tecla::Up:
        if (total > 0)
            seleccion_ = (seleccion_ + total - 1) % total;
        break;

    case Tecla::S:
    case Tecla::Down:
        if (total > 0)
            seleccion_ = (seleccion_ + 1) % total;
        break;

    case Tecla::Enter:
        elegir();
        break;

    case Tecla::Escape:
        m_stack->popState();   // destruye este menu
        break;

    default:
        break;
    }
}

void MenuDestinos::elegir()
{
    if (seleccion_ < 0 ||
        seleccion_ >= static_cast<int>(destinos_.size()))
    {
        return;
    }

    const Destino& destino = destinos_[seleccion_];

    if (destino.bloqueado)
        return;

    // Copias locales: popState() destruye este objeto,
    // asi que despues no se debe usar nada de 'this'.
    const std::string id = destino.id;
    const auto alElegir = alElegir_;

    m_stack->popState();
    alElegir(id);
}

void MenuDestinos::update(float)
{
}

void MenuDestinos::draw(sf::RenderWindow& window)
{
    // Pulso suave de la flecha de seleccion.
    static sf::Clock reloj;
    const float pulso = std::sin(reloj.getElapsedTime().asSeconds() * 6.f) * 1.2f;

    // Oscurece lo que hay detras.
    sf::RectangleShape velo(sf::Vector2f(ANCHO_VISTA, ALTO_VISTA));
    velo.setFillColor(sf::Color(0, 0, 0, 150));
    window.draw(velo);

    // --- Textos que se necesitan medir (el panel se adapta al mas ancho) ---
    sf::Text titulo = hacerTexto(fuente_, "¿A dónde quieres ir?", 18, sf::Color::White);

    const AyudaTecla ayudas[] = {
        {"W/S", "mover"}, {"Enter", "elegir"}, {"Esc", "cerrar"}
    };

    float anchoAyuda = 0.f;
    for (const AyudaTecla& a : ayudas)
    {
        sf::Text tk = hacerTexto(fuente_, a.tecla, 10, COLOR_TEXTO);
        sf::Text ac = hacerTexto(fuente_, a.accion, 11, COLOR_AYUDA);
        anchoAyuda += anchoReal(tk) + 10.f + 5.f + anchoReal(ac) + 16.f;
    }
    anchoAyuda -= 16.f;

    float anchoNecesario = std::max(anchoReal(titulo), anchoAyuda);

    for (const Destino& d : destinos_)
    {
        sf::Text nombre = hacerTexto(fuente_, d.nombre, 16, COLOR_TEXTO);
        float fila = SANGRIA + anchoReal(nombre) + 8.f;

        if (const char* et = etiquetaDe(d))
        {
            sf::Text t = hacerTexto(fuente_, et, 11, sf::Color::White);
            fila += 20.f + anchoReal(t) + 2.f * PAD_ETIQUETA;
        }

        anchoNecesario = std::max(anchoNecesario, fila);
    }

    const float ancho = std::clamp(anchoNecesario + 2.f * MARGEN_X + 6.f,
                                   ANCHO_MIN, ANCHO_VISTA - 20.f);
    const float alto  = ALTO_TITULO + 8.f +
                        ALTO_FILA * static_cast<float>(destinos_.size()) +
                        8.f + ALTO_AYUDA;

    const sf::Vector2f origen(std::floor((ANCHO_VISTA - ancho) / 2.f),
                              std::floor((ALTO_VISTA - alto) / 2.f));

    // --- Sombra y panel ---
    sf::RectangleShape sombra(sf::Vector2f(ancho, alto));
    sombra.setPosition(sf::Vector2f(origen.x + 3.f, origen.y + 5.f));
    sombra.setFillColor(sf::Color(0, 0, 0, 130));
    window.draw(sombra);

    sf::RectangleShape panel(sf::Vector2f(ancho, alto));
    panel.setPosition(origen);
    panel.setFillColor(COLOR_PANEL);
    panel.setOutlineColor(COLOR_BORDE);
    panel.setOutlineThickness(2.f);
    window.draw(panel);

    // Borde interior fino (doble marco).
    sf::RectangleShape marcoInt(sf::Vector2f(ancho - 6.f, alto - 6.f));
    marcoInt.setPosition(sf::Vector2f(origen.x + 3.f, origen.y + 3.f));
    marcoInt.setFillColor(sf::Color::Transparent);
    marcoInt.setOutlineColor(COLOR_BORDE_INT);
    marcoInt.setOutlineThickness(1.f);
    window.draw(marcoInt);

    // --- Cabecera ---
    sf::RectangleShape cabecera(sf::Vector2f(ancho - 8.f, ALTO_TITULO - 4.f));
    cabecera.setPosition(sf::Vector2f(origen.x + 4.f, origen.y + 4.f));
    cabecera.setFillColor(COLOR_CABECERA);
    window.draw(cabecera);

    colocarCentradoV(titulo, origen.x + MARGEN_X + 4.f, origen.y + 4.f, ALTO_TITULO - 4.f);
    window.draw(titulo);

    // --- Filas ---
    const float filaX = origen.x + MARGEN_X;
    const float filaAncho = ancho - 2.f * MARGEN_X;
    const float filasY = origen.y + ALTO_TITULO + 4.f;

    for (std::size_t i = 0; i < destinos_.size(); ++i)
    {
        const Destino& d = destinos_[i];
        const bool elegido = (static_cast<int>(i) == seleccion_);
        const float y = filasY + ALTO_FILA * static_cast<float>(i);

        if (elegido)
        {
            sf::RectangleShape fondo(sf::Vector2f(filaAncho, ALTO_FILA - 4.f));
            fondo.setPosition(sf::Vector2f(filaX, y + 2.f));
            fondo.setFillColor(d.bloqueado ? sf::Color(46, 50, 84) : COLOR_FILA_SEL);
            window.draw(fondo);

            // Luz fina arriba para dar relieve.
            sf::RectangleShape luz(sf::Vector2f(filaAncho, 1.f));
            luz.setPosition(sf::Vector2f(filaX, y + 2.f));
            luz.setFillColor(d.bloqueado ? sf::Color(70, 74, 112) : COLOR_FILA_SEL_LUZ);
            window.draw(luz);

            sf::RectangleShape barra(sf::Vector2f(3.f, ALTO_FILA - 4.f));
            barra.setPosition(sf::Vector2f(filaX, y + 2.f));
            barra.setFillColor(d.bloqueado ? COLOR_BLOQUEADO : COLOR_BARRA_SEL);
            window.draw(barra);
        }
        else if (i + 1 < destinos_.size() &&
                 static_cast<int>(i + 1) != seleccion_)
        {
            // Separador tenue entre filas.
            sf::RectangleShape sep(sf::Vector2f(filaAncho - 20.f, 1.f));
            sep.setPosition(sf::Vector2f(filaX + 10.f, y + ALTO_FILA - 1.f));
            sep.setFillColor(COLOR_LINEA);
            window.draw(sep);
        }

        // Color del nombre.
        sf::Color colorNombre = COLOR_TEXTO;
        if (d.bloqueado)
            colorNombre = d.esAnimacion ? sf::Color(150, 128, 175) : COLOR_BLOQUEADO;
        else if (d.esAnimacion)
            colorNombre = COLOR_FIESTA;
        else if (elegido)
            colorNombre = sf::Color::White;

        // Indicador: flecha si esta elegido, punto tenue si no.
        if (elegido)
        {
            sf::ConvexShape flecha(3);
            flecha.setPoint(0, sf::Vector2f(0.f, 0.f));
            flecha.setPoint(1, sf::Vector2f(6.f, 4.f));
            flecha.setPoint(2, sf::Vector2f(0.f, 8.f));
            flecha.setPosition(sf::Vector2f(filaX + 11.f + pulso,
                                            y + (ALTO_FILA - 8.f) / 2.f));
            flecha.setFillColor(d.bloqueado ? COLOR_BLOQUEADO : sf::Color::White);
            window.draw(flecha);
        }
        else
        {
            sf::CircleShape punto(2.f);
            punto.setPosition(sf::Vector2f(filaX + 13.f, y + ALTO_FILA / 2.f - 2.f));
            punto.setFillColor(COLOR_PUNTO);
            window.draw(punto);
        }

        sf::Text nombre = hacerTexto(fuente_, d.nombre, 16, colorNombre);
        colocarCentradoV(nombre, filaX + SANGRIA, y, ALTO_FILA);
        window.draw(nombre);

        // Etiqueta a la derecha: nunca se sale del panel.
        if (const char* et = etiquetaDe(d))
        {
            sf::Text t = hacerTexto(fuente_, et, 11, sf::Color(244, 244, 252));
            const float anchoCaja = anchoReal(t) + 2.f * PAD_ETIQUETA;
            const float altoCaja  = 17.f;
            const float cajaX = filaX + filaAncho - anchoCaja - 8.f;
            const float cajaY = y + (ALTO_FILA - altoCaja) / 2.f;

            sf::RectangleShape caja(sf::Vector2f(anchoCaja, altoCaja));
            caja.setPosition(sf::Vector2f(cajaX, cajaY));
            caja.setFillColor(fondoEtiqueta(d));
            caja.setOutlineColor(bordeEtiqueta(d));
            caja.setOutlineThickness(1.f);
            window.draw(caja);

            colocarCentradoV(t, cajaX + PAD_ETIQUETA, cajaY, altoCaja);
            window.draw(t);
        }
    }

    // --- Ayuda con recuadros de tecla ---
    const float yAyuda = filasY + ALTO_FILA * static_cast<float>(destinos_.size()) + 4.f;

    sf::RectangleShape linea(sf::Vector2f(ancho - 2.f * MARGEN_X, 1.f));
    linea.setFillColor(COLOR_LINEA);
    linea.setPosition(sf::Vector2f(origen.x + MARGEN_X, yAyuda));
    window.draw(linea);

    float x = origen.x + (ancho - anchoAyuda) / 2.f;
    const float altoTecla = 17.f;
    const float yTecla = yAyuda + (ALTO_AYUDA - altoTecla) / 2.f + 1.f;

    for (const AyudaTecla& a : ayudas)
    {
        sf::Text tk = hacerTexto(fuente_, a.tecla, 10, COLOR_TEXTO);
        sf::Text ac = hacerTexto(fuente_, a.accion, 11, COLOR_AYUDA);
        const float anchoTecla = anchoReal(tk) + 10.f;

        sf::RectangleShape caja(sf::Vector2f(anchoTecla, altoTecla));
        caja.setPosition(sf::Vector2f(x, yTecla));
        caja.setFillColor(sf::Color(40, 44, 80));
        caja.setOutlineColor(sf::Color(92, 100, 160));
        caja.setOutlineThickness(1.f);
        window.draw(caja);

        colocarCentradoV(tk, x + 5.f, yTecla, altoTecla);
        window.draw(tk);
        x += anchoTecla + 5.f;

        colocarCentradoV(ac, x, yTecla, altoTecla);
        window.draw(ac);
        x += anchoReal(ac) + 16.f;
    }
}