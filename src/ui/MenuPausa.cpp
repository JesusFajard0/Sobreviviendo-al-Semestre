#include "ui/MenuPausa.hpp"

#include <string>
#include <utility>

#include "core/StateStack.hpp"

namespace
{
    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA  = 360.f;
    constexpr float ANCHO_PANEL = 340.f;
    constexpr float ALTO_PANEL  = 258.f;
    constexpr float ALTO_FILA   = 28.f;
    constexpr float ANCHO_BARRA = 120.f;
    constexpr float PASO_VOLUMEN = 10.f;

    // La vista (640x360) se amplia x2 en la ventana: el texto se crea al doble
    // y se reduce a la mitad para que salga nitido (igual que MenuDestinos).
    constexpr unsigned ESCALA_TEXTO = 2;

    sf::Text crearTexto(const sf::Font& fuente, const std::string& s, unsigned tamano)
    {
        sf::Text texto(fuente, sf::String::fromUtf8(s.begin(), s.end()), tamano * ESCALA_TEXTO);
        texto.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
        return texto;
    }
}

MenuPausa::MenuPausa(StateStack* pila,
                     const sf::Font& fuente,
                     GestorRecursos& recursos,
                     Accion alVolverAlMenu,
                     AccionGuardar alGuardar)
    : State(pila),
      fuente_(fuente),
      recursos_(recursos),
      alVolverAlMenu_(std::move(alVolverAlMenu)),
      alGuardar_(std::move(alGuardar))
{
}

void MenuPausa::ajustarVolumen(float delta)
{
    if (seleccion_ == Musica)
    {
        recursos_.fijarVolumenMusica(recursos_.volumenMusica() + delta);
    }
    else if (seleccion_ == Efectos)
    {
        recursos_.fijarVolumenEfectos(recursos_.volumenEfectos() + delta);
        recursos_.reproducirSonido("click");   // para oir el nuevo nivel
    }
}

void MenuPausa::handleEvent(const sf::Event& event)
{
    const auto* tecla = event.getIf<sf::Event::KeyPressed>();

    if (tecla == nullptr)
        return;

    using Tecla = sf::Keyboard::Key;

    switch (tecla->code)
    {
    case Tecla::Escape:
        m_stack->popState();   // destruye este menu: no usar this despues
        return;

    case Tecla::W:
    case Tecla::Up:
        seleccion_ = (seleccion_ + CantidadFilas - 1) % CantidadFilas;
        recursos_.reproducirSonido("click");
        break;

    case Tecla::S:
    case Tecla::Down:
        seleccion_ = (seleccion_ + 1) % CantidadFilas;
        recursos_.reproducirSonido("click");
        break;

    case Tecla::A:
    case Tecla::Left:
        if (seleccion_ == Pantalla) recursos_.pedirAlternarPantalla();
        else ajustarVolumen(-PASO_VOLUMEN);
        break;

    case Tecla::D:
    case Tecla::Right:
        if (seleccion_ == Pantalla) recursos_.pedirAlternarPantalla();
        else ajustarVolumen(PASO_VOLUMEN);
        break;

    case Tecla::Enter:
    case Tecla::Space:
        if (seleccion_ == Continuar)
        {
            m_stack->popState();   // destruye este menu: no usar this despues
            return;
        }
        if (seleccion_ == Guardar)
        {
            avisoBueno_ = alGuardar_ && alGuardar_();
            aviso_ = avisoBueno_ ? "Partida guardada" : "No se pudo guardar la partida";
            tiempoAviso_ = 2.5f;
            recursos_.reproducirSonido("click");
        }
        if (seleccion_ == Pantalla)
        {
            recursos_.pedirAlternarPantalla();   // Juego lo atiende en su update
        }
        if (seleccion_ == VolverAlMenu)
        {
            // Juego vacia la pila y vuelve al menu en su siguiente update.
            if (alVolverAlMenu_)
                alVolverAlMenu_();
        }
        break;

    default:
        break;
    }
}

