#include "world/EstadoExploracion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/CompatSFML.hpp"
#include "core/StateStack.hpp"
#include "world/LectorObjetos.hpp"
#include "world/LectorMuebles.hpp"
#include "world/LectorNpcs.hpp"
#include "world/LectorRastros.hpp"
#include "world/Rastros.hpp"
#include "dialogue/DialogoState.hpp"
#include "world/AnimacionState.hpp"
#include "world/ColapsoState.hpp"
#include "world/BusState.hpp"
#include "world/ClaseState.hpp"
#include "world/ExamenState.hpp"
#include "world/FinDeSemanaState.hpp"
#include "systems/Guardado.hpp"
#include "ui/MenuPausa.hpp"
#include "ui/AvisoEstadisticas.hpp"
#include "ui/PedirNombreState.hpp"
#include "ui/RankingState.hpp"
#include "systems/Ranking.hpp"
#include "ui/ResumenState.hpp"
#include "world/MenuDestinos.hpp"
#include "minigames/Minijuego.hpp"
#include "minigames/MinijuegoPrueba.hpp"
#include "minigames/SeleccionEstudio.hpp"
#include "minigames/MataLaIntegral.hpp"
#include "minigames/MemorizaLaSecuencia.hpp"
#include "minigames/MantenElFoco.hpp"
#include "minigames/Proyectil.hpp"
#include "minigames/ArcadeDeBugs.hpp"
#include "minigames/Frotar.hpp"
#include "minigames/ZonaVerde.hpp"
#include "minigames/PongRetro.hpp"
#include "minigames/DuckHunt.hpp"
#include "minigames/Juego2048.hpp"

namespace
{
    // Rectángulo entre dos puntos (en cualquier orden), en píxeles enteros y
    // recortado al área de juego de 640x360.
    struct Caja
    {
        float x, y, ancho, alto;
    };

    Caja cajaEntre(sf::Vector2f a, sf::Vector2f b)
    {
        const float x1 = std::clamp(std::floor(std::min(a.x, b.x)), 0.f, 640.f);
        const float y1 = std::clamp(std::floor(std::min(a.y, b.y)), 0.f, 360.f);
        const float x2 = std::clamp(std::ceil(std::max(a.x, b.x)), 0.f, 640.f);
        const float y2 = std::clamp(std::ceil(std::max(a.y, b.y)), 0.f, 360.f);

        return { x1, y1, x2 - x1, y2 - y1 };
    }

    // Número entero como texto, para las líneas que se copian a los .txt.
    std::string entero(float valor)
    {
        return std::to_string(std::lround(valor));
    }

    std::string recortarEspacios(const std::string& texto)
    {
        const std::size_t inicio = texto.find_first_not_of(" \t\r\n");
        if (inicio == std::string::npos)
            return "";
        const std::size_t fin = texto.find_last_not_of(" \t\r\n");
        return texto.substr(inicio, fin - inicio + 1);
    }

    bool esSinCuadro(const std::string& actividad)
    {
        return actividad == "cama" || actividad == "puerta" || actividad == "ducharse";
    }
}

namespace
{
    // Tamaño de la vista lógica (el mismo que usa Juego).
    constexpr float ANCHO_VISTA = 640.f;
    constexpr float ALTO_VISTA  = 360.f;

    // Espera mínima para que se lea la tarjeta de estadísticas antes del aviso de cierre.
    constexpr float ESPERA_CIERRE_ESCENA = 2.6f;

    // Caja de texto modal.
    constexpr unsigned TAM_TEXTO_MENSAJE = 14;
    constexpr float    RELLENO_CAJA      = 20.f;   // espacio entre texto y borde

    // Transición fina (fundido suave al entrar a una escena o abrir mensajes).
    constexpr float VELOCIDAD_TRANSICION_ESCENA = 520.f;
    constexpr float VELOCIDAD_TRANSICION_CAJA   = 750.f;

    // Número redondeado con signo: "+15", "-5", "0".
    std::string conSigno(float valor)
    {
        const long entero = std::lround(valor);
        return std::string(entero > 0 ? "+" : "") + std::to_string(entero);
    }

    // Nombres para mostrar (con tilde).
    const char* nombreVisible(Stat s)
    {
        switch (s)
        {
        case Stat::SaludMental: return "Salud mental";
        case Stat::Energia:     return "Energía";
        case Stat::Estres:      return "Estrés";
        case Stat::Dopamina:    return "Dopamina";
        case Stat::Dinero:      return "Dinero";
        default:                return "?";
        }
    }

    // Beneficio = verde (true), perjuicio = rojo (false).
    // En Estrés bajar es bueno (delta < 0) y subir es malo (delta > 0).
    // En las demás estadísticas (Energía, Salud mental, Dopamina, Dinero),
    // subir es bueno (delta > 0) y bajar es malo (delta < 0).
    bool esCambioBueno(Stat s, float delta)
    {
        if (delta == 0.f)
            return true;

        if (s == Stat::Estres)
            return delta < 0.f;

        return delta > 0.f;
    }

    const char* nombreMateriaConTilde(Materia m)
    {
        switch (m)
        {
            case Materia::Calculo:      return "Cálculo";
            case Materia::Fisica:       return "Física";
            case Materia::Programacion: return "Programación";
            default:                    return "?";
        }
    }
}

namespace
{
    // S3-4: carga assets/animaciones/<prefijo>_1.png, _2.png... (las que existan).
    // Si desde > 1, empieza en esa imagen. Devuelve una lista vacia si no hay
    // ninguna: la animacion usa entonces el dibujo provisional de codigo.
    std::vector<const sf::Texture*> cargarImagenesAnimacion(GestorRecursos& recursos,
                                                            const std::string& prefijo,
                                                            int desde = 1)
    {
        std::vector<const sf::Texture*> imagenes;

        for (int i = desde; i <= 8; ++i)
        {
            const std::string nombre = prefijo + "_" + std::to_string(i);
            const std::string clave  = "anim_" + nombre;
            const std::string ruta   = "assets/animaciones/" + nombre + ".png";

            if (recursos.obtenerTextura(clave) == nullptr)
            {
                if (!std::filesystem::exists(ruta))
                    break;
                recursos.cargarTextura(clave, ruta);
            }

            if (sf::Texture* t = recursos.obtenerTextura(clave))
            {
                t->setSmooth(true);   // se reducen de 1024 a 640: suavizado para que no brillen
                imagenes.push_back(t);
            }
            else
                break;
        }
        return imagenes;
    }

    std::vector<const sf::Texture*> cargarTexturasPorNombre(
        GestorRecursos& recursos,
        const std::initializer_list<const char*>& nombres)
    {
        std::vector<const sf::Texture*> imagenes;

        for (const char* nombre : nombres)
        {
            const std::string clave = std::string("anim_") + nombre;
            const std::string ruta  = std::string("assets/animaciones/") + nombre + ".png";

            if (recursos.obtenerTextura(clave) == nullptr)
            {
                if (!std::filesystem::exists(ruta))
                    continue;
                recursos.cargarTextura(clave, ruta);
            }

            if (sf::Texture* t = recursos.obtenerTextura(clave))
            {
                t->setSmooth(true);
                imagenes.push_back(t);
            }
        }
        return imagenes;
    }
}

EstadoExploracion::EstadoExploracion(StateStack* pila,
                                     GestorRecursos& recursos,
                                     Partida& partida)
    : State(pila),
      recursos_(recursos),
      partida_(partida),
      estadisticas_(partida.estadisticas),
      tiempo_(partida.tiempo),
      personaje_(),
      textoMensaje_(fuente(), "", TAM_TEXTO_MENSAJE)   // en SFML 3 el texto necesita fuente al crearse
{
    hud_.iniciar(recursos_);

    for (int i = 1; i <= 6; ++i)
    {
        const std::string clave = "colapso_" + std::to_string(i);
        recursos_.cargarTextura(
            clave,
            "assets/sprites/" + clave + ".png"
        );
        if (sf::Texture* t = recursos_.obtenerTextura(clave))
            t->setSmooth(true);
    }

    // --------------------------------------------------------
    // S2-8: registro temporal de minijuegos.
    // --------------------------------------------------------

    const std::vector<std::string> juegosEstudio = {
        "estudio_calculo",
        "estudio_fisica",
        "estudio_programacion",
        "estudio_generico_1",
        "estudio_generico_2"
    };

    const std::vector<std::string> juegosPC = {
        "pc_prueba_1",
        "pc_prueba_2",
        "pc_prueba_3"
    };

    auto registrarGrupo =
        [this](const std::vector<std::string>& ids,
               const std::string& categoria)
    {
        for (const std::string& id : ids)
        {
            const bool registrado =
                registroMinijuegos_.registrar(
                    id,
                    categoria,
                    [this, id](StateStack* pila, Minijuego::AlTerminar alTerminar) -> std::unique_ptr<Minijuego>
                    {
                        // Minijuego real de Calculo.
                        if (id == "estudio_calculo")
                        {
                            return std::make_unique<MataLaIntegral>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }
                        // S2-8: minijuego definitivo "Manten el Foco".
                        if (id == "estudio_generico_1")
                        {
                            return std::make_unique<MantenElFoco>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }
                        // Minijuego real de estudio generico:
                        // Memoriza la secuencia.
                        if (id == "estudio_generico_2")
                        {
                            return std::make_unique<MemorizaLaSecuencia>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }

                        // S2-8: minijuego definitivo especifico de Fisica.
                        if (id == "estudio_fisica")
                        {
                            return std::make_unique<Proyectil>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }

                        // S2-8: minijuego definitivo de Programacion.
                        if (id == "estudio_programacion")
                        {
                            return std::make_unique<ArcadeDeBugs>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }

                        if (id == "pc_prueba_1")
                        {
                            return std::make_unique<PongRetro>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }

                        if (id == "pc_prueba_2")
                        {
                            return std::make_unique<DuckHunt>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }

                        if (id == "pc_prueba_3")
                        {
                            return std::make_unique<Juego2048>(
                                pila,
                                fuente(),
                                std::move(alTerminar)
                            );
                        }
                        // Los demas minijuegos mantienen
                        // su implementacion actual.
                        return std::make_unique<MinijuegoPrueba>(
                            pila,
                            fuente(),
                            id,
                            std::move(alTerminar)
                        );
                    }
                );

            if (!registrado)
            {
                std::cerr
                    << "[Minijuegos] No se pudo registrar: "
                    << id << '\n';
            }
        }
    };

    registrarGrupo(juegosEstudio, "estudio");
    registrarGrupo(juegosPC, "computadora");

    // S2-8: minijuego de la actividad lavar platos.
    registroMinijuegos_.registrar(
        "lavar_platos",
        "hogar",
        [this](StateStack* pila,
               Minijuego::AlTerminar alTerminar)
            -> std::unique_ptr<Minijuego>
        {
            return std::make_unique<Frotar>(
                pila,
                fuente(),
                std::move(alTerminar)
            );
        }
    );

    // S2-8: minijuego definitivo de ejercicio.
    registroMinijuegos_.registrar(
        "ejercicio",
        "hogar",
        [this](StateStack* pila,
               Minijuego::AlTerminar alTerminar)
            -> std::unique_ptr<Minijuego>
        {
            return std::make_unique<ZonaVerde>(
                pila,
                fuente(),
                std::move(alTerminar)
            );
        }
    );

    // --------------------------------------------------------
    // S3-6: hoja de sprites del personaje.
    // --------------------------------------------------------

    const std::string rutaPersonaje =
        "assets/sprites/personaje.png";

    if (std::filesystem::exists(rutaPersonaje))
        recursos_.cargarTextura("personaje", rutaPersonaje);

    if (const sf::Texture* texturaPersonaje =
            recursos_.obtenerTextura("personaje"))
    {
        personaje_.ponerHojaSprites(*texturaPersonaje);
    }

    // --------------------------------------------------------
    // S2-5: efectos del fin de semana.
    // --------------------------------------------------------

    if (!finDeSemana_.cargarDesdeArchivo(
            "data/fin_de_semana.txt"))
    {
        std::cerr
            << "[EstadoExploracion] Hubo problemas al cargar "
            << "data/fin_de_semana.txt.\n";
    }

    // --------------------------------------------------------
    // S2-6: pesos de los examenes.
    // --------------------------------------------------------

    if (!partida_.notas.cargarDesdeArchivo("data/notas.txt"))
    {
        std::cerr
            << "[EstadoExploracion] Hubo problemas al cargar "
            << "data/notas.txt.\n";
    }

    // S3-5: reglas de los finales (data/finales.txt)
    if (!finales_.cargarDesdeArchivo("data/finales.txt"))
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/finales.txt.\n";

    // Configuración visual de la caja de texto (opaca para que se lea bien).
    fondoMensaje_.setFillColor(sf::Color(20, 20, 30, 255));
    fondoMensaje_.setOutlineColor(sf::Color::White);
    fondoMensaje_.setOutlineThickness(2.f);

    if (!mapa_.cargar("data/escenas.txt"))
    {
        std::cerr << "[EstadoExploracion] No se pudo cargar el mapa.\n";
        return;
    }

    if (!LectorObjetos::cargarArchivo("data/objetos.txt", datosObjetos_))
    {
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/objetos.txt.\n";
    }

    if (!LectorMuebles::cargarArchivo("data/muebles.txt", datosMuebles_))
    {
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/muebles.txt.\n";
    }

    cargarResaltes("data/resaltes.txt");

    // Avisa si algún objeto apunta a una escena que no existe.
    for (const DatosObjeto& d : datosObjetos_)
    {
        if (mapa_.datos(d.escena) == nullptr)
        {
            std::cerr << "[EstadoExploracion] Objeto en escena inexistente: "
                      << d.escena << '\n';
        }
    }

    // S2-7: dialogos y NPCs.
    if (!dialogos_.cargarDesdeArchivo("data/dialogos.txt"))
    {
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/dialogos.txt.\n";
    }

    if (!LectorNpcs::cargarArchivo("data/npcs.txt", datosNpcs_))
    {
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/npcs.txt.\n";
    }

    // Avisa si algun NPC apunta a una escena o a un dialogo que no existe.
    for (const DatosNpc& d : datosNpcs_)
    {
        if (mapa_.datos(d.escena) == nullptr)
        {
            std::cerr << "[EstadoExploracion] NPC '" << d.nombre
                      << "' en escena inexistente: " << d.escena << '\n';
        }
        if (!dialogos_.existe(d.dialogo))
        {
            std::cerr << "[EstadoExploracion] NPC '" << d.nombre
                      << "' con dialogo inexistente: " << d.dialogo << '\n';
        }
    }

    // S3-3: rastro de los salones y avisos de cambio de fase (data/rastros.txt).
    if (!LectorRastros::cargarArchivo("data/rastros.txt", datosRastros_, mensajesFase_))
    {
        std::cerr << "[EstadoExploracion] Hubo problemas al cargar data/rastros.txt.\n";
    }

    for (const DatosRastro& d : datosRastros_)
    {
        if (mapa_.datos(d.escena) == nullptr)
        {
            std::cerr << "[EstadoExploracion] Rastro en escena inexistente: "
                      << d.escena << '\n';
        }
    }

    rastroVisto_.assign(datosRastros_.size(), 0);
    faseVista_ = partida_.faseSemestre();

    cambiarEscena(mapa_.raiz());
}

