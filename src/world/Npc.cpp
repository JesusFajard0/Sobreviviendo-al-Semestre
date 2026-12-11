#include "world/Npc.hpp"

#include <utility>

#include <cmath>
#include <memory>

#include "core/CompatSFML.hpp"

namespace
{
    constexpr unsigned ESCALA_TEXTO = 2;
    constexpr float    ALCANCE      = 6.f;    // cuanto crece el area de dialogo (mas bajo = hay que estar mas cerca)
    constexpr float    ALTO_IMAGEN  = 56.f;   // alto del sprite en pantalla (el jugador mide casi lo mismo)

    constexpr float    GROSOR_CONTORNO = 1.f;   // grosor del borde amarillo (en pixeles del juego)
    const sf::Color    COLOR_CONTORNO(255, 230, 0);

    // Shader que pinta la silueta del sprite en amarillo solido (conserva el alfa
    // del PNG). Se crea una sola vez; si la tarjeta grafica no lo soporta devuelve
    // nullptr y el contorno se hace tintando el sprite.
    sf::Shader* shaderContorno()
    {
        static std::unique_ptr<sf::Shader> shader;
        static bool intentado = false;

        if (!intentado)
        {
            intentado = true;

            if (sf::Shader::isAvailable())
            {
                const std::string fragmento =
                    "uniform sampler2D texture;"
                    "void main() {"
                    "  vec4 p = texture2D(texture, gl_TexCoord[0].xy);"
                    "  gl_FragColor = vec4(1.0, 0.9, 0.0, p.a);"
                    "}";

                auto nuevo = std::make_unique<sf::Shader>();
#if SFML_VERSION_MAJOR >= 3
                const bool ok = nuevo->loadFromMemory(fragmento, sf::Shader::Type::Fragment);
#else
                const bool ok = nuevo->loadFromMemory(fragmento, sf::Shader::Fragment);
#endif
                if (ok)
                {
                    nuevo->setUniform("texture", sf::Shader::CurrentTexture);
                    shader = std::move(nuevo);
                }
            }
        }

        return shader.get();
    }

    // Area donde se puede hablar: el cuerpo agrandado por todos lados.
    sf::FloatRect areaDeDialogo(const sf::FloatRect& cuerpo)
    {
        const sf::Vector2f p = posicionRect(cuerpo);
        const sf::Vector2f t = tamanoRect(cuerpo);
        return crearRect(p.x - ALCANCE, p.y - ALCANCE,
                         t.x + 2.f * ALCANCE, t.y + 2.f * ALCANCE);
    }
}

Npc::Npc(const sf::FloatRect& cuerpo,
         const std::string& nombre,
         const std::string& idDialogo,
         std::function<void(const std::string&)> alHablar)
    : Interactuable(areaDeDialogo(cuerpo)),
      nombre_(nombre),
      idDialogo_(idDialogo),
      alHablar_(std::move(alHablar)),
      cuerpo_(cuerpo)
{
    forma_.setSize(tamanoRect(cuerpo));
    forma_.setPosition(posicionRect(cuerpo));
    forma_.setFillColor(sf::Color(200, 140, 80, 230));
    forma_.setOutlineColor(sf::Color::White);
    forma_.setOutlineThickness(1.f);
}

void Npc::ponerImagen(const sf::Texture& textura)
{
    const sf::Vector2u t = textura.getSize();
    if (t.x == 0 || t.y == 0)
        return;

    sprite_.emplace(textura);

    // Los pies de la imagen quedan en el borde inferior del cuerpo, centrada.
    const float escala = ALTO_IMAGEN / static_cast<float>(t.y);
    sprite_->setOrigin(sf::Vector2f(static_cast<float>(t.x) / 2.f, static_cast<float>(t.y)));
    sprite_->setScale(sf::Vector2f(escala, escala));
    sprite_->setPosition(sf::Vector2f(
        posicionRect(cuerpo_).x + tamanoRect(cuerpo_).x / 2.f,
        posicionRect(cuerpo_).y + tamanoRect(cuerpo_).y));
}

void Npc::interactuar()
{
    if (alHablar_)
        alHablar_(idDialogo_);
}

float Npc::yPies() const
{
    return posicionRect(cuerpo_).y + tamanoRect(cuerpo_).y;
}

void Npc::dibujar(sf::RenderWindow& ventana, const sf::Font& fuente) const
{
    if (sprite_)
    {
        // Contorno amarillo que sigue la silueta del PNG: se dibuja el sprite en
        // amarillo desplazado en 8 direcciones y encima el sprite normal.
        if (m_mostrarAviso)
        {
            sf::RenderStates estados;
            sf::Shader* shader = shaderContorno();
            if (shader != nullptr)
                estados.shader = shader;

            const float d  = GROSOR_CONTORNO;
            const float di = d * 0.7071f;
            const sf::Vector2f desfases[8] = {
                {-d, 0.f}, {d, 0.f}, {0.f, -d}, {0.f, d},
                {-di, -di}, {di, -di}, {-di, di}, {di, di}
            };

            for (const sf::Vector2f& desfase : desfases)
            {
                sf::Sprite contorno = *sprite_;
                contorno.move(desfase);
                if (shader == nullptr)
                    contorno.setColor(COLOR_CONTORNO);   // sin shader: tinte
                ventana.draw(contorno, estados);
            }
        }

        ventana.draw(*sprite_);
    }
    else
    {
        // Sin imagen: el rectangulo provisional se bordea de amarillo.
        sf::RectangleShape forma = forma_;
        if (m_mostrarAviso)
        {
            forma.setOutlineColor(COLOR_CONTORNO);
            forma.setOutlineThickness(2.f);
        }
        ventana.draw(forma);
    }

    // Nombre centrado debajo del NPC (el aviso "[E]" va arriba).
    sf::Text texto = crearTexto(fuente, nombre_, 10 * ESCALA_TEXTO);
    texto.setScale(sf::Vector2f(1.f / ESCALA_TEXTO, 1.f / ESCALA_TEXTO));
    texto.setFillColor(sf::Color::White);

    const sf::Vector2f posicion = posicionRect(cuerpo_);
    const sf::Vector2f tamano   = tamanoRect(cuerpo_);
    const sf::Vector2f tamanoTexto = tamanoRect(texto.getGlobalBounds());

    texto.setPosition(sf::Vector2f(
        posicion.x + (tamano.x - tamanoTexto.x) / 2.f,
        posicion.y + tamano.y + 4.f
    ));

    ventana.draw(texto);

    // Aviso "[E]" si el jugador esta cerca.
    Interactuable::dibujar(ventana, fuente);
}