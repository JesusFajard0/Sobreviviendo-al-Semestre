#include "core/Juego.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "core/CompatSFML.hpp"
#include "core/MenuState.hpp"
#include "systems/Guardado.hpp"
#include "ui/OpcionesState.hpp"
#include "ui/RankingState.hpp"
#include "minigames/Minijuego.hpp"
#include "world/AnimacionState.hpp"
#include "world/BusState.hpp"
#include "world/FinDeSemanaState.hpp"
#include "world/EstadoExploracion.hpp"
#include "world/MenuDestinos.hpp"
#include "world/IntroState.hpp"

namespace
{
    // Tamaño de la ventana y de la vista lógica.
    constexpr unsigned ANCHO_VENTANA = 1280;
    constexpr unsigned ALTO_VENTANA = 720;

    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA = 360.f;

    // Tiempo máximo entre cuadros.
    constexpr float DT_MAXIMO = 0.1f;

    // S3-7: acerca "actual" a "meta" avanzando como maximo "paso".
    float acercar(float actual, float meta, float paso)
    {
        if (actual < meta) return std::min(actual + paso, meta);
        return std::max(actual - paso, meta);
    }

    // S3-7: listas de musica (archivos en assets/audio/musica/<nombre>.ogg).
    const std::vector<std::string> PISTAS_FONDO = { "fondo1", "fondo2", "fondo3", "fondo4" };
    const std::vector<std::string> PISTAS_DISCO = { "disc1", "disc2", "disc3", "disc4" };

    bool musicaTermino(const sf::Music& m)
    {
#if SFML_VERSION_MAJOR >= 3
        return m.getStatus() == sf::SoundSource::Status::Stopped;
#else
        return m.getStatus() == sf::SoundSource::Stopped;
#endif
    }
}

// S3-7: elige al azar otra pista de la lista actual (nunca la misma dos veces
// seguidas). En la discoteca empieza en un punto al azar de la cancion.
void Juego::ponerSiguientePista()
{
    const int l = static_cast<int>(listaMusica_);
    const bool disco = (listaMusica_ == ListaMusica::Disco);
    const std::vector<std::string>& pistas = disco ? PISTAS_DISCO : PISTAS_FONDO;

    if (listaFallida_[l])
        return;

    std::vector<int> orden;
    for (int i = 0; i < static_cast<int>(pistas.size()); ++i)
        if (pistas.size() == 1 || i != ultimaPista_[l])
            orden.push_back(i);
    std::shuffle(orden.begin(), orden.end(), azar_);

    musica_.stop();
    for (const int i : orden)
    {
        if (!musica_.openFromFile("assets/audio/musica/" + pistas[i] + ".ogg"))
            continue;

        musica_.setLooping(false);
        musica_.setVolume(volumenMusica_);

        if (disco)
        {
            const float dur = musica_.getDuration().asSeconds();
            if (dur > 60.f)
                musica_.setPlayingOffset(sf::seconds(
                    std::uniform_real_distribution<float>(0.f, dur - 45.f)(azar_)));
        }

        musica_.play();
        ultimaPista_[l] = i;
        return;
    }

    listaFallida_[l] = true;
    std::cerr << "[Juego] No se pudo abrir ninguna pista de musica ("
              << (disco ? "disc1..4" : "fondo1..4") << ") en assets/audio/musica/.\n";
}

Juego::Juego()
{
    vista_.setSize(sf::Vector2f(ANCHO_VISTA, ALTO_VISTA));
    vista_.setCenter(sf::Vector2f(ANCHO_VISTA / 2.f, ALTO_VISTA / 2.f));

    crearVentana();

    if (!recursos_.cargarFuente("principal",
                                "assets/fuentes/principal.ttf"))
    {
        std::cerr << "[Juego] No se pudo cargar la fuente principal.\n";
    }

    if (!partida_.actividades.cargarDesdeArchivo("data/actividades.txt"))
    {
        std::cerr << "[Juego] Hubo problemas al cargar data/actividades.txt.\n";
    }

    if (!partida_.fases.cargarDesdeArchivo("data/fases.txt"))
    {
        std::cerr << "[Juego] Hubo problemas al cargar data/fases.txt.\n";
    }

    // S3-7: musica de fondo aleatoria.
    ponerSiguientePista();

    // S3-8: el juego arranca en el menu de inicio; "Jugar" crea la partida.
    static const sf::Font fuenteVacia;   // por si la fuente no cargo
    const sf::Font* fuente = recursos_.obtenerFuente("principal");

    pila_.pushState(std::make_unique<MenuState>(
        &pila_,
        (fuente != nullptr) ? *fuente : fuenteVacia,
        [this]() { iniciarPartida(); },
        [this]() { ventana_.close(); }
    ));
    if (auto* menu = dynamic_cast<MenuState*>(pila_.top()))
        configurarMenu(*menu);
}