void EstadoExploracion::cargarResaltes(const std::string& ruta)
{
    resaltes_.clear();
    offsetsEF4_.clear();

    std::ifstream archivo(ruta);
    if (!archivo.is_open())
        return;

    std::string linea;
    int numLinea = 0;

    while (std::getline(archivo, linea))
    {
        ++numLinea;
        const std::string limpia = recortarEspacios(linea);
        if (limpia.empty() || limpia[0] == '#')
            continue;

        const char separador = (limpia.find('|') != std::string::npos) ? '|' : ';';
        std::stringstream ss(limpia);
        std::string campo;
        std::vector<std::string> partes;

        while (std::getline(ss, campo, separador))
            partes.push_back(recortarEspacios(campo));

        if (!partes.empty() && partes[0] == "resalte")
            partes.erase(partes.begin());

        if (partes.size() < 6)
        {
            std::cerr << "[EstadoExploracion] Linea invalida en " << ruta
                      << ":" << numLinea << '\n';
            continue;
        }

        try
        {
            Resalte r;
            r.escena = partes[0];
            r.actividad = partes[1];
            float x = std::stof(partes[2]);
            float y = std::stof(partes[3]);
            float ancho = std::stof(partes[4]);
            float alto = std::stof(partes[5]);

            if (esSinCuadro(r.actividad) && ancho <= 0.f && alto <= 0.f)
            {
                if (r.actividad == "puerta")
                {
                    if (r.escena == "universidad")
                    {
                        x = 294.f;
                        y = 93.f;
                        ancho = 50.f;
                        alto = 100.f;
                    }
                    else if (r.escena == "biblioteca")
                    {
                        x = 295.f;
                        y = 109.f;
                        ancho = 50.f;
                        alto = 100.f;
                    }
                    else
                    {
                        x = 560.f;
                        y = 140.f;
                        ancho = 50.f;
                        alto = 100.f;
                    }
                }
                else
                {
                    x = 60.f;
                    y = 120.f;
                    ancho = 60.f;
                    alto = 50.f;
                }
            }

            sf::Vector2f offsetE(ancho * 0.5f, -14.f);
            if (r.escena == "apartamento")
            {
                if (r.actividad == "cama")        offsetE = sf::Vector2f(88.f - x, 64.f - y);
                else if (r.actividad == "puerta")      offsetE = sf::Vector2f(626.f - x, 118.f - y);
                else if (r.actividad == "ducharse")    offsetE = sf::Vector2f(320.f - x, 62.f - y);
                else if (r.actividad == "leer_manual") offsetE = sf::Vector2f(524.f - x, 335.f - y);
                else if (r.actividad == "ejercicio")   offsetE = sf::Vector2f(329.f - x, 299.f - y);
            }
            else if (r.escena == "universidad" && r.actividad == "puerta")
            {
                offsetE = sf::Vector2f(322.f - x, 121.f - y);
            }
            else if (r.escena == "biblioteca" && r.actividad == "puerta")
            {
                offsetE = sf::Vector2f(320.f - x, 132.f - y);
            }

            if (partes.size() >= 7 && partes[6].rfind("e=", 0) == 0)
            {
                const std::string coords = partes[6].substr(2);
                const std::size_t coma = coords.find(',');
                if (coma != std::string::npos)
                {
                    const float ex = std::stof(recortarEspacios(coords.substr(0, coma)));
                    const float ey = std::stof(recortarEspacios(coords.substr(coma + 1)));
                    offsetE = sf::Vector2f(ex - x, ey - y);
                }
            }

            r.area = crearRect(x, y, ancho, alto);
            resaltes_.push_back(std::move(r));
            offsetsEF4_.push_back(offsetE);
        }
        catch (...)
        {
            std::cerr << "[EstadoExploracion] Numeros invalidos en " << ruta
                      << ":" << numLinea << '\n';
        }
    }
}

const sf::Font& EstadoExploracion::fuente() const
{
    // Si la fuente no cargó, se usa una vacía para no fallar.
    static const sf::Font vacia;

    const sf::Font* f = recursos_.obtenerFuente("principal");
    return (f != nullptr) ? *f : vacia;
}

void EstadoExploracion::aplicarFondo()
{
    if (!escena_)
        return;

    const DatosEscena* datos = mapa_.datos(escena_->id());
    if (datos == nullptr)
        return;

    const std::string base =
        (datos->fondo.empty() || datos->fondo == "-") ? datos->id : datos->fondo;

    const Bloque b = tiempo_.bloque();
    const bool noche = (b == Bloque::Noche || b == Bloque::Madrugada);

    // De noche se usa <id>_noche.png si existe; si no, el de día.
    std::string nombre = base;
    if (noche && std::filesystem::exists("assets/backgrounds/" + base + "_noche.png"))
        nombre = base + "_noche";

    const std::string clave = "fondo_" + nombre;
    const std::string ruta  = "assets/backgrounds/" + nombre + ".png";

    if (recursos_.obtenerTextura(clave) == nullptr && std::filesystem::exists(ruta))
        recursos_.cargarTextura(clave, ruta);

    if (const sf::Texture* fondo = recursos_.obtenerTextura(clave))
        escena_->ponerFondo(*fondo);

    fondoNocturno_ = noche;
}

// S3-9: guardado de partida.
bool EstadoExploracion::guardarPartida()
{
    const std::string idEscena = escena_ ? escena_->id() : mapa_.raiz();

    DatosGuardado datos = Guardado::capturar(
        estadisticas_, partida_.notas, tiempo_, asistencia_, colapso_,
        historial_, finDeSemana_, idEscena);
    datos.usos = partida_.actividades.usosActuales();

    return Guardado::escribir(datos);
}

bool EstadoExploracion::cargarPartida()
{
    DatosGuardado datos;

    if (!Guardado::leer(datos))
        return false;

    Guardado::aplicar(datos, estadisticas_, partida_.notas, tiempo_, asistencia_,
                      colapso_, historial_, finDeSemana_);

    for (const auto& u : datos.usos)
        partida_.actividades.restaurarUso(u.first, u.second);

    // Si se carga después de la mañana, la falta de hoy ya se evaluó.
    faltaClaseVerificadaHoy = (tiempo_.bloque() != Bloque::Manana);

    // La partida ya empezo: no repetir la guia ni los avisos de fase.
    guiaInicialMostrada_ = true;
    faseVista_ = partida_.faseSemestre();

    cambiarEscena(datos.escena);   // si la escena ya no existe, se queda en la inicial
    return true;
}

void EstadoExploracion::cambiarEscena(const std::string& id)
{
    const DatosEscena* datos = mapa_.datos(id);

    if (datos == nullptr)
    {
        std::cerr << "[EstadoExploracion] Escena inexistente: "
                  << id << '\n';
        return;
    }

    escena_ = std::make_unique<Escena>(*datos, mapa_.rectangulos(id), [this]() { abrirMenuDestinos(); });

    aplicarFondo();

    // Transición suave al entrar en la nueva escena.
    alfaEscena_ = 0.f;

    colisionesNuevas_ = 0;
    arrastrando_ = false;
    zonaActiva_ = nullptr;
    zonaRedimensionando_ = false;
    muebleActivo_ = nullptr;
    muebleAjustandoBase_ = false;
    resalteActivo_ = -1;
    resalteRedimensionando_ = false;
    resalteMoviendoE_ = false;
    animacionesPendientes_.clear();
    destinoBusAlCerrar_.reset();
    destinoBusPendiente_.reset();
    esperaCierreEscena_ = 0.f;
    esperaColapso_ = 0.f;
    esperandoColapso_ = false;
    esperandoFinAnimacionStats_ = false;
    nombreAvisoPendiente_.clear();
    lineasAvisoPendientes_.clear();
    fijarAvisoPendiente_ = false;
    avisoStats_.limpiar();
    personaje_.colocar(escena_->spawn());

    crearObjetos(id);
    crearMuebles(id);
    crearNpcs(id);     // S2-7
    crearRastros(id);  // S3-3
}

void EstadoExploracion::iniciarBus(const std::string& idDestino)
{
    recursos_.reproducirSonido("bus");   // S3-7
    const Bloque b = tiempo_.bloque();
    const bool esNoche = (b == Bloque::Noche || b == Bloque::Madrugada);

    auto imagenes = esNoche
        ? cargarTexturasPorNombre(recursos_, { "busnoche1", "busnoche2" })
        : cargarTexturasPorNombre(recursos_, { "busdia1", "busdia2" });

    m_stack->pushState(std::make_unique<BusState>(
        m_stack,
        std::move(imagenes),
        [this, idDestino]() { cambiarEscena(idDestino); }
    ));
}

void EstadoExploracion::crearObjetos(const std::string& idEscena)
{
    zonaActiva_ = nullptr;
    objetos_.clear();

    std::optional<Materia> examenHoy = tiempo_.examenHoy();
    bool esMananaDeExamen = examenHoy.has_value() && (tiempo_.bloque() == Bloque::Manana);
    std::optional<sf::FloatRect> areaClaseExamen;

    for (const DatosObjeto& d : datosObjetos_)
    {
        if (d.escena != idEscena)
            continue;

        // Si es la mañana del examen, ocultamos el botón de "asistir_clase" del salón correspondiente
        // y conservamos su rectángulo para colocar ahí "presentar_examen".
        if (esMananaDeExamen && d.actividad == "asistir_clase")
        {
            bool esSalonCorrespondiente =
                (idEscena == "salon_calculo" && examenHoy.value() == Materia::Calculo) ||
                (idEscena == "salon_fisica" && examenHoy.value() == Materia::Fisica) ||
                (idEscena == "laboratorio" && examenHoy.value() == Materia::Programacion);

            if (esSalonCorrespondiente)
            {
                areaClaseExamen = crearRect(d.x, d.y, d.ancho, d.alto);
                continue; // Salta esta iteración para no dibujar el botón de clase
            }
        }

        // "cama" no es una actividad de actividades.txt: usarActividad la
        // traduce a siesta o dormir según la hora.
        const bool esCama = (d.actividad == "cama");
        const DatosActividad* actividad = partida_.actividades.buscar(d.actividad);

        if (actividad == nullptr && !esCama)
        {
            std::cerr << "[EstadoExploracion] Objeto con actividad desconocida: "
                      << d.actividad << '\n';
            continue;
        }

        const std::string etiqueta = esCama ? "Cama" : actividad->nombre;

        objetos_.push_back(std::make_unique<ObjetoActividad>(
            crearRect(d.x, d.y, d.ancho, d.alto),
            d.actividad,
            etiqueta,
            [this](const std::string& id) { usarActividad(id); }
        ));
    }

    // --- INSTANCIACIÓN DINÁMICA DE EXÁMENES (Solo en la mañana del examen) ---
    if (esMananaDeExamen)
    {
        bool mostrarExamen = false;
        if (idEscena == "salon_calculo" && examenHoy.value() == Materia::Calculo)
            mostrarExamen = true;
        else if (idEscena == "salon_fisica" && examenHoy.value() == Materia::Fisica)
            mostrarExamen = true;
        else if (idEscena == "laboratorio" && examenHoy.value() == Materia::Programacion)
            mostrarExamen = true;

        if (mostrarExamen)
        {
            const DatosActividad* actExamen = partida_.actividades.buscar("presentar_examen");
            if (actExamen != nullptr)
            {
                const sf::FloatRect areaExamen =
                    areaClaseExamen.value_or(crearRect(250.f, 90.f, 140.f, 50.f));

                objetos_.push_back(std::make_unique<ObjetoActividad>(
                    areaExamen,
                    "presentar_examen",
                    actExamen->nombre,
                    [this](const std::string& id) { usarActividad(id); }
                ));
            }
        }
    }
}

void EstadoExploracion::encolarOEjecutarAnimacion(std::function<void()> lanzar, bool aplazar)
{
    if (!lanzar)
        return;

    if (aplazar)
        animacionesPendientes_.push_back(std::move(lanzar));
    else
        lanzar();
}

void EstadoExploracion::consumirAnimacionesPendientes()
{
    if (animacionesPendientes_.empty())
        return;

    auto cola = std::move(animacionesPendientes_);
    animacionesPendientes_.clear();

    for (auto& lanzar : cola)
    {
        if (lanzar)
            lanzar();
    }
}