void MenuPausa::update(float dt)
{
    if (tiempoAviso_ > 0.f)
        tiempoAviso_ -= dt;
}

void MenuPausa::dibujarBarra(sf::RenderWindow& window, float x, float y,
                             float valor, bool elegida) const
{
    sf::RectangleShape fondo(sf::Vector2f(ANCHO_BARRA, 8.f));
    fondo.setPosition(sf::Vector2f(x, y));
    fondo.setFillColor(sf::Color(70, 70, 90));
    window.draw(fondo);

    sf::RectangleShape relleno(sf::Vector2f(ANCHO_BARRA * valor / 100.f, 8.f));
    relleno.setPosition(sf::Vector2f(x, y));
    relleno.setFillColor(elegida ? sf::Color::Yellow : sf::Color(200, 200, 200));
    window.draw(relleno);
}

void MenuPausa::draw(sf::RenderWindow& window)
{
    // Oscurece lo que hay detras.
    sf::RectangleShape velo(sf::Vector2f(ANCHO_VISTA, ALTO_VISTA));
    velo.setFillColor(sf::Color(0, 0, 0, 160));
    window.draw(velo);

    sf::RectangleShape panel(sf::Vector2f(ANCHO_PANEL, ALTO_PANEL));
    panel.setPosition(sf::Vector2f((ANCHO_VISTA - ANCHO_PANEL) / 2.f,
                                   (ALTO_VISTA - ALTO_PANEL) / 2.f));
    panel.setFillColor(sf::Color(30, 30, 50, 240));
    panel.setOutlineColor(sf::Color::White);
    panel.setOutlineThickness(2.f);
    window.draw(panel);

    const sf::Vector2f o = panel.getPosition();

    sf::Text titulo = crearTexto(fuente_, "Pausa", 20);
    titulo.setFillColor(sf::Color::White);
    titulo.setPosition(sf::Vector2f(o.x + 16.f, o.y + 10.f));
    window.draw(titulo);

    const std::string pantalla = std::string("Pantalla completa: ") +
                                 (recursos_.pantallaCompleta() ? "Sí" : "No");
    const std::string etiquetas[CantidadFilas] = { "Continuar", "Guardar partida", "Música", "Efectos", pantalla, "Volver al menú" };

    for (int i = 0; i < CantidadFilas; ++i)
    {
        const bool elegida = (i == seleccion_);
        const float y = o.y + 46.f + ALTO_FILA * static_cast<float>(i);

        sf::Text texto = crearTexto(fuente_, std::string(elegida ? "> " : "   ") + etiquetas[i], 16);
        texto.setFillColor(elegida ? sf::Color::Yellow : sf::Color::White);
        texto.setPosition(sf::Vector2f(o.x + 16.f, y));
        window.draw(texto);

        if (i == Musica || i == Efectos)
        {
            const float valor = (i == Musica) ? recursos_.volumenMusica()
                                              : recursos_.volumenEfectos();

            dibujarBarra(window, o.x + 130.f, y + 8.f, valor, elegida);

            sf::Text num = crearTexto(fuente_, std::to_string(static_cast<int>(valor + 0.5f)), 14);
            num.setFillColor(elegida ? sf::Color::Yellow : sf::Color::White);
            num.setPosition(sf::Vector2f(o.x + 130.f + ANCHO_BARRA + 10.f, y + 2.f));
            window.draw(num);
        }
    }

    const bool hayAviso = tiempoAviso_ > 0.f;
    sf::Text ayuda = crearTexto(fuente_,
        hayAviso ? aviso_ : std::string("W/S mover - A/D cambiar - Enter elegir - Esc continuar"), 11);
    ayuda.setFillColor(hayAviso ? (avisoBueno_ ? sf::Color(120, 230, 120) : sf::Color(240, 110, 110))
                                : sf::Color(170, 170, 170));
    ayuda.setPosition(sf::Vector2f(o.x + 16.f, o.y + ALTO_PANEL - 22.f));
    window.draw(ayuda);
}