void Juego::mostrarMenu()
{
    static const sf::Font fuenteVacia;
    const sf::Font* fuente = recursos_.obtenerFuente("principal");

    pila_.pushState(std::make_unique<MenuState>(
        &pila_,
        (fuente != nullptr) ? *fuente : fuenteVacia,
        [this]() { iniciarPartida(); },
        [this]() { ventana_.close(); }
    ));
    if (auto* menu = dynamic_cast<MenuState*>(pila_.top()))
        configurarMenu(*menu);
}

// S3-7: imagen de fondo del menu (assets/ui/menu_fondo.png) y boton Opciones.
void Juego::configurarMenu(MenuState& menu)
{
    // Tres fondos (assets/ui/menu_fondo1.png, 2 y 3) que se turnan al azar:
    // cada vez que aparece el menu sale uno distinto al anterior.
    // Si la imagen ya trae el titulo dibujado, poner TITULO_EN_IMAGEN en true.
    constexpr bool TITULO_EN_IMAGEN = true;

    std::vector<const sf::Texture*> fondos;
    for (int i = 1; i <= 3; ++i)
    {
        const std::string clave = "menu_fondo" + std::to_string(i);
        if (recursos_.obtenerTextura(clave) == nullptr)
            recursos_.cargarTextura(clave, "assets/ui/" + clave + ".png");

        if (const sf::Texture* t = recursos_.obtenerTextura(clave))
            fondos.push_back(t);
    }

    std::vector<const sf::Texture*> candidatos;
    for (const sf::Texture* t : fondos)
        if (fondos.size() == 1 || t != ultimoFondoMenu_)
            candidatos.push_back(t);

    const sf::Texture* elegido = nullptr;
    if (!candidatos.empty())
        elegido = candidatos[std::uniform_int_distribution<size_t>(0, candidatos.size() - 1)(azar_)];

    ultimoFondoMenu_ = elegido;
    menu.fijarFondo(elegido);
    menu.fijarTitulo(!TITULO_EN_IMAGEN);

    // S3-9: Continuar solo aparece si hay una partida guardada.
    if (Guardado::existe())
        menu.fijarAlContinuar([this]() { continuarPartida(); });

    menu.fijarAlOpciones([this]()
    {
        static const sf::Font fuenteVacia;
        const sf::Font* fuente = recursos_.obtenerFuente("principal");

        pila_.pushState(std::make_unique<OpcionesState>(
            &pila_, (fuente != nullptr) ? *fuente : fuenteVacia, recursos_));
    });

    // S3-10: ranking de partidas terminadas.
    menu.fijarAlRanking([this]()
    {
        static const sf::Font fuenteVacia;
        const sf::Font* fuente = recursos_.obtenerFuente("principal");

        pila_.pushState(std::make_unique<RankingState>(
            &pila_, (fuente != nullptr) ? *fuente : fuenteVacia, -1, nullptr));
    });
}

// S3-9: retoma la partida guardada (sin intro). Si el archivo esta danado se
// vuelve al menu en lugar de empezar una partida a medias.
void Juego::continuarPartida()
{
    partida_.reiniciar();

    auto exploracion = std::make_unique<EstadoExploracion>(&pila_, recursos_, partida_);

    if (!exploracion->cargarPartida())
    {
        std::cerr << "[Juego] No se pudo cargar saves/partida.txt.\n";
        mostrarMenu();
        return;
    }

    pila_.pushState(std::move(exploracion));
}