// ---------------------------------------------------------------
// Actividades y mensajes
// ---------------------------------------------------------------
void EstadoExploracion::usarActividad(const std::string& idSolicitada)
{
    // --------------------------------------------------------
    // S2-6: identificar la actividad solicitada.
    // --------------------------------------------------------

    std::string idActividad = idSolicitada;

    // La cama es un solo objeto.
    // Segun la hora, permite dormir o tomar una siesta.
    if (idActividad == "cama")
    {
        const Bloque b = partida_.tiempo.bloque();

        idActividad =
            (b == Bloque::Noche || b == Bloque::Madrugada)
                ? "dormir"
                : "siesta";
    }

    // --------------------------------------------------------
    // S2-8: apertura de minijuegos desde las actividades.
    // --------------------------------------------------------

    const bool esComputadora =
        (idActividad == "computadora");

    const bool esEstudio =
        (idActividad == "estudiar_casa" ||
         idActividad == "estudiar_biblio");

    const bool esLavarPlatos =
        (idActividad == "lavar_platos");

    const bool esEjercicio =
        (idActividad == "ejercicio");

    if (!aplicandoResultadoMinijuego_ &&
        (esComputadora || esEstudio || esLavarPlatos || esEjercicio))
    {
        // Comprobar primero si la actividad esta disponible.
        // Esta consulta no consume tiempo ni estadisticas.
        const EstadoActividad disponibilidad =
            partida_.actividades.puedeHacer(
                idActividad,
                partida_.estadisticas,
                partida_.tiempo
            );

        if (disponibilidad == EstadoActividad::Disponible)
        {
            std::string idMinijuego;

            if (esEjercicio)
            {
                // Hacer ejercicio abre directamente Zona Verde.
                idMinijuego = "ejercicio";
            }
            else if (esLavarPlatos)
            {
                // Lavar platos sigue abriendo Frotar.
                idMinijuego = "lavar_platos";
            }
            else if (esComputadora)
            {
                // Sorteo entre los juegos registrados para PC.
                const auto candidatos =
                    registroMinijuegos_.idsDeCategoria(
                        "computadora"
                    );

                idMinijuego = sorteadorMinijuegos_.sortear(
                    "computadora",
                    candidatos
                );
            }
            else
            {
                // Sorteo entre el minijuego de la materia
                // activa y los dos genericos de estudio.
                idMinijuego = sortearMinijuegoEstudio(
                    sorteadorMinijuegos_,
                    partida_.materiaActiva()
                );
            }

            if (idMinijuego.empty())
            {
                mostrarMensaje(
                    "No hay minijuegos disponibles.\n\n"
                    "(Presiona ENTER)"
                );
                return;
            }

            // Crear el minijuego usando su identificador.
            auto minijuego = registroMinijuegos_.crear(
                idMinijuego,
                m_stack,

                [this, idActividad, idMinijuego](
                    const ResultadoMinijuego& resultado)
                {
                    std::cout
                        << "[Minijuego] "
                        << resultado.id
                        << " | Puntuacion: "
                        << resultado.puntuacion
                        << '\n';

                    // Cancelar no consume la actividad.
                    if (resultado.estado ==
                        EstadoMinijuego::Cancelado)
                    {
                        return;
                    }

                    // ----------------------------------------------------
                    // Minijuego fallido: estudio ineficiente.
                    // ----------------------------------------------------

                    if (resultado.estado == EstadoMinijuego::Fallido)
                    {
                        const bool esEstudio =
                            idActividad == "estudiar_casa" ||
                            idActividad == "estudiar_biblio";

                        if (esEstudio)
                        {
                            // Registrar el intento sin aplicar recompensas.
                            const ResultadoActividad intento =
                                partida_.actividades.ejecutarSinRecompensa(
                                    idActividad,
                                    partida_.estadisticas,
                                    partida_.tiempo
                                );

                            if (!intento.hecha())
                            {
                                mostrarMensaje(
                                    "No se pudo registrar la actividad.\n\n"
                                    "(Presiona ENTER)"
                                );
                                return;
                            }

                            std::string mensaje =
                                "== ESTUDIO INEFICIENTE ==\n\n"
                                "Puntuacion obtenida: " +
                                std::to_string(resultado.puntuacion) +
                                "/100\n\n"
                                "No lograste concentrarte lo suficiente.\n"
                                "Conocimiento adquirido: 0\n"
                                "Perdiste un bloque de tiempo.\n";

                            // Mantener las reglas generales del calendario
                            // cuando el bloque gastado termina el dia.
                            procesarEventoTiempo(intento.evento, &mensaje);

                            mensaje += "\n(Presiona ENTER)";

                            mostrarMensaje(mensaje);

                            std::cout
                                << "[Minijuego] Estudio ineficiente: "
                                << resultado.id
                                << " | Puntuacion: "
                                << resultado.puntuacion
                                << " | Sin recompensas"
                                << '\n';
                        }
                        else if (idActividad == "lavar_platos" || idActividad == "ejercicio")
                        {
                            // Registrar el intento fallido sin aplicar efectos.
                            const ResultadoActividad intento =
                                partida_.actividades.ejecutarSinRecompensa(
                                    idActividad,
                                    partida_.estadisticas,
                                    partida_.tiempo
                                );

                            if (intento.hecha())
                            {
                                const std::string titulo =
                                    (idActividad == "ejercicio")
                                        ? "== EJERCICIO INSUFICIENTE ==\n\n"
                                        : "== PLATOS SIN TERMINAR ==\n\n";

                                std::string mensaje = titulo;

                                mensaje += "Puntuacion: ";
                                mensaje += std::to_string(resultado.puntuacion);
                                mensaje += "/100\n\n";
                                mensaje += "El intento cuenta para el limite diario,\n";
                                mensaje += "pero no se aplicaron efectos.\n\n";
                                mensaje += "(Presiona ENTER)";

                                mostrarMensaje(mensaje);
                            }
                            else
                            {
                                mostrarMensaje(
                                    "No se pudo registrar el intento.\n\n"
                                    "(Presiona ENTER)"
                                );
                            }
                        }
                        else if (idActividad == "computadora" && (idMinijuego == "pc_prueba_1" || idMinijuego == "pc_prueba_2" || idMinijuego == "pc_prueba_3") && resultado.estado == EstadoMinijuego::Fallido)
                        {
                            const ResultadoActividad intento =
                                partida_.actividades.ejecutarSinRecompensa(
                                    idActividad,
                                    partida_.estadisticas,
                                    partida_.tiempo
                                );

                            if (intento.hecha())
                            {
                                std::string extra;
                                procesarEventoTiempo(intento.evento, &extra);

                                mostrarMensaje(
                                    std::string(idMinijuego == "pc_prueba_1" ?
                                                "Derrota en Pong.\n\n" :
                                                idMinijuego == "pc_prueba_2" ?
                                                "Derrota en Duck Hunt.\n\n" :
                                                "Derrota en 2048.\n\n") +
                                    "El intento cuenta, sin beneficios.\n" + extra +
                                    "\n(Presiona ENTER)"
                                );
                            }
                            else
                            {
                                mostrarMensaje(
                                    "No se pudo registrar el intento.\n\n"
                                    "(Presiona ENTER)"
                                );
                            }
                        }
                        else
                        {
                            // Otros minijuegos conservan su comportamiento.
                            mostrarMensaje(
                                "Minijuego no completado.\n\n"
                                "(Presiona ENTER)"
                            );
                        }

                        return;
                    }

                    // Completar aplica los efectos normales
                    // de la actividad correspondiente.
                    aplicandoResultadoMinijuego_ = true;

                    usarActividad(idActividad);

                    aplicandoResultadoMinijuego_ = false;
                }
            );

            if (!minijuego)
            {
                mostrarMensaje(
                    "No se pudo crear el minijuego.\n\n"
                    "(Presiona ENTER)"
                );
                return;
            }

            // Sincronizar el modo admin antes de abrir el minijuego para que
            // puedeCancelarConEscape() refleje el estado actual de admin_.
            Minijuego::establecerAdmin(admin_.activo());

            std::cout
                << "[Minijuego] Iniciando: "
                << idMinijuego
                << " | admin=" << admin_.activo() << '\n';

            m_stack->pushState(std::move(minijuego));

            return;
        }

        // Si la actividad no esta disponible,
        // dejamos continuar al sistema original.
        // Asi conserva sus mensajes de error.
    }

    // --------------------------------------------------------
    // Fin de la integracion S2-8.
    // --------------------------------------------------------

    // --- LECTURA DEL MANUAL DEL ESTUDIANTE (Inicia la Pág. 1, continúa en handleEvent) ---
    if (idActividad == "leer_manual")
    {
        paginaManual_ = 1;
        mostrarMensaje(
            "== MANUAL DEL ESTUDIANTE (1/4) ==\n\n"
            "• Asiste siempre a clases en la mañana (evita faltar).\n"
            "• Los viernes de las semanas 3, 5 y 8 son los exámenes parciales.\n"
            "• Biblioteca y Cafetería: Dan mejores beneficios de conocimiento y\n"
            "  bienestar, aunque sacrificas un poco más de energía o dinero.\n\n"
            "(Presiona ENTER para ver la página 2)"
        );
        return;
    }

    // --- VALIDACIÓN DE CURSO TERMINADO ---
    if (idActividad == "asistir_clase" && escena_)
    {
        std::string idEscena = escena_->id();
        int semanaActual = partida_.tiempo.semana();
        bool cursoTerminado = false;
        std::string nombreMateria = "";

        // Cálculo termina después de la semana 3
        if (idEscena == "salon_calculo" && semanaActual > 3)
        {
            cursoTerminado = true;
            nombreMateria = "Cálculo";
        }
        // Física termina después de la semana 5
        else if (idEscena == "salon_fisica" && semanaActual > 5)
        {
            cursoTerminado = true;
            nombreMateria = "Física";
        }
        // Programación termina después de la semana 8
        else if (idEscena == "laboratorio" && semanaActual > 8)
        {
            cursoTerminado = true;
            nombreMateria = "Programación";
        }

        if (cursoTerminado)
        {
            mostrarMensaje(
                "== CURSO TERMINADO ==\n\n"
                "El periodo de clases de " + nombreMateria + " ya concluyó.\n"
                "Este curso ha finalizado.\n\n"
                "(Presiona ENTER)"
            );
            return;
        }
    }

    // --- S2-6: EXAMEN ---
    // La nota se calcula ANTES de aplicar los efectos de la actividad (que gastan
    // energia y suben el estres): asi el examen no se castiga a si mismo.
    const Materia materiaExamen = partida_.materiaActiva();
    std::optional<ResultadoExamen> examen;
    if (idActividad == "presentar_examen")
    {
        if (partida_.notas.tieneNota(materiaExamen))
        {
            mostrarMensaje(
                "== EXAMEN ==\n\n"
                "Este examen ya no se puede presentar.\n\n"
                "(Presiona ENTER)"
            );
            return;
        }
        examen = partida_.notas.calcular(partida_.estadisticas, materiaExamen);
    }

    const ResultadoActividad r = partida_.actividades.ejecutar(
        idActividad,
        partida_.estadisticas,
        partida_.tiempo,
        partida_.materiaActiva()
    );

    if (!r.hecha())
    {
        std::string mensajeError = GestorActividades::mensaje(r.estado);

        if (idActividad == "comer_casa" && r.estado == EstadoActividad::LimiteAlcanzado)
        {
            mensajeError = "Ya comiste en casa el máximo de veces por hoy (2/2).";
        }
        // Mensaje personalizado si intenta asistir a clase fuera de la mañana
        else if (idActividad == "asistir_clase" && partida_.tiempo.bloque() != Bloque::Manana)
        {
            mensajeError = "Solo puedes asistir a clases en la mañana.";
        }

        std::cout << "[Actividad] " << mensajeError << '\n';

        mostrarMensaje(
            std::string("[ Aviso ]\n\n") +
            mensajeError +
            "\n\n(Presiona ENTER)"
        );
        return;
    }

    // S2-5: orden del apartamento y discoteca del viernes
    finDeSemana_.registrarActividad(idActividad);

    // S3-5: contadores del resumen del semestre
    if (idActividad == "discoteca")
        historial_.registrarFiesta();
    if (idActividad == "lavar_platos")
        historial_.registrarPlatos();

    // S2-6: se guarda la nota del examen (ya se hizo la actividad)
    if (examen.has_value())
    {
        partida_.notas.registrar(*examen);
        std::cout << "[Examen] " << Estadisticas::nombre(materiaExamen)
                  << ": nota " << examen->nota << "/" << Notas::NOTA_MAXIMA
                  << " (conocimiento " << std::lround(examen->conocimiento)
                  << ", estado " << std::lround(examen->estado)
                  << ", azar " << std::lround(examen->azar) << ")\n";
    }

    const DatosActividad* actividad = partida_.actividades.buscar(idActividad);
    const std::string nombre = (actividad != nullptr) ? actividad->nombre : idActividad;

    // Armar la tarjeta no bloqueante sobre el personaje.
    std::vector<AvisoEstadisticas::Linea> lineasAviso;
    for (int i = 0; i < static_cast<int>(Stat::Cantidad); ++i)
    {
        if (r.cambios[i] != 0.f)
        {
            const Stat st = static_cast<Stat>(i);
            const float delta = r.cambios[i];
            lineasAviso.push_back(AvisoEstadisticas::Linea{
                nombreVisible(st),
                conSigno(delta),
                delta > 0.f,
                esCambioBueno(st, delta),
                true
            });
        }
    }

    if (r.cambioConocimiento != 0.f)
    {
        lineasAviso.push_back(AvisoEstadisticas::Linea{
            "Conocimiento",
            conSigno(r.cambioConocimiento),
            r.cambioConocimiento > 0.f,
            r.cambioConocimiento > 0.f,
            true
        });
    }

    const bool fueAClase = (idActividad == "asistir_clase");
    if (fueAClase)
    {
        const Materia materia = partida_.materiaActiva();
        asistencia_.registrarAsistencia(materia);
        lineasAviso.push_back(AvisoEstadisticas::Linea{
            "Asistencias",
            std::to_string(asistencia_.asistencias(materia)),
            true,
            true,
            false
        });
    }

    // --- S2-4: noches sin dormir ---
    if (idActividad == "dormir")   // ADAPTAR: id real de la actividad de dormir
        colapso_.marcarSueno();

    std::string avisoExtraModal;
    if (r.evento == EventoTiempo::NuevoDia || r.evento == EventoTiempo::FinDeSemana)
    {
        finDeSemana_.cerrarDia();   // S2-5
        const ResultadoAmanecer noche = colapso_.alAmanecer(estadisticas_);
        if (!noche.durmio)
            avisoExtraModal = noche.mensaje;
    }

    // Registro en consola (útil para depurar).
    std::cout << "[Actividad] " << idActividad << ':' << std::showpos;
    for (int i = 0; i < static_cast<int>(Stat::Cantidad); ++i)
    {
        if (r.cambios[i] != 0.f)
            std::cout << ' ' << Estadisticas::nombre(static_cast<Stat>(i))
                      << ' ' << r.cambios[i];
    }
    if (r.cambioConocimiento != 0.f)
        std::cout << " Conocimiento " << r.cambioConocimiento;
    std::cout << std::noshowpos << " | "
              << Tiempo::nombre(partida_.tiempo.dia()) << ' '
              << Tiempo::nombre(partida_.tiempo.bloque())
              << " (semana " << partida_.tiempo.semana() << ")\n";

    if (r.evento == EventoTiempo::NuevoDia)
        std::cout << "[Tiempo] Nuevo dia.\n";

    const bool hayAnimacionActividad =
        (idActividad == "comer_casa" || idActividad == "comer_cafeteria" ||
         fueAClase || idActividad == "dormir" || idActividad == "siesta" ||
         idActividad == "discoteca" || idActividad == "ducharse" ||
         idActividad == "ping_pong" || examen.has_value());

    // Solo fijar si hay un cambio de día/fin de semana o estudio en biblioteca;
    // las actividades normales (como comer) usan el temporizador automático.
    bool fijarAviso = (r.evento == EventoTiempo::NuevoDia ||
                       r.evento == EventoTiempo::FinDeSemana ||
                       idActividad == "estudiar_biblio");

    if (!fijarAviso && escena_ && escena_->id() != mapa_.raiz())
    {
        fijarAviso = !partida_.fases.permitidaEn(
            escena_->id(), partida_.tiempo.bloque(), partida_.tiempo.dia());
    }

    const bool aplazarStatsPorAnimacion =
        hayAnimacionActividad && avisoExtraModal.empty();

    if (aplazarStatsPorAnimacion)
    {
        // Primero se ve la animación; al volver a EstadoExploracion se muestra la tarjeta.
        nombreAvisoPendiente_ = nombre;
        lineasAvisoPendientes_ = std::move(lineasAviso);
        fijarAvisoPendiente_ = fijarAviso;
        esperandoFinAnimacionStats_ = true;
    }
    else
    {
        avisoStats_.mostrar(nombre, std::move(lineasAviso), fijarAviso);
    }

    const bool aplazarAnimaciones = !avisoExtraModal.empty();

    if (!avisoExtraModal.empty())
    {
        mostrarMensaje("== " + nombre + " ==\n\n" + avisoExtraModal + "\n\n(Presiona ENTER)");
    }

    // S3-4: animaciones. Se apilan encima y, al terminar, se ve lo que haya
    // debajo.
    const sf::Texture* hojaPersonaje = recursos_.obtenerTextura("personaje");

    if (idActividad == "comer_casa" || idActividad == "comer_cafeteria")
    {
        const bool enCafetin = (idActividad == "comer_cafeteria") ||
                               (escena_ && escena_->id() == "cafeteria");
        const std::string prefijo = enCafetin ? "comer_cafetin" : "comer_casa";
        const std::string lugar   = enCafetin ? "en el cafetín" : "en casa";

        encolarOEjecutarAnimacion([this, hojaPersonaje, enCafetin, prefijo, lugar]()
        {
            if (!enCafetin)
                recursos_.reproducirSonido("comer_casa");   // S3-7
            else
                recursos_.reproducirSonido("cafeteria");
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Comer, lugar,
                cargarImagenesAnimacion(recursos_, prefijo)));
        }, aplazarAnimaciones);
    }

    if (fueAClase)
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            recursos_.reproducirSonido("campana");   // S3-7
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Clase,
                Estadisticas::nombre(partida_.materiaActiva()),
                cargarImagenesAnimacion(recursos_, "clase")));
        }, aplazarAnimaciones);
    }

    if (idActividad == "dormir")
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            recursos_.reproducirSonido("bostezo");   // S3-7
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Dormir, "",
                cargarImagenesAnimacion(recursos_, "dormir")));
        }, aplazarAnimaciones);
    }

    // La siesta usa solo la imagen de luz de dia (dormir_2).
    if (idActividad == "siesta")
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            recursos_.reproducirSonido("bostezo");   // S3-7
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Siesta, "",
                cargarImagenesAnimacion(recursos_, "dormir", 2)));
        }, aplazarAnimaciones);
    }

    if (idActividad == "discoteca")
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Discoteca, "",
                cargarImagenesAnimacion(recursos_, "disco")));
        }, aplazarAnimaciones);
    }

    if (idActividad == "ducharse")
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            recursos_.reproducirSonido("ducha");   // S3-7
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Duchar, "",
                cargarImagenesAnimacion(recursos_, "duchar")));
        }, aplazarAnimaciones);
    }

    if (idActividad == "ping_pong")
    {
        encolarOEjecutarAnimacion([this, hojaPersonaje]()
        {
            recursos_.reproducirSonido("ping_pong");
            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::PingPong, "",
                cargarImagenesAnimacion(recursos_, "pingpong")));
        }, aplazarAnimaciones);
    }

    // S2-6: animación del examen con la nota integrada (sin pantalla extra ni modal previo).
    if (examen.has_value())
    {
        const ResultadoExamen resExamen = *examen;
        encolarOEjecutarAnimacion([this, hojaPersonaje, materiaExamen, resExamen]()
        {
            recursos_.reproducirSonido("examen");   // S3-7: se corta al terminar la animacion
            const std::string textoNota =
                "Nota: " + std::to_string(resExamen.nota) + " / " + std::to_string(Notas::NOTA_MAXIMA) +
                (resExamen.aprobado ? "  APROBADO" : "  REPROBADO");
            const sf::Color colorNota = resExamen.aprobado ? sf::Color(90, 220, 130)
                                                         : sf::Color(235, 90, 90);

            m_stack->pushState(std::make_unique<AnimacionState>(
                m_stack, fuente(), hojaPersonaje, TipoAnimacion::Examen,
                Estadisticas::nombre(materiaExamen),
                cargarImagenesAnimacion(recursos_, "examen"),
                textoNota, colorNota,
                // S3-7: suena al terminar la animacion, cuando se ve la nota.
                [this, aprobado = resExamen.aprobado]()
                {
                    recursos_.reproducirSonido(aprobado ? "wow" : "examen_reprobado");
                }));
        }, aplazarAnimaciones);
    }
}

