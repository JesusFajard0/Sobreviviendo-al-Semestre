#include "core/ModoAdmin.hpp"
#include <algorithm>

namespace
{
    // PIN local para evitar activaciones accidentales. Usar solo digitos.
    constexpr char PIN_ADMIN[] = "314159";
}

bool ModoAdmin::procesar(const sf::Event& evento)
{
    using K = sf::Keyboard::Key;
    const auto* t = evento.getIf<sf::Event::KeyPressed>();
    if (t && t->control && t->shift && t->code == K::A)
    {
        estado_ = estado_ == Estado::Normal ? Estado::Acceso : Estado::Normal;
        entrada_.clear();
        error_ = false;
        return true;
    }
    if (!modal())
    {
        if (!activo() || !t || t->code != K::F1)
            return false;
        estado_ = Estado::Ayuda;
        return true;
    }
    if (estado_ == Estado::Ayuda)
    {
        if (t && (t->code == K::F1 || t->code == K::Escape))
            estado_ = Estado::Activo;
        return true;
    }
    if (t && t->code == K::Escape)
    {
        estado_ = Estado::Normal;
        entrada_.clear();
        error_ = false;
    }
    else if (t && t->code == K::Backspace)
    {
        if (!entrada_.empty())
            entrada_.pop_back();
        error_ = false;
    }
    else if (t && t->code == K::Enter)
    {
        error_ = entrada_ != PIN_ADMIN;
        if (!error_)
            estado_ = Estado::Activo;
        entrada_.clear();
    }
    else if (const auto* texto = evento.getIf<sf::Event::TextEntered>())
    {
        const auto c = texto->unicode;
        if (c >= U'0' && c <= U'9' && entrada_.size() < 16)
        {
            entrada_ += static_cast<char>(c);
            error_ = false;
        }
    }
    return true;
}

void ModoAdmin::dibujar(sf::RenderWindow& ventana, const sf::Font& fuente) const
{
    if (estado_ == Estado::Normal)
        return;

    const auto anterior = ventana.getView();
    sf::View vista(sf::FloatRect({0.f, 0.f}, {640.f, 360.f}));
    vista.setViewport(anterior.getViewport());
    ventana.setView(vista);
    const sf::Color oro(255, 204, 110), fondo(24, 24, 39), blanco(246, 241, 226);
    const sf::Color suave(184, 202, 224), verde(119, 230, 195);
    auto caja = [&](float x, float y, float w, float h, sf::Color color) {
        sf::RectangleShape r(sf::Vector2f(w, h));
        r.setPosition({x, y});
        r.setFillColor(color);
        ventana.draw(r);
    };
    auto texto = [&](float x, float y, float ancho, const std::string& s,
                     unsigned tam, sf::Color color) {
        sf::Text t(fuente, s, tam * 2);
        const auto b = t.getLocalBounds();
        const float escala = std::min(0.5f, ancho / std::max(1.f, b.size.x));
        t.setScale({escala, escala});
        t.setPosition({x - b.position.x * escala, y - b.position.y * escala});
        t.setFillColor(color);
        ventana.draw(t);
    };

    if (estado_ == Estado::Activo)
    {
        caja(253, 8, 134, 20, fondo);
        caja(253, 8, 3, 20, oro);
        texto(263, 14, 117, "ADMIN MODE   [F1]", 10, oro);
    }
    else
    {
        caja(0, 0, 640, 360, sf::Color(5, 6, 16, 175));
        if (estado_ == Estado::Acceso)
        {
            caja(151, 98, 338, 164, oro);
            caja(153, 100, 334, 160, fondo);
            texto(173, 119, 294, "MODO ADMINISTRADOR", 15, oro);
            texto(173, 149, 294, "Introduce el PIN", 11, blanco);
            caja(173, 168, 294, 29, sf::Color(12, 13, 24));
            texto(183, 178, 274, entrada_.empty() ? "_" : std::string(entrada_.size(), '*'), 13, verde);
            if (error_)
                texto(173, 204, 294, "PIN incorrecto. Intenta de nuevo.", 10, sf::Color(255, 140, 125));
            texto(173, 233, 294, "[Enter] Aceptar     [Esc] Cancelar", 10, suave);
        }
        else
        {
            caja(52, 35, 536, 290, oro);
            caja(54, 37, 532, 286, fondo);
            texto(76, 55, 488, "ADMIN MODE   /   Comandos", 15, oro);
            texto(76, 86, 222, "ESTADISTICAS   - / +", 11, verde);
            texto(323, 86, 240, "TIEMPO Y EDICION", 11, verde);
            const char* izquierda[] = {"Z / X    Energia", "C / V    Estres", "B / N    Salud mental",
                "F / G    Dopamina", "H / J    Dinero", "K        + Conocimiento (todas)", "Paso 10   |   Shift + tecla: 1"};
            const char* derecha[] = {"T    Avanzar un bloque", "Y    Terminar fin de semana",
                "F3   Editar colisiones y zonas", "F4   Editar resaltes y [E]",
                "Con F3 activo", "P / L   Imprimir zonas / posicion", "Retroceso   Borrar ultima nueva"};
            for (int i = 0; i < 7; ++i)
            {
                texto(76, 110 + 21*i, 225, izquierda[i], 11, i == 6 ? oro : blanco);
                texto(323, 110 + 21*i, 242, derecha[i], 11, i == 4 ? oro : blanco);
            }
            caja(76, 262, 488, 1, suave);
            texto(76, 284, 488, "[F1 / Esc] Cerrar ayuda     [Ctrl + Shift + A] Salir de admin", 11, suave);
        }
    }
    ventana.setView(anterior);
}