void Juego::iniciarPartida()
{
    partida_.reiniciar();
    std::vector<DiapositivaIntro> intro = {
        {
            "assets/intro/intro_1.png",
            "Sobreviviendo al Semestre: administra 8 semanas de vida universitaria y equilibra tus energías para no caer en el intento."
        },
        {
            "assets/intro/intro_2.png",
            "Asiste a clases, estudia y supera las fases de Cálculo (examen la 3.ª semana), Física (examen la 5.ª semana) y Programación (última y 8.ª semana) antes de que lleguen los exámenes."
        },
        {
            "assets/intro/intro_3.png",
            "Dormir, comer, ordenar o salir de rumba (viernes o fin de semana) sube o baja tus stats: cada decisión importa."
        },
        {
            "assets/intro/intro_4.png",
            "¿Lograrás aprobar y graduarte con buenos números, o terminarás sobreviviendo de milagro?"
        }
    };

    pila_.pushState(
        std::make_unique<EstadoExploracion>(&pila_, recursos_, partida_)
    );
    pila_.pushState(
        std::make_unique<IntroState>(&pila_, recursos_, std::move(intro))
    );
}

void Juego::ejecutar()
{
    reloj_.restart();

    while (ventana_.isOpen())
    {
        float dt = reloj_.restart().asSeconds();

        if (dt > DT_MAXIMO)
            dt = DT_MAXIMO;

        procesarEventos();
        actualizar(dt);
        dibujar();
    }
}

void Juego::procesarEventos()
{
#if SFML_VERSION_MAJOR >= 3

    while (const std::optional evento = ventana_.pollEvent())
    {
        if (evento->is<sf::Event::Closed>())
        {
            ventana_.close();
            continue;
        }

        if (evento->is<sf::Event::Resized>())
        {
            ajustarVista();
            continue;
        }

        if (const auto* tecla = evento->getIf<sf::Event::KeyPressed>())
        {
            if (tecla->code == sf::Keyboard::Key::F11)
            {
                pantallaCompleta_ = !pantallaCompleta_;
                crearVentana();
                continue;
            }
            if (tecla->code == sf::Keyboard::Key::F10)
            {
                modoEscala_ = (modoEscala_ == ModoEscala::Entero)
                                  ? ModoEscala::Fraccionario
                                  : ModoEscala::Entero;
                ajustarVista();
                continue;
            }
        }

        // S3-7: Esc en el menu de destinos = se cierra la puerta.
        if (dynamic_cast<MenuDestinos*>(pila_.top()) != nullptr)
        {
            if (const auto* t = evento->getIf<sf::Event::KeyPressed>())
                if (t->code == sf::Keyboard::Key::Escape)
                    recursos_.reproducirSonido("puerta_cerrar");
        }

        // S3-7: sonido de click en el menu principal.
        if (dynamic_cast<MenuState*>(pila_.top()) != nullptr)
        {
            bool click = evento->is<sf::Event::MouseButtonPressed>();
            if (const auto* t = evento->getIf<sf::Event::KeyPressed>())
            {
                click = t->code == sf::Keyboard::Key::Up    || t->code == sf::Keyboard::Key::Down ||
                        t->code == sf::Keyboard::Key::W     || t->code == sf::Keyboard::Key::S    ||
                        t->code == sf::Keyboard::Key::Enter || t->code == sf::Keyboard::Key::Space;
            }
            if (click)
                recursos_.reproducirSonido("click");
        }

        pila_.handleEvent(*evento);
    }

#else

    sf::Event evento;

    while (ventana_.pollEvent(evento))
    {
        if (evento.type == sf::Event::Closed)
            ventana_.close();
        else
            pila_.handleEvent(evento);
    }

#endif
}