void EstadoExploracion::mostrarMensaje(const std::string& texto)
{
    textoMensaje_.setString(textoUtf8(texto));

    const sf::FloatRect limites = textoMensaje_.getLocalBounds();
    const sf::Vector2f posTexto = posicionRect(limites);
    const sf::Vector2f tamTexto = tamanoRect(limites);

    const sf::Vector2f tamCaja(
        tamTexto.x + 2.f * RELLENO_CAJA,
        tamTexto.y + 2.f * RELLENO_CAJA
    );

    // Siempre en el centro de la pantalla.
    const sf::Vector2f centro(ANCHO_VISTA / 2.f, ALTO_VISTA / 2.f);

    fondoMensaje_.setSize(tamCaja);
    fondoMensaje_.setOrigin(sf::Vector2f(tamCaja.x / 2.f, tamCaja.y / 2.f));
    fondoMensaje_.setPosition(centro);

    textoMensaje_.setOrigin(sf::Vector2f(
        posTexto.x + tamTexto.x / 2.f,
        posTexto.y + tamTexto.y / 2.f
    ));
    textoMensaje_.setPosition(centro);

    alfaMensaje_ = 0.f;
    mostrandoMensaje_ = true;
}

void EstadoExploracion::revisarEventosTiempo()
{
    // Si hay una caja abierta o un cierre ya programado, se espera.
    if (mostrandoMensaje_ || destinoBusPendiente_.has_value() || destinoBusAlCerrar_.has_value())
        return;

    // --- GUÍA DEL ESTUDIANTE (Al iniciar la partida) ---
    if (!guiaInicialMostrada_ && tiempo_.semana() == 1 && tiempo_.dia() == Dia::Lunes && tiempo_.bloque() == Bloque::Manana)
    {
        guiaInicialMostrada_ = true;
        mostrarMensaje(
            "== GUÍA DEL ESTUDIANTE ==\n\n"
            "• Ve a clases siempre en la mañana (evita faltar).\n"
            "• Los viernes de las semanas 3, 5 y 8 son los exámenes parciales.\n"
            "• Revisa el Manual en el apartamento para ver los límites de cada actividad.\n"
            "• Cuida tu energía y tu estrés durmiendo o descansando.\n\n"
            "(Presiona ENTER para comenzar)"
        );
        return;
    }

    // --- 0. FIN DE SEMANA (Debe ir PRIMERO para que no salten avisos de clases/exámenes en el descanso) ---
    if (tiempo_.enFinDeSemana())
    {
        const int semanaQueTermina = tiempo_.semana();

        tiempo_.terminarFinDeSemana();
        partida_.actividades.reiniciarContadores();
        const float mesada = GestorActividades::aplicarMesada(estadisticas_);

        // S2-5: sorteo ponderado. Va DESPUES de terminarFinDeSemana(): asi la semana
        // y partida_.materiaActiva() ya son las de la semana que empieza, y estudiar
        // el fin de semana cuenta para la materia nueva si hubo cambio de fase.
        ResultadoFinDeSemana fin = finDeSemana_.resolver(
            estadisticas_, tiempo_.semana(), partida_.materiaActiva());

        // Datos extra para la pantalla del fin de semana.
        fin.mesada      = mesada;
        fin.semanaNueva = tiempo_.semana();

        // S3-5: una rumba cuenta como fiesta y el aseo como platos lavados.
        if (fin.tipo == TipoFinDeSemana::Rumba)
            historial_.registrarFiesta();
        else if (fin.tipo == TipoFinDeSemana::Aseo)
            historial_.registrarPlatos();

        std::cout << "[Tiempo] Fin de semana (" << fin.nombre << "): empieza la semana "
                  << tiempo_.semana() << " (termino la " << semanaQueTermina << ").\n";

        // S3-7: sonido del fin de semana (la rumba usa la musica de discoteca, en Juego).
        if (fin.tipo == TipoFinDeSemana::Aseo)
            recursos_.reproducirSonido("fin_aseo");
        else if (fin.tipo == TipoFinDeSemana::Estudio)
            recursos_.reproducirSonido("fin_estudio");

        const char* prefijo = "fin_aseo";
        if (fin.tipo == TipoFinDeSemana::Rumba)
            prefijo = "fin_rumba";
        else if (fin.tipo == TipoFinDeSemana::Estudio)
            prefijo = "fin_estudio";

        // Pantalla propia: se apila encima y, al pulsar ENTER, vuelve la exploracion.
        m_stack->pushState(std::make_unique<FinDeSemanaState>(
            m_stack, recursos_, fin,
            cargarImagenesAnimacion(recursos_, prefijo)));
        return;
    }

    if (tiempo_.semestreTerminado() && !finSemestreMostrado_)
    {
        finSemestreMostrado_ = true;

        std::cout << "[Tiempo] Fin del semestre.\n";

        // S3-5: notas, estadisticas y el final que le toco.
        abrirResumenSemestre();
        return;
    }

    // Detector de cambio de bloque: resetea las banderas solo cuando entramos a un nuevo bloque/mañana
    const Bloque bloqueActual = tiempo_.bloque();

    if (bloqueActual != bloqueAnterior_)
    {
        if (bloqueActual == Bloque::Manana)
        {
            avisoExamenMostradoHoy = false;
            avisoOlvidoExamenMostradoHoy = false;
            faltaClaseVerificadaHoy = false;
        }
        bloqueAnterior_ = bloqueActual;
    }

    // --- 1. AVISO DE EXAMEN POR LA MAÑANA ---
    std::optional<Materia> examenMat = tiempo_.examenHoy();
    if (examenMat.has_value() && tiempo_.bloque() == Bloque::Manana && !avisoExamenMostradoHoy)
    {
        avisoExamenMostradoHoy = true;
        std::string nombreMat = "";
        if (examenMat.value() == Materia::Calculo) nombreMat = "Cálculo";
        else if (examenMat.value() == Materia::Fisica) nombreMat = "Física";
        else if (examenMat.value() == Materia::Programacion) nombreMat = "Programación";

        mostrarMensaje(
            "== ¡DÍA DE EXAMEN! ==\n\n"
            "Hoy tienes el parcial de " + nombreMat + ".\n"
            "Dirígete al salón correspondiente.\n\n"
            "(Presiona ENTER)"
        );
        return;
    }

    // --- 2. AVISO DE EXAMEN OLVIDADO (Si pasa a la tarde/noche del viernes sin hacerlo) ---
    if (examenMat.has_value() && tiempo_.bloque() != Bloque::Manana && !avisoOlvidoExamenMostradoHoy)
    {
        if (partida_.actividades.usosHoy("presentar_examen") == 0)
        {
            avisoOlvidoExamenMostradoHoy = true;
            partida_.notas.registrarNoPresento(examenMat.value());   // S2-6: nota 0
            mostrarMensaje(
                "== EXAMEN NO PRESENTADO ==\n\n"
                "Se pasó el horario del parcial.\n"
                "¡Se te olvidó el examen o no fuiste a tiempo!\n"
                "Tu nota en este examen es 0 / " + std::to_string(Notas::NOTA_MAXIMA) + ".\n\n"
                "(Presiona ENTER)"
            );
            return;
        }
    }

    // --- 3. AVISO DE "FALTASTE A CLASE" AL PASAR A LA TARDE ---
    if (tiempo_.bloque() == Bloque::Tarde && !faltaClaseVerificadaHoy)
    {
        faltaClaseVerificadaHoy = true;

        if (partida_.actividades.usosHoy("asistir_clase") == 0 && !examenMat.has_value())
        {
            const Materia materiaFalta = partida_.materiaActiva();
            asistencia_.registrarFalta(materiaFalta);   // S2-3

            mostrarMensaje(
                std::string("== AVISO ==\n\n"
                "Pasó la mañana y no fuiste a la universidad.\n"
                "¡Faltaste a clase!\n") +
                "Faltas en la materia: " +
                std::to_string(asistencia_.faltas(materiaFalta)) + "\n\n"
                "(Presiona ENTER)"
            );
            return;
        }
    }

    // Si la escena actual cerró por la hora
    if (escena_ && escena_->id() != mapa_.raiz())
    {
        const std::string idActual = escena_->id();

        if (!partida_.fases.permitidaEn(idActual, tiempo_.bloque(), tiempo_.dia()))
        {
            const DatosEscena* datos = mapa_.datos(idActual);
            const std::string nombre = (datos != nullptr) ? datos->nombre : idActual;

            std::cout << "[Tiempo] " << nombre << " cerro: esperando para avisar y volver en bus.\n";

            destinoBusPendiente_ = mapa_.raiz();
            if (avisoStats_.visible())
            {
                avisoStats_.fijar(true);
                esperaCierreEscena_ = ESPERA_CIERRE_ESCENA;
            }
            else
            {
                esperaCierreEscena_ = 0.f;
            }
        }
    }
}

