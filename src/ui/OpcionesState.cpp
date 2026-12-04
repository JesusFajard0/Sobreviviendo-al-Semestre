#include "ui/OpcionesState.hpp"

#include <string>

#include "core/CompatSFML.hpp"
#include "core/StateStack.hpp"

namespace
{
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float ANCHO_PANEL = 340.f;
    constexpr float ALTO_PANEL  = 190.f;
    constexpr float ALTO_FILA   = 28.f;
    constexpr float BARRA_X     = 130.f;   // relativo al panel
    constexpr float ANCHO_BARRA = 120.f;
    constexpr float PASO_VOLUMEN = 10.f;
}

OpcionesState::OpcionesState(StateStack* pila, const sf::Font& fuente, GestorRecursos& recursos)
    : State(pila), fuente_(fuente), recursos_(recursos)
{
}

sf::FloatRect OpcionesState::rectFila(int indice) const
{
    return crearRect(panelPos_.x + 8.f,
                     panelPos_.y + 46.f + ALTO_FILA * static_cast<float>(indice),
                     ANCHO_PANEL - 16.f, ALTO_FILA - 2.f);
}

int OpcionesState::filaEn(const sf::Vector2f& punto) const
{
    for (int i = 0; i < CantidadFilas; ++i)
        if (rectFila(i).contains(punto))
            return i;
    return -1;
}

void OpcionesState::ajustar(float delta)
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
    else if (seleccion_ == Pantalla)
    {
        recursos_.pedirAlternarPantalla();     // Juego lo atiende en su update
    }
}

void OpcionesState::activar()
{
    if (seleccion_ == Pantalla)
        recursos_.pedirAlternarPantalla();
    else if (seleccion_ == Volver)
        m_stack->popState();   // destruye este objeto: no usar this despues
}

void OpcionesState::fijarDesdeRaton(int fila, float x)
{
    const float valor = (x - (panelPos_.x + BARRA_X)) / ANCHO_BARRA * 100.f;

    if (fila == Musica)
    {
        recursos_.fijarVolumenMusica(valor);
    }
    else if (fila == Efectos)
    {
        recursos_.fijarVolumenEfectos(valor);
        recursos_.reproducirSonido("click");
    }
}

void OpcionesState::handleEvent(const sf::Event& event)
{
    if (const auto* tecla = event.getIf<sf::Event::KeyPressed>())
    {
        using Tecla = sf::Keyboard::Key;

        switch (tecla->code)
        {
        case Tecla::Escape:
            m_stack->popState();   // destruye este objeto: no usar this despues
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
            ajustar(-PASO_VOLUMEN);
            break;

        case Tecla::D:
        case Tecla::Right:
            ajustar(PASO_VOLUMEN);
            break;

        case Tecla::Enter:
        case Tecla::Space:
            activar();
            return;   // si era Volver, este objeto ya no existe

        default:
            break;
        }
    }
    else if (const auto* mover = event.getIf<sf::Event::MouseMoved>())
    {
        if (ventana_ == nullptr)
            return;

        const int sobre = filaEn(ventana_->mapPixelToCoords(mover->position));
        if (sobre >= 0)
            seleccion_ = sobre;
    }
    else if (const auto* clic = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (clic->button != sf::Mouse::Button::Left || ventana_ == nullptr)
            return;

        const sf::Vector2f p = ventana_->mapPixelToCoords(clic->position);
        const int sobre = filaEn(p);
        if (sobre < 0)
            return;

        seleccion_ = sobre;

        if (sobre == Musica || sobre == Efectos)
            fijarDesdeRaton(sobre, p.x);
        else
            activar();   // Volver: despues no se usa nada mas
    }
}

void OpcionesState::update(float)
{
}

sf::Text OpcionesState::hacerTexto(const std::string& utf8, unsigned tamano, const sf::Color& color) const
{
    sf::Text t = crearTexto(fuente_, utf8, tamano * ESCALA_TEXTO);
    t.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
    t.setFillColor(color);
    return t;
}

void OpcionesState::dibujarBarra(sf::RenderWindow& window, float x, float y,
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

void OpcionesState::draw(sf::RenderWindow& window)
{
    ventana_ = &window;

    const sf::View vista = window.getView();
    const sf::Vector2f tam = vista.getSize();
    const sf::Vector2f origen(vista.getCenter().x - tam.x / 2.f,
                              vista.getCenter().y - tam.y / 2.f);

    sf::RectangleShape velo(tam);
    velo.setPosition(origen);
    velo.setFillColor(sf::Color(0, 0, 0, 190));
    window.draw(velo);

    panelPos_ = sf::Vector2f(origen.x + (tam.x - ANCHO_PANEL) / 2.f,
                             origen.y + (tam.y - ALTO_PANEL) / 2.f);

    sf::RectangleShape panel(sf::Vector2f(ANCHO_PANEL, ALTO_PANEL));
    panel.setPosition(panelPos_);
    panel.setFillColor(sf::Color(30, 30, 50, 245));
    panel.setOutlineColor(sf::Color::White);
    panel.setOutlineThickness(2.f);
    window.draw(panel);

    sf::Text titulo = hacerTexto("Opciones", 20, sf::Color(255, 220, 80));
    titulo.setPosition(sf::Vector2f(panelPos_.x + 16.f, panelPos_.y + 10.f));
    window.draw(titulo);

    const std::string pantalla = std::string("Pantalla completa: ") +
                                 (recursos_.pantallaCompleta() ? "Sí" : "No");
    const std::string etiquetas[CantidadFilas] = { "Música", "Efectos", pantalla, "Volver" };

    for (int i = 0; i < CantidadFilas; ++i)
    {
        const bool elegida = (i == seleccion_);
        const sf::Color color = elegida ? sf::Color::Yellow : sf::Color::White;
        const float y = panelPos_.y + 46.f + ALTO_FILA * static_cast<float>(i);

        sf::Text texto = hacerTexto(std::string(elegida ? "> " : "   ") + etiquetas[i], 16, color);
        texto.setPosition(sf::Vector2f(panelPos_.x + 16.f, y));
        window.draw(texto);

        if (i == Musica || i == Efectos)
        {
            const float valor = (i == Musica) ? recursos_.volumenMusica()
                                              : recursos_.volumenEfectos();

            dibujarBarra(window, panelPos_.x + BARRA_X, y + 8.f, valor, elegida);

            sf::Text num = hacerTexto(std::to_string(static_cast<int>(valor + 0.5f)), 14, color);
            num.setPosition(sf::Vector2f(panelPos_.x + BARRA_X + ANCHO_BARRA + 10.f, y + 2.f));
            window.draw(num);
        }
    }

    sf::Text ayuda = hacerTexto("W/S mover - A/D cambiar - ENTER elegir - ESC volver", 10,
                                sf::Color(170, 170, 170));
    ayuda.setPosition(sf::Vector2f(panelPos_.x + 16.f, panelPos_.y + ALTO_PANEL - 22.f));
    window.draw(ayuda);
}