void Juego::actualizar(float dt)
{
    pila_.update(dt);

    // S3-7: musica. Fondo en exploracion; disc1..4 en la animacion de la
    // discoteca; en las demas animaciones y minijuegos se silencia (con fundido).
    State* cima = pila_.top();
    const auto* anim = dynamic_cast<AnimacionState*>(cima);
    // S3-7: al terminar una animacion se cortan sus efectos largos.
    if (enAnimacionPrevia_ && anim == nullptr)
    {
        for (const char* nombre : { "comer_casa", "cafeteria", "ducha", "bostezo", "campana", "examen", "ping_pong" })
            recursos_.detenerSonido(nombre);
    }
    enAnimacionPrevia_ = (anim != nullptr);

    // S3-7: al terminar el bus o la pantalla de fin de semana se cortan sus efectos.
    const bool enBus = dynamic_cast<BusState*>(cima) != nullptr;
    if (enBusPrevio_ && !enBus)
        recursos_.detenerSonido("bus");
    enBusPrevio_ = enBus;

    const auto* finSemana = dynamic_cast<FinDeSemanaState*>(cima);
    if (enFinSemanaPrevio_ && finSemana == nullptr)
    {
        recursos_.detenerSonido("fin_aseo");
        recursos_.detenerSonido("fin_estudio");
    }
    enFinSemanaPrevio_ = (finSemana != nullptr);

    // La musica de discoteca suena en esa animacion y en el fin de semana de rumba.
    const bool enDisco = (anim != nullptr && anim->tipo() == TipoAnimacion::Discoteca) ||
                         (finSemana != nullptr && finSemana->tipo() == TipoFinDeSemana::Rumba);
    const bool silenciar = (anim != nullptr && !enDisco) ||
                           dynamic_cast<Minijuego*>(cima) != nullptr;

    const ListaMusica deseada = enDisco ? ListaMusica::Disco : ListaMusica::Fondo;
    if (deseada != listaMusica_)
    {
        listaMusica_ = deseada;      // la animacion de disco dura poco: cambia ya
        volumenMusica_ = 0.f;
        ponerSiguientePista();
    }
    else if (musicaTermino(musica_))
    {
        ponerSiguientePista();       // termino la cancion: sigue otra al azar
    }

    volumenMusica_ = acercar(volumenMusica_, silenciar ? 0.f : recursos_.volumenMusica(),
                             VOLUMEN_MUSICA * dt / 0.8f);   // ~0.8 s
    musica_.setVolume(volumenMusica_);

    // Bug 8: en minijuegos, respetar el slider de Efectos a nivel global.
    if (dynamic_cast<Minijuego*>(cima) != nullptr)
        sf::Listener::setGlobalVolume(recursos_.volumenEfectos());
    else
        sf::Listener::setGlobalVolume(100.f);

    // S3-7: el menu de pausa pidio entrar o salir de pantalla completa
    if (recursos_.tomarPeticionPantalla())
    {
        pantallaCompleta_ = !pantallaCompleta_;
        crearVentana();
    }

    // S3-5: despues del final, el juego vuelve al menu
    if (partida_.peticion == Partida::Peticion::VolverAlMenu)
    {
        partida_.peticion = Partida::Peticion::Ninguna;
        pila_.clearStates();
        mostrarMenu();
    }
}

void Juego::dibujar()
{
    ventana_.clear(sf::Color::Black);

    pila_.draw(ventana_);

    ventana_.display();
}

void Juego::crearVentana()
{
    if (pantallaCompleta_)
    {
        ventana_.create(sf::VideoMode::getDesktopMode(),
                        "Sobreviviendo al Semestre",
                        sf::State::Fullscreen);
    }
    else
    {
        ventana_.create(sf::VideoMode({ANCHO_VENTANA, ALTO_VENTANA}),
                        "Sobreviviendo al Semestre",
                        sf::Style::Default,
                        sf::State::Windowed);
    }

    // create() reinicia estos ajustes, por eso se repiten aquí.
    ventana_.setFramerateLimit(60);
    ventana_.setKeyRepeatEnabled(false);

    recursos_.fijarPantallaCompleta(pantallaCompleta_);   // S3-7
    ajustarVista();
}

void Juego::ajustarVista()
{
    const sf::Vector2u t = ventana_.getSize();
    if (t.x == 0 || t.y == 0)
        return;

    const float tx = static_cast<float>(t.x);
    const float ty = static_cast<float>(t.y);

    float escala = std::min(tx / ANCHO_VISTA, ty / ALTO_VISTA);

    if (modoEscala_ == ModoEscala::Entero && escala >= 1.f)
        escala = std::floor(escala);

    // Tamaño y posición en píxeles enteros para que el borde quede nítido.
    const float anchoPx = std::round(ANCHO_VISTA * escala);
    const float altoPx  = std::round(ALTO_VISTA * escala);
    const float x = std::floor((tx - anchoPx) / 2.f);
    const float y = std::floor((ty - altoPx) / 2.f);

    vista_.setViewport(crearRect(x / tx, y / ty, anchoPx / tx, altoPx / ty));
    ventana_.setView(vista_);
}