// ---------------------------------------------------------------
// Menú de destinos
// ---------------------------------------------------------------

// S3-5: lo que pasa despues del examen final. Se juntan las notas y los
// contadores, se elige el final con las reglas de data/finales.txt y se abren
// las pantallas de resumen. Su ultimo boton no cambia la pila aqui: pide a
// Juego (por Partida::peticion) volver al menu, porque eso destruye este estado.
void EstadoExploracion::abrirResumenSemestre()
{
    DatosPartida datos;
    datos.asistencias     = asistencia_.totalAsistencias();
    datos.faltas          = asistencia_.totalFaltas();
    datos.fiestas         = historial_.fiestas();
    datos.platos          = historial_.platos();
    datos.nochesSinDormir = colapso_.nochesSinDormirTotal();

    const ResumenSemestre resumen = finales_.resumir(partida_.notas, estadisticas_, datos);

    std::cout << "[Final] " << resumen.idFinal << '\n';

    // Imagen del final (la ruta sale de data/finales.txt). Si no existe, la
    // pantalla dibuja un recuadro provisional.
    const sf::Texture* imagen = nullptr;
    if (!resumen.imagenFinal.empty())
    {
        const std::string clave = "final_" + resumen.idFinal;
        if (recursos_.obtenerTextura(clave) == nullptr &&
            std::filesystem::exists(resumen.imagenFinal))
        {
            recursos_.cargarTextura(clave, resumen.imagenFinal);
        }
        imagen = recursos_.obtenerTextura(clave);
    }

    m_stack->pushState(std::make_unique<ResumenState>(
        m_stack, fuente(), resumen, imagen,
        [this, resumen]()
        {
            // S3-10: antes de volver al menu se pide el nombre para el ranking.
            auto volver = [this]() { partida_.peticion = Partida::Peticion::VolverAlMenu; };

            m_stack->pushState(std::make_unique<PedirNombreState>(
                m_stack, fuente(), resumen.nombreFinal, resumen.promedio,
                [this, resumen, volver](const std::string& nombre)
                {
                    const int posicion = Ranking::agregar(Ranking::desdeResumen(nombre, resumen));
                    m_stack->pushState(std::make_unique<RankingState>(
                        m_stack, fuente(), posicion, volver));
                },
                volver));
        }));
}

void EstadoExploracion::abrirMenuDestinos()
{
    if (!escena_)
        return;

    const std::string idActual = escena_->id();

    // Horarios: lo que está cerrado ahora aparece bloqueado en el menú,
    // sin ocultar escenas de animación (p. ej. discoteca) ni bloquear al padre.
    std::vector<Destino> visibles;

    for (Destino d : mapa_.destinos(idActual, partida_.faseSemestre()))
    {
        const bool abierto = partida_.fases.escenaPermitida(d.id);

        if (!d.esPadre && !abierto)
            d.bloqueado = true;

        visibles.push_back(d);
    }

    auto alElegir = [this, idActual](const std::string& idDestino)
    {
        switch (mapa_.puedeIr(idActual, idDestino, partida_.faseSemestre()))
        {
        case ResultadoCambio::Ok:
            recursos_.reproducirSonido("puerta_cerrar");   // S3-7
            // S3-4: animación de viaje en autobús entre el apartamento y la universidad
            if ((idActual == "apartamento" && idDestino == "universidad") ||
                (idActual == "universidad" && idDestino == "apartamento"))
            {
                iniciarBus(idDestino);
            }
            else
            {
                cambiarEscena(idDestino);
            }
            break;

        case ResultadoCambio::Animacion:
            // El id de la escena de animación coincide con el de su actividad
            // (p. ej. "discoteca"): se hace como cualquier otra actividad.
            usarActividad(idDestino);
            break;

        case ResultadoCambio::Bloqueada:
        case ResultadoCambio::NoExiste:
            break;
        }
    };

    m_stack->pushState(std::make_unique<MenuDestinos>(
        m_stack,
        fuente(),
        std::move(visibles),
        alElegir
    ));
}

// Herramienta de zonas (F3): qué puerta o actividad hay bajo un punto.
Interactuable* EstadoExploracion::zonaEn(const sf::Vector2f& punto)
{
    if (!escena_)
        return nullptr;

    // Los objetos se dibujan encima de la puerta, así que se prueban primero.
    for (auto it = objetos_.rbegin(); it != objetos_.rend(); ++it)
    {
        if ((*it)->area().contains(punto))
            return it->get();
    }

    Puerta* puerta = escena_->puerta();

    if (puerta != nullptr && puerta->area().contains(punto))
        return puerta;

    return nullptr;
}

// Imprime la línea de la zona lista para pegarla en data/escenas.txt o
// data/objetos.txt (reemplazando la línea que ya existe de esa zona).
void EstadoExploracion::imprimirZona(const Interactuable& zona)
{
    if (!escena_)
        return;

    const sf::Vector2f p = posicionRect(zona.area());
    const sf::Vector2f t = tamanoRect(zona.area());

    if (const auto* objeto = dynamic_cast<const ObjetoActividad*>(&zona))
    {
        if (objeto->idActividad() == "presentar_examen")
        {
            std::cout << "[zonas] presentar_examen se coloca desde el codigo; "
                         "no va en objetos.txt.\n";
            return;
        }

        std::cout << "objeto | " << escena_->id() << " | "
                  << objeto->idActividad() << " | "
                  << entero(p.x) << " | " << entero(p.y) << " | "
                  << entero(t.x) << " | " << entero(t.y) << std::endl;
    }
    else
    {
        std::cout << "rect_salida|" << escena_->id() << '|'
                  << entero(p.x) << '|' << entero(p.y) << '|'
                  << entero(t.x) << '|' << entero(t.y) << std::endl;
    }
}

void EstadoExploracion::imprimirTodasLasZonas()
{
    if (!escena_)
        return;

    std::cout << "---- zonas de '" << escena_->id()
              << "' (reemplazan las lineas actuales) ----\n";

    if (Puerta* puerta = escena_->puerta())
        imprimirZona(*puerta);

    for (const std::unique_ptr<ObjetoActividad>& objeto : objetos_)
        imprimirZona(*objeto);

    for (const std::unique_ptr<Mueble>& mueble : muebles_)
        imprimirMueble(*mueble);

    std::cout << "----\n";
}

// ---------------------------------------------------------------
// Eventos, actualización y dibujo
// ---------------------------------------------------------------
// Crea los muebles de la escena y registra la base de cada uno como colisión.
void EstadoExploracion::crearMuebles(const std::string& idEscena)
{
    muebleActivo_ = nullptr;
    muebleAjustandoBase_ = false;
    muebles_.clear();

    if (!escena_)
        return;

    for (const DatosMueble& d : datosMuebles_)
    {
        if (d.escena != idEscena)
            continue;

        const std::string clave = "mueble_" + d.sprite;

        if (recursos_.obtenerTextura(clave) == nullptr)
            recursos_.cargarTextura(clave, "assets/sprites/" + d.sprite + ".png");

        const sf::Texture* textura = recursos_.obtenerTextura(clave);

        if (textura == nullptr)
            continue;   // cargarTextura ya avisó en la consola

        // Si el valor es mayor que 3 se toma como ancho en píxeles del juego.
        float escala = d.escala;
        if (escala > 3.f)
            escala = escala / static_cast<float>(textura->getSize().x);

        auto mueble = std::make_unique<Mueble>(
            *textura, d.sprite, d.x, d.y, escala, d.baseAlto);

        muebles_.push_back(std::move(mueble));
    }
}

// Mueble bajo un punto (si hay varios, el que se dibuja más adelante).
Mueble* EstadoExploracion::muebleEn(const sf::Vector2f& punto)
{
    Mueble* mejor = nullptr;

    for (const std::unique_ptr<Mueble>& m : muebles_)
    {
        if (m->area().contains(punto) &&
            (mejor == nullptr || m->yPies() > mejor->yPies()))
        {
            mejor = m.get();
        }
    }

    return mejor;
}

// Línea lista para pegar en data/muebles.txt (reemplaza la de ese mueble).
void EstadoExploracion::imprimirMueble(const Mueble& mueble)
{
    if (!escena_)
        return;

    const sf::Vector2f p = posicionRect(mueble.area());

    std::cout << "mueble | " << escena_->id() << " | " << mueble.nombre()
              << " | " << entero(p.x) << " | " << entero(p.y)
              << " | " << entero(tamanoRect(mueble.area()).x)
              << " | " << entero(mueble.baseAlto()) << std::endl;
}

void EstadoExploracion::handleEvent(const sf::Event& event)
{
    // Con una caja abierta solo se escucha ENTER o E para cerrarla o avanzar página.
    if (mostrandoMensaje_)
    {
        const auto* tecla = event.getIf<sf::Event::KeyPressed>();

        if (tecla != nullptr &&
            (tecla->code == sf::Keyboard::Key::Enter ||
             tecla->code == sf::Keyboard::Key::E))
        {
            // --- NAVEGACIÓN CONTINUA DEL MANUAL ---
            if (paginaManual_ > 0)
            {
                paginaManual_++;
                if (paginaManual_ == 2)
                {
                    mostrarMensaje(
                        "== MANUAL DEL ESTUDIANTE (2/4) ==\n\n"
                        "• Ocio y Fiestas:\n"
                        "  Los viernes por la noche y madrugada hay discoteca.\n"
                        "  Puedes ir para mejorar tu dopamina y bajar el estrés,\n"
                        "  pero ten en cuenta que gastas bastante dinero.\n\n"
                        "(Presiona ENTER para ver la página 3)"
                    );
                }
                else if (paginaManual_ == 3)
                {
                    mostrarMensaje(
                        "== MANUAL DEL ESTUDIANTE (3/4) ==\n\n"
                        "• Actividades con Límite Diario (Acciones rápidas - No gastan bloque):\n"
                        "  - Comer en casa (máx. 2/día) | Ducharse (máx. 2/día)\n"
                        "  - Lavar platos (máx. 1/día)   | Hacer ejercicio (máx. 1/día)\n"
                        "  - Siesta (máx. 1/día)        | Comer en cafetería (máx. 2/día)\n\n"
                        "(Presiona ENTER para ver la página 4)"
                    );
                }
                else if (paginaManual_ == 4)
                {
                    mostrarMensaje(
                        "== MANUAL DEL ESTUDIANTE (4/4) ==\n\n"
                        "• Actividades que Avanzan el Bloque de Tiempo:\n"
                        "  - Estudiar en casa (máx. 3/día)\n"
                        "  - Estudiar en biblioteca (máx. 2/día)\n"
                        "  - Usar la computadora (máx. 2/día)\n"
                        "  - Dormir (noche/madrugada) y Asistir a clases (mañana)\n\n"
                        "(Presiona ENTER para cerrar el manual)"
                    );
                }
                else
                {
                    paginaManual_ = 0;
                    mostrandoMensaje_ = false;
                    if (avisoStats_.estaFijado())
                        avisoStats_.limpiar();
                    consumirAnimacionesPendientes();
                    if (destinoBusAlCerrar_.has_value())
                    {
                        const std::string destino = *destinoBusAlCerrar_;
                        destinoBusAlCerrar_.reset();
                        iniciarBus(destino);
                    }
                }
            }
            else
            {
                mostrandoMensaje_ = false;
                if (avisoStats_.estaFijado())
                    avisoStats_.limpiar();
                consumirAnimacionesPendientes();
                if (destinoBusAlCerrar_.has_value())
                {
                    const std::string destino = *destinoBusAlCerrar_;
                    destinoBusAlCerrar_.reset();
                    iniciarBus(destino);
                }
            }
        }
        return;
    }

    // Los mensajes de la historia conservan prioridad sobre el acceso.
    if (admin_.procesar(event))
    {
        if (!admin_.activo() || admin_.modal())
            cerrarEditores();
        return;
    }

    // Clic: botón del HUD y herramientas de F3 (colisiones, zonas y muebles) / F4 (resaltes y E).
    if (const auto* raton = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (ventana_ == nullptr)
            return;

        const sf::Vector2f p = ventana_->mapPixelToCoords(raton->position);

        const bool shift =
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift);

        const bool ctrl =
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LControl) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RControl);

        if (verResaltes_ && escena_)
        {
            resalteActivo_ = -1;
            resalteRedimensionando_ = false;
            resalteMoviendoE_ = false;

            // Shift + clic izquierdo: mueve SOLO la E (nunca el cuadro amarillo).
            if (shift && raton->button == sf::Mouse::Button::Left)
            {
                int candidatoCercano = -1;
                float mejorDist = 48.f;

                for (int i = static_cast<int>(resaltes_.size()) - 1; i >= 0; --i)
                {
                    if (resaltes_[i].escena != escena_->id())
                        continue;

                    if (static_cast<std::size_t>(i) >= offsetsEF4_.size())
                        offsetsEF4_.resize(resaltes_.size(), sf::Vector2f(16.f, -14.f));

                    const sf::Vector2f posArea = posicionRect(resaltes_[i].area);
                    const sf::Vector2f posE = posArea + offsetsEF4_[i];
                    const sf::FloatRect cajaE = crearRect(posE.x - 18.f, posE.y - 14.f, 36.f, 28.f);

                    if (cajaE.contains(p))
                    {
                        resalteActivo_ = i;
                        resalteMoviendoE_ = true;
                        desfaseZona_ = p - posE;
                        break;
                    }

                    const float dist = std::hypot(p.x - posE.x, p.y - posE.y);
                    if (dist < mejorDist)
                    {
                        mejorDist = dist;
                        candidatoCercano = i;
                    }
                }

                if (resalteActivo_ < 0 && candidatoCercano >= 0)
                {
                    const sf::Vector2f posE = posicionRect(resaltes_[candidatoCercano].area) + offsetsEF4_[candidatoCercano];
                    resalteActivo_ = candidatoCercano;
                    resalteMoviendoE_ = true;
                    desfaseZona_ = p - posE;
                }

                return;
            }

            // Sin Shift: clic izquierdo mueve el cuadro amarillo; clic derecho redimensiona el cuadro amarillo.
            if (!shift &&
                (raton->button == sf::Mouse::Button::Left ||
                 raton->button == sf::Mouse::Button::Right))
            {
                resalteRedimensionando_ = (raton->button == sf::Mouse::Button::Right);

                for (int i = static_cast<int>(resaltes_.size()) - 1; i >= 0; --i)
                {
                    if (resaltes_[i].escena != escena_->id())
                        continue;

                    if (static_cast<std::size_t>(i) >= offsetsEF4_.size())
                        offsetsEF4_.resize(resaltes_.size(), sf::Vector2f(16.f, -14.f));

                    if (resaltes_[i].area.contains(p))
                    {
                        resalteActivo_ = i;
                        if (!resalteRedimensionando_)
                            desfaseZona_ = p - posicionRect(resaltes_[i].area);
                        break;
                    }
                }
            }
            return;
        }

        if (raton->button == sf::Mouse::Button::Left)
        {
            sf::View vistaHud = hud_.vista();
            vistaHud.setViewport(ventana_->getView().getViewport());
            hud_.ratonPresionado(ventana_->mapPixelToCoords(raton->position, vistaHud));

            if (verColisiones_ && escena_)
            {
                if (ctrl)
                {
                    // Mover un mueble.
                    Mueble* mueble = muebleEn(p);

                    if (mueble != nullptr)
                    {
                        muebleActivo_ = mueble;
                        muebleAjustandoBase_ = false;
                        desfaseZona_ = p - posicionRect(mueble->area());
                    }
                }
                else
                {
                    Interactuable* zona = shift ? nullptr : zonaEn(p);

                    if (zona != nullptr)
                    {
                        // Mover una puerta o una actividad.
                        zonaActiva_ = zona;
                        zonaRedimensionando_ = false;
                        desfaseZona_ = p - posicionRect(zona->area());
                    }
                    else
                    {
                        // Dibujar una colisión nueva.
                        inicioArrastre_ = p;
                        arrastrando_ = true;
                    }
                }
            }
        }
        else if (raton->button == sf::Mouse::Button::Right &&
                 verColisiones_ && escena_)
        {
            if (ctrl)
            {
                // Ajustar la base de un mueble (arrastrando arriba o abajo).
                Mueble* mueble = muebleEn(p);

                if (mueble != nullptr)
                {
                    muebleActivo_ = mueble;
                    muebleAjustandoBase_ = true;
                }
            }
            else
            {
                // Cambiar el tamaño de una puerta o actividad.
                Interactuable* zona = zonaEn(p);

                if (zona != nullptr)
                {
                    zonaActiva_ = zona;
                    zonaRedimensionando_ = true;
                }
            }
        }
        return;
    }

    // Al soltar el botón se cierra el arrastre y se imprime la línea correspondiente.
    if (const auto* suelta = event.getIf<sf::Event::MouseButtonReleased>())
    {
        if (verResaltes_ && escena_ && resalteActivo_ >= 0 &&
            resalteActivo_ < static_cast<int>(resaltes_.size()))
        {
            const sf::Mouse::Button esperado =
                (resalteMoviendoE_ || !resalteRedimensionando_)
                    ? sf::Mouse::Button::Left
                    : sf::Mouse::Button::Right;

            if (suelta->button == esperado)
            {
                const Resalte& r = resaltes_[resalteActivo_];
                const sf::Vector2f pos = posicionRect(r.area);
                const sf::Vector2f tam = tamanoRect(r.area);
                const sf::Vector2f posE = pos + offsetsEF4_[resalteActivo_];

                std::cout << "resalte | " << r.escena << " | " << r.actividad
                          << " | " << entero(pos.x) << " | " << entero(pos.y)
                          << " | " << entero(tam.x) << " | " << entero(tam.y)
                          << " | e=" << entero(posE.x) << ',' << entero(posE.y)
                          << std::endl;

                resalteActivo_ = -1;
                resalteRedimensionando_ = false;
                resalteMoviendoE_ = false;
            }
            return;
        }

        if (muebleActivo_ != nullptr &&
            suelta->button == (muebleAjustandoBase_ ? sf::Mouse::Button::Right
                                                    : sf::Mouse::Button::Left))
        {
            imprimirMueble(*muebleActivo_);
            muebleActivo_ = nullptr;
            muebleAjustandoBase_ = false;
            return;
        }

        if (zonaActiva_ != nullptr && suelta->button == (zonaRedimensionando_ ? sf::Mouse::Button::Right : sf::Mouse::Button::Left))
        {
            imprimirZona(*zonaActiva_);
            zonaActiva_ = nullptr;
            zonaRedimensionando_ = false;
            return;
        }

        if (suelta->button == sf::Mouse::Button::Left && arrastrando_ && ventana_ != nullptr && escena_)
        {
            arrastrando_ = false;

            const Caja c = cajaEntre(inicioArrastre_, ventana_->mapPixelToCoords(suelta->position));

            if (c.ancho >= 2.f && c.alto >= 2.f)
            {
                escena_->agregarColision(c.x, c.y, c.ancho, c.alto);
                ++colisionesNuevas_;

                std::cout << "rect_colision|" << escena_->id() << '|'
                          << c.x << '|' << c.y << '|'
                          << c.ancho << '|' << c.alto << std::endl;
            }
        }
        return;
    }

    // Mientras se arrastra una zona o resalte, sigue al ratón.
    if (const auto* mueve = event.getIf<sf::Event::MouseMoved>())
    {
        if (verResaltes_ && escena_ && ventana_ != nullptr &&
            resalteActivo_ >= 0 && resalteActivo_ < static_cast<int>(resaltes_.size()))
        {
            const sf::Vector2f p = ventana_->mapPixelToCoords(mueve->position);
            Resalte& r = resaltes_[resalteActivo_];
            const sf::Vector2f pos = posicionRect(r.area);
            const sf::Vector2f tam = tamanoRect(r.area);

            if (resalteMoviendoE_)
            {
                // Mueve SOLO la E; r.area permanece intacto.
                const sf::Vector2f nuevaPosE(
                    std::round(p.x - desfaseZona_.x),
                    std::round(p.y - desfaseZona_.y));
                offsetsEF4_[resalteActivo_] = nuevaPosE - pos;
            }
            else if (resalteRedimensionando_)
            {
                // Redimensiona SOLO el cuadro amarillo; posE queda fijo en pantalla.
                const sf::Vector2f posEActual = pos + offsetsEF4_[resalteActivo_];
                const sf::Vector2f nuevoTam(
                    std::max(4.f, std::round(p.x - pos.x)),
                    std::max(4.f, std::round(p.y - pos.y)));
                r.area = crearRect(pos.x, pos.y, nuevoTam.x, nuevoTam.y);
                offsetsEF4_[resalteActivo_] = posEActual - pos;
            }
            else
            {
                // Mueve SOLO el cuadro amarillo; posE queda fijo en pantalla.
                const sf::Vector2f posEActual = pos + offsetsEF4_[resalteActivo_];
                const sf::Vector2f nuevaPos(
                    std::round(p.x - desfaseZona_.x),
                    std::round(p.y - desfaseZona_.y));
                r.area = crearRect(nuevaPos.x, nuevaPos.y, tam.x, tam.y);
                offsetsEF4_[resalteActivo_] = posEActual - nuevaPos;
            }
            return;
        }

        if (muebleActivo_ != nullptr && ventana_ != nullptr && escena_)
        {
            const sf::Vector2f p = ventana_->mapPixelToCoords(mueve->position);

            if (muebleAjustandoBase_)
            {
                muebleActivo_->ponerBaseAlto(
                    std::round(muebleActivo_->yPies() - p.y));
            }
            else
            {
                muebleActivo_->colocar(std::round(p.x - desfaseZona_.x),
                                       std::round(p.y - desfaseZona_.y));
            }
        }

        if (zonaActiva_ != nullptr && ventana_ != nullptr)
        {
            const sf::Vector2f p = ventana_->mapPixelToCoords(mueve->position);
            const sf::Vector2f pos = posicionRect(zonaActiva_->area());
            const sf::Vector2f tam = tamanoRect(zonaActiva_->area());

            if (zonaRedimensionando_)
            {
                zonaActiva_->ponerArea(crearRect(
                    pos.x, pos.y,
                    std::max(4.f, std::round(p.x - pos.x)),
                    std::max(4.f, std::round(p.y - pos.y))));
            }
            else
            {
                zonaActiva_->ponerArea(crearRect(
                    std::round(p.x - desfaseZona_.x),
                    std::round(p.y - desfaseZona_.y),
                    tam.x, tam.y));
            }
        }
        return;
    }

    const auto* tecla = event.getIf<sf::Event::KeyPressed>();

    if (tecla == nullptr)
        return;

    hud_.teclaPresionada(tecla->code);   // Tab abre/cierra el panel

    // S3-7: Esc abre la pausa (con los volumenes).
    if (tecla->code == sf::Keyboard::Key::Escape)
    {
        m_stack->pushState(std::make_unique<MenuPausa>(
            m_stack, fuente(), recursos_,
            [this]() { partida_.peticion = Partida::Peticion::VolverAlMenu; },
            [this]() { return guardarPartida(); }));
        return;
    }

    if (admin_.activo())
    {
        teclaDepuracion(tecla->code, tecla->shift);

        if (tecla->code == sf::Keyboard::Key::F3)
        {
            verColisiones_ = !verColisiones_;

            if (verColisiones_)
            {
                verResaltes_ = false;
                resalteActivo_ = -1;
                resalteRedimensionando_ = false;
                resalteMoviendoE_ = false;
                std::cout << "[colisiones] Arrastra con clic izquierdo para dibujar; "
                             "Retroceso borra la ultima.\n";
            }
            return;
        }

        if (tecla->code == sf::Keyboard::Key::F4)
        {
            verResaltes_ = !verResaltes_;
            resalteActivo_ = -1;
            resalteRedimensionando_ = false;
            resalteMoviendoE_ = false;

            if (verResaltes_)
            {
                verColisiones_ = false;
                arrastrando_ = false;
                zonaActiva_ = nullptr;
                zonaRedimensionando_ = false;
                muebleActivo_ = nullptr;
                muebleAjustandoBase_ = false;
                std::cout << "[resaltes] Modo F4 activo: clic izq mueve cuadro, clic der redimensiona cuadro, "
                             "Shift+clic izq mueve solo la [E].\n";
            }
            else
            {
                std::cout << "[resaltes] Modo F4 desactivado.\n";
            }
            return;
        }

        if (tecla->code == sf::Keyboard::Key::Backspace && verColisiones_ && colisionesNuevas_ > 0 && escena_)
        {
            escena_->quitarUltimaColision();
            --colisionesNuevas_;
            std::cout << "[colisiones] Ultima borrada: quita tambien su linea "
                         "rect_colision de arriba.\n";
            return;
        }

        if (verColisiones_ && escena_)
        {
            if (tecla->code == sf::Keyboard::Key::P)
            {
                imprimirTodasLasZonas();
                return;
            }

            if (tecla->code == sf::Keyboard::Key::L)
            {
                const sf::Vector2f pos = personaje_.posicion();

                std::cout << "[spawn] " << escena_->id()
                          << ": las dos ultimas columnas de su linea 'escena' son "
                          << entero(pos.x) << '|' << entero(pos.y) << std::endl;
                return;
            }
        }
    }

    if (tecla->code != sf::Keyboard::Key::E || !escena_)
        return;

    // La puerta tiene prioridad sobre los objetos.
    Puerta* puerta = escena_->puerta();

    if (puerta != nullptr &&
        puerta->puedeInteractuar(personaje_.hitbox()))
    {
        recursos_.reproducirSonido("puerta_abrir");   // S3-7
        puerta->interactuar();
        return;
    }

    for (const std::unique_ptr<ObjetoActividad>& objeto : objetos_)
    {
        if (objeto->puedeInteractuar(personaje_.hitbox()))
        {
            objeto->interactuar();
            return;
        }
    }

    // S2-7: hablar con un NPC.
    for (const std::unique_ptr<Npc>& npc : npcs_)
    {
        if (npc->puedeInteractuar(personaje_.hitbox()))
        {
            npc->interactuar();
            return;
        }
    }

    // S3-3: leer una pizarra u objeto del rastro.
    for (const std::unique_ptr<ObjetoRastro>& rastro : rastros_)
    {
        if (rastro->puedeInteractuar(personaje_.hitbox()))
        {
            // S3-7: sonido segun el estilo (celebracion o tristeza).
            switch (rastro->estilo())
            {
            case EstiloRastro::Feliz:  case EstiloRastro::Globos:
            case EstiloRastro::Trofeo: case EstiloRastro::Fiesta:
                recursos_.reproducirSonido("Tada");
                break;
            case EstiloRastro::Triste: case EstiloRastro::Nube:
            case EstiloRastro::Papel:  case EstiloRastro::Tristeza:
                recursos_.reproducirSonido("fail");
                break;
            default:
                break;
            }
            rastro->interactuar();
            return;
        }
    }
}

void EstadoExploracion::update(float dt)
{
    // El movimiento consulta el teclado directamente, fuera de handleEvent.
    if (admin_.modal())
        return;

    if (esperandoFinAnimacionStats_)
    {
        esperandoFinAnimacionStats_ = false;
        avisoStats_.mostrar(
            nombreAvisoPendiente_,
            std::move(lineasAvisoPendientes_),
            fijarAvisoPendiente_
        );
        nombreAvisoPendiente_.clear();
        lineasAvisoPendientes_.clear();
        fijarAvisoPendiente_ = false;
    }

    hud_.actualizar(dt, estadisticas_, tiempo_);
    avisoStats_.actualizar(dt);

    if (destinoBusPendiente_.has_value() && !mostrandoMensaje_)
    {
        if (esperaCierreEscena_ > 0.f)
        {
            esperaCierreEscena_ = std::max(0.f, esperaCierreEscena_ - dt);
        }

        if (esperaCierreEscena_ <= 0.f)
        {
            const std::string destino = *destinoBusPendiente_;
            destinoBusPendiente_.reset();

            const std::string idActual = escena_ ? escena_->id() : mapa_.raiz();
            const DatosEscena* datos = mapa_.datos(idActual);
            const std::string nombre = (datos != nullptr) ? datos->nombre : idActual;

            destinoBusAlCerrar_ = destino;
            std::cout << "[Tiempo] " << nombre << " cerro: vuelves al apartamento en bus.\n";

            mostrarMensaje(
                "== Cerrado ==\n\n" +
                nombre + " cerró por hoy.\n"
                "Vuelves al apartamento en autobús.\n\n"
                "(Presiona ENTER)"
            );
        }
    }

    if (escena_)
    {
        const sf::FloatRect hitboxJugador = personaje_.hitbox();
        for (const std::unique_ptr<Npc>& npc : npcs_)   // animacion, patrulla y movimiento libre
            npc->actualizar(dt, escena_->obstaculos(), &hitboxJugador);
    }
    else
    {
        for (const std::unique_ptr<Npc>& npc : npcs_)
            npc->actualizar(dt);
    }

    if (alfaEscena_ < 255.f)
    {
        alfaEscena_ = std::min(255.f, alfaEscena_ + dt * VELOCIDAD_TRANSICION_ESCENA);
    }

    if (mostrandoMensaje_ && alfaMensaje_ < 255.f)
    {
        alfaMensaje_ = std::min(255.f, alfaMensaje_ + dt * VELOCIDAD_TRANSICION_CAJA);
    }

    // S2-4: colapso primero, para que aparezca apenas se cierre la caja de la
    // actividad y antes de que el fin de semana avance a la nueva semana.
    if (revisarColapso(dt))
        return;   // esperando a que se lea la tarjeta; congela al personaje y los eventos de tiempo

    // Mientras corre la animación del colapso no se revisan los eventos de
    // tiempo: cerrar la escena, el fin de semana, etc. esperan a que termine.
    if (!personajeVisible_)
        return;

    // Fin de semana, fin de semestre y escenas que cierran (los provoque una
    // actividad o una tecla de depuración).
    revisarEventosTiempo();
    {
        const Bloque b = tiempo_.bloque();
        const bool noche = (b == Bloque::Noche || b == Bloque::Madrugada);
        if (escena_ && noche != fondoNocturno_)
            aplicarFondo();
    }

    // S3-3: cambio de fase (salones nuevos) y rastro de los salones.
    revisarFaseYRastros();

    if (ambiente_)   // el confeti y la lluvia siguen aunque haya una caja abierta
        ambiente_->actualizar(dt);

    // Con la caja abierta o esperando el cierre de escena, el personaje se congela.
    if (mostrandoMensaje_ || destinoBusPendiente_.has_value() || !escena_)
        return;

    using Tecla = sf::Keyboard::Key;
    sf::Vector2f direccion(0.f, 0.f);

    if ((sf::Keyboard::isKeyPressed(Tecla::A) &&
         !sf::Keyboard::isKeyPressed(Tecla::LControl) &&
         !sf::Keyboard::isKeyPressed(Tecla::RControl)) ||
        sf::Keyboard::isKeyPressed(Tecla::Left))
        direccion.x -= 1.f;

    if (sf::Keyboard::isKeyPressed(Tecla::D) ||
        sf::Keyboard::isKeyPressed(Tecla::Right))
        direccion.x += 1.f;

    if (sf::Keyboard::isKeyPressed(Tecla::W) ||
        sf::Keyboard::isKeyPressed(Tecla::Up))
        direccion.y -= 1.f;

    if (sf::Keyboard::isKeyPressed(Tecla::S) ||
        sf::Keyboard::isKeyPressed(Tecla::Down))
        direccion.y += 1.f;

    personaje_.actualizar(dt, direccion, escena_->obstaculos());
    personaje_.limitarA(escena_->limites());

    // Actualiza si se muestra el aviso "[E]".
    if (Puerta* puerta = escena_->puerta())
        puerta->puedeInteractuar(personaje_.hitbox());

    for (const std::unique_ptr<ObjetoActividad>& objeto : objetos_)
        objeto->puedeInteractuar(personaje_.hitbox());

    for (const std::unique_ptr<Npc>& npc : npcs_)   // S2-7
        npc->puedeInteractuar(personaje_.hitbox());

    for (const std::unique_ptr<ObjetoRastro>& rastro : rastros_)   // S3-3
        rastro->puedeInteractuar(personaje_.hitbox());
}

void EstadoExploracion::draw(sf::RenderWindow& window)
{
    ventana_ = &window;

    if (!escena_)
        return;

    escena_->dibujar(window, fuente(), verColisiones_);

    // Orden de profundidad: un mueble cuyo borde inferior queda más arriba que
    // los pies del personaje se dibuja detrás de él; los demás, delante.
    const sf::FloatRect pies = personaje_.hitbox();
    const float yPiesPersonaje = posicionRect(pies).y + tamanoRect(pies).y;

    std::vector<const Mueble*> ordenados;
    for (const std::unique_ptr<Mueble>& m : muebles_)
        ordenados.push_back(m.get());

    std::sort(ordenados.begin(), ordenados.end(),
              [](const Mueble* a, const Mueble* b)
              { return a->yPies() < b->yPies(); });

    for (const Mueble* m : ordenados)
    {
        if (m->yPies() <= yPiesPersonaje)
            m->dibujar(window);
    }

    for (const std::unique_ptr<ObjetoActividad>& objeto : objetos_)
    {
        if (verColisiones_)
            objeto->dibujar(window, fuente());                 // rectángulo, nombre y [E]
        else if (!verResaltes_)
            objeto->Interactuable::dibujar(window, fuente());  // sin duplicar la [E] vieja
    }

    // S3-6: los NPCs con los pies mas arriba que el personaje van detras de el;
    // los demas, delante (igual que los muebles).
    for (const std::unique_ptr<Npc>& npc : npcs_)   // S2-7
    {
        if (npc->yPies() <= yPiesPersonaje)
            npc->dibujar(window, fuente());
    }

    for (const std::unique_ptr<ObjetoRastro>& rastro : rastros_)   // S3-3
        rastro->dibujar(window, fuente());

    personaje_.ponerHitboxVisible(verColisiones_);
    if (personajeVisible_)
        personaje_.dibujar(window);

    for (const std::unique_ptr<Npc>& npc : npcs_)
    {
        if (npc->yPies() > yPiesPersonaje)
            npc->dibujar(window, fuente());
    }

    for (const Mueble* m : ordenados)
    {
        if (m->yPies() > yPiesPersonaje)
            m->dibujar(window);
    }

    if (personajeVisible_ && avisoStats_.visible())
    {
        const sf::Vector2f posPj = personaje_.posicion();
        const float xCentro = posicionRect(pies).x + tamanoRect(pies).x * 0.5f;
        const sf::Vector2f cabeza(xCentro, posPj.y);
        const sf::Vector2f piesCentro(xCentro, yPiesPersonaje);
        avisoStats_.dibujar(window, fuente(), cabeza, piesCentro);
    }

    // Borde amarillo y [E] del resalte (controlados y editables con F4).
    for (std::size_t i = 0; i < resaltes_.size(); ++i)
    {
        const Resalte& r = resaltes_[i];
        if (r.escena != escena_->id())
            continue;

        if (r.actividad.rfind("npc:", 0) == 0)
            continue;

        bool activo = false;
        if (r.actividad == "puerta")
        {
            if (Puerta* puerta = escena_->puerta())
                activo = puerta->avisoVisible();
        }
        else
        {
            for (const std::unique_ptr<ObjetoActividad>& objeto : objetos_)
            {
                // Con varios objetos de la misma actividad (p. ej. las mesas de la cafeteria)
                // solo se ilumina el resalte que toca al objeto donde esta el jugador.
                if (objeto->idActividad() == r.actividad && objeto->avisoVisible() &&
                    interseca(objeto->area(), r.area))
                {
                    activo = true;
                    break;
                }
            }
        }

        const bool seleccionado = (verResaltes_ && static_cast<int>(i) == resalteActivo_);
        const bool visibleEnEdicion = verColisiones_ || verResaltes_;

        if (!activo && !visibleEnEdicion)
            continue;

        const bool sinCuadro = esSinCuadro(r.actividad);

        if (!sinCuadro)
        {
            sf::RectangleShape marco(tamanoRect(r.area));
            marco.setPosition(posicionRect(r.area));
            marco.setFillColor(sf::Color(255, 230, 0, seleccionado ? 80 : (activo ? 50 : 20)));
            marco.setOutlineColor(seleccionado ? sf::Color(255, 255, 160)
                                               : sf::Color(255, 230, 0, (activo || verResaltes_) ? 255 : 110));
            marco.setOutlineThickness(seleccionado ? 2.f : 1.f);
            window.draw(marco);
        }

        if (i >= offsetsEF4_.size())
            offsetsEF4_.resize(resaltes_.size(), sf::Vector2f(16.f, -14.f));

        const sf::Vector2f posE = posicionRect(r.area) + offsetsEF4_[i];

        sf::Text etiquetaE(fuente(), "[E]", 40);
        etiquetaE.setScale(sf::Vector2f(0.5f, 0.5f));
        etiquetaE.setFillColor(verResaltes_ && seleccionado && resalteMoviendoE_
            ? sf::Color(120, 255, 170)
            : sf::Color::Yellow);

        const sf::FloatRect bE = etiquetaE.getLocalBounds();
        etiquetaE.setOrigin(sf::Vector2f(
            posicionRect(bE).x + tamanoRect(bE).x * 0.5f,
            posicionRect(bE).y + tamanoRect(bE).y * 0.5f));
        etiquetaE.setPosition(posE);
        window.draw(etiquetaE);
    }

    // F3: base de cada mueble (la parte que bloquea el paso).
    if (verColisiones_)
    {
        for (const Mueble* m : ordenados)
        {
            const sf::FloatRect c = m->colision();

            if (tamanoRect(c).y < 1.f)
                continue;   // mueble sin base: no hay nada que mostrar

            sf::RectangleShape base(tamanoRect(c));
            base.setPosition(posicionRect(c));
            base.setFillColor(sf::Color(80, 200, 255, 60));
            base.setOutlineColor(sf::Color(80, 200, 255));
            base.setOutlineThickness(1.f);
            window.draw(base);
        }
    }

    // Herramienta de colisiones: rectángulo que se está dibujando.
    if (arrastrando_)
    {
        const Caja c = cajaEntre(inicioArrastre_,
                                 window.mapPixelToCoords(sf::Mouse::getPosition(window)));

        sf::RectangleShape previa(sf::Vector2f(c.ancho, c.alto));
        previa.setPosition(sf::Vector2f(c.x, c.y));
        previa.setFillColor(sf::Color(255, 80, 80, 90));
        previa.setOutlineColor(sf::Color(255, 80, 80));
        previa.setOutlineThickness(1.f);
        window.draw(previa);
    }

    if (alfaEscena_ < 255.f)
    {
        const auto veloOscuro = static_cast<std::uint8_t>(255.f - alfaEscena_);
        sf::RectangleShape transicion(sf::Vector2f(ANCHO_VISTA, ALTO_VISTA));
        transicion.setFillColor(sf::Color(0, 0, 0, veloOscuro));
        window.draw(transicion);
    }

    if (ambiente_)   // S3-3: tono y particulas del salon, debajo del HUD
        ambiente_->dibujar(window);

    hud_.dibujar(window);
    admin_.dibujar(window, fuente());

    // La caja de texto va por encima de todo (también del HUD), con un velo
    // oscuro detrás para que se lea bien.
    if (mostrandoMensaje_)
    {
        const float factor = std::clamp(alfaMensaje_, 0.f, 255.f) / 255.f;

        sf::RectangleShape velo(sf::Vector2f(ANCHO_VISTA, ALTO_VISTA));
        velo.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(150.f * factor)));
        window.draw(velo);

        sf::Color colorCaja = fondoMensaje_.getFillColor();
        colorCaja.a = static_cast<std::uint8_t>(240.f * factor);
        fondoMensaje_.setFillColor(colorCaja);

        sf::Color colorBorde = fondoMensaje_.getOutlineColor();
        colorBorde.a = static_cast<std::uint8_t>(255.f * factor);
        fondoMensaje_.setOutlineColor(colorBorde);

        sf::Color colorTexto = textoMensaje_.getFillColor();
        colorTexto.a = static_cast<std::uint8_t>(255.f * factor);
        textoMensaje_.setFillColor(colorTexto);

        window.draw(fondoMensaje_);
        window.draw(textoMensaje_);
    }
}

// Cancela tambien los arrastres en curso aunque no llegue MouseButtonReleased.
void EstadoExploracion::cerrarEditores()
{
    verColisiones_ = false;
    verResaltes_ = false;
    arrastrando_ = false;
    zonaActiva_ = nullptr;
    zonaRedimensionando_ = false;
    muebleActivo_ = nullptr;
    muebleAjustandoBase_ = false;
    resalteActivo_ = -1;
    resalteRedimensionando_ = false;
    resalteMoviendoE_ = false;
}

void EstadoExploracion::teclaDepuracion(sf::Keyboard::Key tecla, bool fino)
{
    using Tecla = sf::Keyboard::Key;
    const float paso = fino ? 1.f : 10.f;

    switch (tecla)
    {
    case Tecla::Z: estadisticas_.modificar(Stat::Energia,    -paso); break;
    case Tecla::X: estadisticas_.modificar(Stat::Energia,     paso); break;
    case Tecla::C: estadisticas_.modificar(Stat::Estres,     -paso); break;
    case Tecla::V: estadisticas_.modificar(Stat::Estres,      paso); break;
    case Tecla::B: estadisticas_.modificar(Stat::SaludMental, -paso); break;
    case Tecla::N: estadisticas_.modificar(Stat::SaludMental,  paso); break;
    case Tecla::F: estadisticas_.modificar(Stat::Dopamina,   -paso); break;
    case Tecla::G: estadisticas_.modificar(Stat::Dopamina,    paso); break;
    case Tecla::H: estadisticas_.modificar(Stat::Dinero,     -paso); break;
    case Tecla::J: estadisticas_.modificar(Stat::Dinero,      paso); break;

    case Tecla::K:   // conocimiento de las tres materias
        for (int i = 0; i < static_cast<int>(Materia::Cantidad); ++i)
            estadisticas_.modificarConocimiento(static_cast<Materia>(i), paso);
        break;

    case Tecla::T:
    {
        EventoTiempo ev = tiempo_.avanzarBloque();
        if (ev == EventoTiempo::NuevoDia || ev == EventoTiempo::NuevaSemana)
        {
            partida_.actividades.reiniciarContadores();
        }
        break;
    }
    case Tecla::Y: tiempo_.terminarFinDeSemana(); break;

    default: break;
    }
}

// ---------------------------------------------------------------
// S2-4: colapso
// ---------------------------------------------------------------
void EstadoExploracion::procesarEventoTiempo(EventoTiempo ev, std::string* avisoExtra)
{
    if (ev != EventoTiempo::NuevoDia && ev != EventoTiempo::FinDeSemana)
        return;

    finDeSemana_.cerrarDia();
    const ResultadoAmanecer n = colapso_.alAmanecer(estadisticas_);
    if (!n.durmio && avisoExtra)
        *avisoExtra += std::string("\n") + n.mensaje + "\n";
}

bool EstadoExploracion::revisarColapso(float dt)
{
    // No se pisa una caja que el jugador todavia no cerro.
    if (mostrandoMensaje_)
        return false;

    // Comprobacion sin modificar nada (evaluar() SI modifica las estadisticas).
    const bool hayExtremo =
        estadisticas_.obtener(Stat::Energia)     <= estadisticas_.minimo(Stat::Energia) ||
        estadisticas_.obtener(Stat::Estres)      >= estadisticas_.maximo(Stat::Estres) ||
        estadisticas_.obtener(Stat::SaludMental) <= estadisticas_.minimo(Stat::SaludMental);

    if (!hayExtremo)
    {
        esperandoColapso_ = false;
        return false;
    }

    // Si hay una tarjeta de estadisticas en pantalla, se deja leer primero.
    if (avisoStats_.visible())
    {
        if (!esperandoColapso_)
        {
            esperandoColapso_ = true;
            esperaColapso_    = ESPERA_CIERRE_ESCENA;   // 2.6 s
            avisoStats_.fijar(true);                    // que no se desvanezca
        }

        esperaColapso_ -= dt;
        if (esperaColapso_ > 0.f)
            return true;
    }
    esperandoColapso_ = false;
    avisoStats_.limpiar();

    const ResultadoColapso r = colapso_.evaluar(estadisticas_);
    if (!r.huboColapso)
        return false;

    std::string texto = std::string("== COLAPSO ==\n\n") + r.mensaje + ".\n";

    // En fin de semana o con el semestre terminado el tiempo no avanza,
    // asi que no se pierde ningun bloque.
    const bool puedePerderTiempo =
        !tiempo_.enFinDeSemana() && !tiempo_.semestreTerminado();

    if (puedePerderTiempo)
    {
        for (int i = 0; i < r.bloquesPerdidos; ++i)
        {
            const EventoTiempo ev = tiempo_.avanzarBloque();

            if (ev == EventoTiempo::NuevoDia || ev == EventoTiempo::NuevaSemana)
                partida_.actividades.reiniciarContadores();

            procesarEventoTiempo(ev, &texto);
        }

        texto += "\nPierdes un bloque de tiempo.\n";
    }

    texto += "\n(Presiona ENTER)";

    std::cout << "[Colapso] " << r.mensaje << '\n';
    mostrarColapso(texto);
    return false;
}

void EstadoExploracion::mostrarColapso(const std::string& texto)
{
    std::vector<const sf::Texture*> frames;
    for (int i = 1; i <= 6; ++i)
    {
        const sf::Texture* t = recursos_.obtenerTextura("colapso_" + std::to_string(i));
        if (t == nullptr)
        {
            frames.clear();
            break;
        }
        frames.push_back(t);
    }

    // Si faltan imágenes, se muestra solo el aviso como antes.
    if (frames.empty())
    {
        mostrarMensaje(texto);
        return;
    }

    // Cuerpo de 48x72; los pies del sprite quedan ~65 px debajo de la esquina superior.
    const sf::Vector2f p = personaje_.posicion();
    const sf::Vector2f pies(p.x + 24.f, p.y + 65.f);

    personajeVisible_ = false;
    m_stack->pushState(std::make_unique<ColapsoState>(
        m_stack, fuente(), frames, pies,
        [this, texto]()
        {
            personajeVisible_ = true;
            mostrarMensaje(texto);   // la caja sale cuando termina la animación
        }
    ));
}

// ---------------------------------------------------------------
// S2-7: NPCs y dialogos
// ---------------------------------------------------------------
void EstadoExploracion::crearNpcs(const std::string& idEscena)
{
    npcs_.clear();

    for (const DatosNpc& d : datosNpcs_)
    {
        if (d.escena != idEscena)
            continue;

        // Un NPC sin dialogo valido no se coloca (ya se aviso al cargar).
        if (!dialogos_.existe(d.dialogo))
            continue;

        auto npc = std::make_unique<Npc>(
            crearRect(d.x, d.y, d.ancho, d.alto),
            d.nombre,
            d.dialogo,
            [this](const std::string& id) { hablarCon(id); }
        );

        // Hoja direccional opcional: assets/npcs/<dialogo>_sheet.png (4 filas x 4 columnas).
        const std::string claveHoja = "npc_sheet_" + d.dialogo;
        const std::string rutaHoja  = "assets/npcs/" + d.dialogo + "_sheet.png";
        if (recursos_.obtenerTextura(claveHoja) == nullptr && std::filesystem::exists(rutaHoja))
        {
            if (recursos_.cargarTextura(claveHoja, rutaHoja))
                recursos_.obtenerTextura(claveHoja)->setSmooth(true);
        }

        // Animacion de quieto (opcional): tira horizontal assets/npcs/<dialogo>_idle.png.
        // Si no existe, imagen fija assets/npcs/<dialogo>.png; si tampoco, el rectangulo.
        const std::string claveIdle = "npc_idle_" + d.dialogo;
        const std::string rutaIdle  = "assets/npcs/" + d.dialogo + "_idle.png";
        if (recursos_.obtenerTextura(claveIdle) == nullptr && std::filesystem::exists(rutaIdle))
        {
            if (recursos_.cargarTextura(claveIdle, rutaIdle))
                recursos_.obtenerTextura(claveIdle)->setSmooth(true);
        }

        const sf::Texture* hoja = recursos_.obtenerTextura(claveHoja);
        const sf::Texture* tira = recursos_.obtenerTextura(claveIdle);

        if (hoja != nullptr)
        {
            npc->ponerHojaDireccional(*hoja, 4, 4);
        }
        else if (tira != nullptr)
        {
            npc->ponerAnimacionIdle(*tira, d.framesIdle);
        }
        else
        {
            const std::string clave = "npc_" + d.dialogo;
            const std::string ruta  = "assets/npcs/" + d.dialogo + ".png";
            if (recursos_.obtenerTextura(clave) == nullptr && std::filesystem::exists(ruta))
            {
                if (recursos_.cargarTextura(clave, ruta))
                    recursos_.obtenerTextura(clave)->setSmooth(true);
            }
            if (const sf::Texture* imagen = recursos_.obtenerTextura(clave))
                npc->ponerImagen(*imagen);
        }

        if (d.dialogo == "bibliotecaria")
            npc->ponerEscalaExtra(1.25f);
        else if (d.dialogo == "estudiante_biblioteca")
            npc->ponerEscalaExtra(1.35f);
        else if (d.dialogo == "alumno_cartas")
            npc->ponerEscalaExtra(0.82f);

        if (hoja != nullptr || (d.escena == "biblioteca" && d.dialogo == "bibliotecaria"))
        {
            if (escena_)
                npc->configurarMovimientoLibre(escena_->limites(), 24.f, 1.5f, 70.f);
            else
                npc->configurarPatrulla(80.f, 240.f, 20.f, 2.8f, 65.f);
        }

        npcs_.push_back(std::move(npc));
    }
}

void EstadoExploracion::hablarCon(const std::string& idDialogo)
{
    const std::vector<LineaDialogo>* lineas = dialogos_.buscar(idDialogo);
    if (lineas == nullptr)
    {
        std::cerr << "[EstadoExploracion] Dialogo inexistente: " << idDialogo << '\n';
        return;
    }

    // Se apila encima: mientras dura, la exploracion no recibe teclas.
    recursos_.reproducirSonido("npc");   // S3-7: sonido al interactuar con un NPC
    m_stack->pushState(std::make_unique<DialogoState>(m_stack, fuente(), *lineas));
}

// ---------------------------------------------------------------
// S3-3: rastro de los salones y cambio de fase
// ---------------------------------------------------------------

// Valores que se pueden usar como {clave} en data/rastros.txt.
std::map<std::string, std::string> EstadoExploracion::valoresPlantilla(Materia materia) const
{
    const Notas& notas = partida_.notas;

    return {
        {"materia",           nombreMateriaConTilde(materia)},
        {"nota",              std::to_string(notas.nota(materia))},
        {"promedio",          std::to_string(notas.promedio())},
        {"asistencias",       std::to_string(asistencia_.asistencias(materia))},
        {"faltas",            std::to_string(asistencia_.faltas(materia))},
        {"nota_calculo",      std::to_string(notas.nota(Materia::Calculo))},
        {"nota_fisica",       std::to_string(notas.nota(Materia::Fisica))},
        {"nota_programacion", std::to_string(notas.nota(Materia::Programacion))}
    };
}

// El rastro aparece segun lo que paso en el examen de su materia.
bool EstadoExploracion::rastroActivo(const DatosRastro& d) const
{
    return cumpleCondicion(d.condicion,
                           partida_.notas.estado(d.materia),
                           partida_.notas.aprobada(d.materia));
}

// Pizarras, objetos y ambiente del rastro de la escena (los mensajes salen
// solos al entrar, ver revisarFaseYRastros).
void EstadoExploracion::crearRastros(const std::string& idEscena)
{
    rastros_.clear();
    ambiente_.reset();

    for (const DatosRastro& d : datosRastros_)
    {
        if (d.escena != idEscena || d.tipo == TipoRastro::Mensaje || !rastroActivo(d))
            continue;

        // El ambiente cubre todo el salon: no es un objeto con el que hablar.
        if (d.tipo == TipoRastro::Ambiente)
        {
            ambiente_ = std::make_unique<AmbienteRastro>(d.estilo);
            continue;
        }

        const std::map<std::string, std::string> valores = valoresPlantilla(d.materia);

        rastros_.push_back(std::make_unique<ObjetoRastro>(
            crearRect(d.x, d.y, d.ancho, d.alto),
            d.tipo,
            d.estilo,
            rellenarPlantilla(d.nombre, valores),
            rellenarPlantilla(d.texto, valores),
            [this](const std::string& texto)
            {
                mostrarMensaje(texto + "\n\n(Presiona ENTER)");
            }
        ));
    }
}

void EstadoExploracion::revisarFaseYRastros()
{
    // Con una caja abierta se espera a que el jugador la cierre.
    if (mostrandoMensaje_ || !escena_)
        return;

    // 1) Si cambio alguna nota (se presento o se paso un examen), el rastro de
    //    la escena actual puede ser otro: se vuelve a armar.
    std::array<int, static_cast<int>(Materia::Cantidad)> huella{};
    for (int i = 0; i < static_cast<int>(Materia::Cantidad); ++i)
    {
        const Materia m = static_cast<Materia>(i);
        huella[i] = static_cast<int>(partida_.notas.estado(m)) * 100 + partida_.notas.nota(m);
    }

    if (huella != huellaNotas_)
    {
        huellaNotas_ = huella;
        crearRastros(escena_->id());
    }

    // 2) Cambio de fase: se avisa que se desbloquearon salones. Los salones se
    //    abren solos (faseMinima en data/escenas.txt); aqui solo se avisa.
    const int fase = partida_.faseSemestre();
    if (fase != faseVista_)
    {
        const int anterior = faseVista_;
        faseVista_ = fase;

        std::string texto;
        for (const MensajeFase& m : mensajesFase_)
        {
            if (m.fase <= anterior || m.fase > fase)
                continue;

            if (!texto.empty())
                texto += "\n\n";
            texto += rellenarPlantilla(m.texto, valoresPlantilla(partida_.materiaActiva()));
        }

        if (!texto.empty())
        {
            std::cout << "[Fase] Empieza la fase " << fase << ".\n";
            mostrarMensaje(texto + "\n\n(Presiona ENTER)");
            return;
        }
    }

    // 3) Mensajes de entrada: salen una sola vez, la primera vez que se entra
    //    a un salon con ese rastro.
    const std::string idActual = escena_->id();
    if (idActual == escenaRevisada_)
        return;

    escenaRevisada_ = idActual;

    std::string texto;
    for (std::size_t i = 0; i < datosRastros_.size(); ++i)
    {
        const DatosRastro& d = datosRastros_[i];

        if (d.escena != idActual || d.tipo != TipoRastro::Mensaje ||
            rastroVisto_[i] != 0 || !rastroActivo(d))
            continue;

        rastroVisto_[i] = 1;

        if (!texto.empty())
            texto += "\n\n";
        texto += rellenarPlantilla(d.texto, valoresPlantilla(d.materia));
    }

    if (!texto.empty())
        mostrarMensaje(texto + "\n\n(Presiona ENTER)");
}