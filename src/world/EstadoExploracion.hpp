#pragma once

#include <SFML/Graphics.hpp>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/GestorRecursos.hpp"
#include "core/Partida.hpp"
#include "core/ModoAdmin.hpp"
#include "core/State.hpp"
#include "systems/Estadisticas.hpp"
#include "systems/Tiempo.hpp"
#include "systems/Asistencia.hpp"
#include "systems/Colapso.hpp"
#include "systems/FinDeSemana.hpp"
#include "systems/Finales.hpp"
#include "systems/Historial.hpp"
#include "ui/AvisoEstadisticas.hpp"
#include "ui/Hud.hpp"
#include "world/AnimacionState.hpp"
#include "world/DatosObjeto.hpp"
#include "world/Escena.hpp"
#include "world/MapaEscenas.hpp"
#include "world/ObjetoActividad.hpp"
#include "world/DatosNpc.hpp"
#include "world/Npc.hpp"
#include "dialogue/GestorDialogos.hpp"
#include "world/AmbienteRastro.hpp"
#include "world/DatosRastro.hpp"
#include "world/ObjetoRastro.hpp"
#include "world/Personaje.hpp"
#include "world/DatosMueble.hpp"
#include "world/Mueble.hpp"
#include "minigames/RegistroMinijuegos.hpp"
#include "minigames/SorteadorMinijuegos.hpp"

// Estado donde el jugador camina por las escenas.
class EstadoExploracion : public State
{
public:
    EstadoExploracion(StateStack* pila, GestorRecursos& recursos, Partida& partida);

    // S3-9: guardado de partida (un solo espacio: saves/partida.txt).
    bool guardarPartida();
    bool cargarPartida();   // llamar justo despues de crear el estado

    void handleEvent(const sf::Event& event) override;
    void update(float dt) override;
    void draw(sf::RenderWindow& window) override;

private:
    float alfaEscena_  = 255.f;
    float alfaMensaje_ = 0.f;
    bool fondoNocturno_ = false;
    std::optional<std::string> destinoBusAlCerrar_;
    std::optional<std::string> destinoBusPendiente_;
    float esperaCierreEscena_ = 0.f;

    // Espera de 2.6 s mostrando la tarjeta de estadísticas antes de lanzar el colapso.
    float esperaColapso_    = 0.f;
    bool  esperandoColapso_ = false;

    void cambiarEscena(const std::string& id);
    void aplicarFondo();
    void abrirMenuDestinos();
    void iniciarBus(const std::string& idDestino);
    void crearObjetos(const std::string& idEscena);
    void usarActividad(const std::string& idActividad);

    // Herramienta de zonas (F3): mover y redimensionar puertas y actividades.
    Interactuable* zonaEn(const sf::Vector2f& punto);
    void imprimirZona(const Interactuable& zona);
    void imprimirTodasLasZonas();

    // Herramienta de resaltes (F4): mover/redimensionar cuadro amarillo o mover solo la E con Shift.
    bool verResaltes_ = false;
    int resalteActivo_ = -1;
    bool resalteRedimensionando_ = false;
    bool resalteMoviendoE_ = false;
    std::vector<sf::Vector2f> offsetsEF4_;

    // Muebles (sprites con colisión en la base).
    void crearMuebles(const std::string& idEscena);
    Mueble* muebleEn(const sf::Vector2f& punto);
    void imprimirMueble(const Mueble& mueble);

    // S2-7: NPCs quietos y dialogos.
    void crearNpcs(const std::string& idEscena);
    void hablarCon(const std::string& idDialogo);

    // S3-3: rastro de los salones (pizarra, objetos y ambiente segun el examen)
    // y aviso de cambio de fase con el desbloqueo de salones.
    void crearRastros(const std::string& idEscena);
    void revisarFaseYRastros();
    bool rastroActivo(const DatosRastro& d) const;
    std::map<std::string, std::string> valoresPlantilla(Materia materia) const;

    // Caja de texto modal: pausa el juego hasta que se pulse ENTER o E.
    // Se coloca encima del personaje sin salirse de la pantalla.
    void mostrarMensaje(const std::string& texto);

    // Animaciones aplazadas hasta que se cierre el aviso/modal con ENTER.
    void encolarOEjecutarAnimacion(std::function<void()> lanzar, bool aplazar);
    void consumirAnimacionesPendientes();

    // Fin de semana y fin de semestre: se revisan en cada cuadro, sin importar
    // si los provocó una actividad o una tecla de depuración.
    void revisarEventosTiempo();

    // S2-4: si alguna estadistica llego al extremo, hay colapso (pierde un bloque).
    void procesarEventoTiempo(EventoTiempo ev, std::string* avisoExtra = nullptr);
    bool revisarColapso(float dt);   // true = esperando, no seguir con el resto del update
    void mostrarColapso(const std::string& texto);

    // S3-5: despues del examen final: notas, estadisticas y el final que le toco.
    void abrirResumenSemestre();

    const sf::Font& fuente() const;

    ModoAdmin admin_;
    void cerrarEditores();
    void teclaDepuracion(sf::Keyboard::Key tecla, bool fino);

    GestorRecursos& recursos_;
    Partida&        partida_;

    // S2-8: sistema general de minijuegos.
    RegistroMinijuegos registroMinijuegos_;
    SorteadorMinijuegos sorteadorMinijuegos_;

    // Evita abrir otro minijuego cuando estamos
    // aplicando el resultado del que acaba de terminar.
    bool aplicandoResultadoMinijuego_ = false;

    // Atajos a partida_.estadisticas y partida_.tiempo (el HUD los usa así).
    Estadisticas&   estadisticas_;
    Tiempo&         tiempo_;

    MapaEscenas mapa_;
    std::unique_ptr<Escena> escena_;
    Personaje personaje_;

    Hud hud_;

    // Aviso con los cambios de estadisticas (sobre el personaje, no bloquea).
    AvisoEstadisticas avisoStats_;

    // Aviso aplazado hasta que termine la animacion de la actividad.
    bool esperandoFinAnimacionStats_ = false;
    std::string nombreAvisoPendiente_;
    std::vector<AvisoEstadisticas::Linea> lineasAvisoPendientes_;
    bool fijarAvisoPendiente_ = false;

    // Cola de animaciones aplazadas hasta confirmar el aviso de estadisticas.
    std::vector<std::function<void()>> animacionesPendientes_;

    // F3: muestra colisiones y puerta encima del arte.
    bool verColisiones_ = false;
    bool personajeVisible_ = true;   // false mientras corre la animación del colapso

    // Herramienta de colisiones (con F3 activo): arrastra el ratón para
    // dibujar un rectángulo; Retroceso borra el último.
    bool arrastrando_ = false;
    sf::Vector2f inicioArrastre_{0.f, 0.f};
    int colisionesNuevas_ = 0;

    // Zona (puerta o actividad) que se está moviendo o redimensionando.
    Interactuable* zonaActiva_ = nullptr;
    bool zonaRedimensionando_ = false;
    sf::Vector2f desfaseZona_{0.f, 0.f};

    // Muebles (data/muebles.txt): todos y los de la escena actual.
    std::vector<DatosMueble> datosMuebles_;
    std::vector<std::unique_ptr<Mueble>> muebles_;

    // Herramienta de muebles (F3 + Ctrl): mover el mueble o ajustar su base.
    Mueble* muebleActivo_ = nullptr;
    bool muebleAjustandoBase_ = false;

    // Borde amarillo sobre la parte del mueble que se usa (data/resaltes.txt).
    struct Resalte
    {
        std::string escena;
        std::string actividad;
        sf::FloatRect area;
    };
    std::vector<Resalte> resaltes_;
    void cargarResaltes(const std::string& ruta);

    // S2-3 / S2-4
    Asistencia asistencia_;
    Colapso    colapso_;

    // S2-5: fin de semana automatico, orden del apartamento y modificador de la semana.
    FinDeSemana finDeSemana_;

    // --- Caja de texto modal ---
    bool mostrandoMensaje_ = false;
    sf::RectangleShape fondoMensaje_;
    sf::Text textoMensaje_;

    // Para avisar del fin del semestre una sola vez.
    bool finSemestreMostrado_ = false;

    // S3-5: reglas de los finales (data/finales.txt) y contadores del resumen.
    Finales   finales_;
    Historial historial_;

    // Para mostrar la guía del estudiante al iniciar la partida
    bool guiaInicialMostrada_ = false;

    // Banderas de control para exámenes y asistencias
    bool avisoExamenMostradoHoy = false;
    bool avisoOlvidoExamenMostradoHoy = false;
    bool faltaClaseVerificadaHoy = false;
    Bloque bloqueAnterior_ = static_cast<Bloque>(-1);

    // Para controlar la paginación interactiva del manual del estudiante
    int paginaManual_ = 0;

    // Ventana donde se dibujó por última vez: hace falta para convertir
    // la posición del ratón (píxeles) a coordenadas lógicas del HUD.
    sf::RenderWindow* ventana_ = nullptr;

    // Todos los objetos del juego (data/objetos.txt) y los de la escena actual.
    std::vector<DatosObjeto> datosObjetos_;
    std::vector<std::unique_ptr<ObjetoActividad>> objetos_;

    // S2-7: dialogos (data/dialogos.txt), todos los NPCs (data/npcs.txt)
    // y los de la escena actual.
    GestorDialogos dialogos_;
    std::vector<DatosNpc> datosNpcs_;
    std::vector<std::unique_ptr<Npc>> npcs_;

    // S3-3: datos de data/rastros.txt, el rastro de la escena actual y lo que
    // hace falta para mostrar cada aviso una sola vez.
    std::vector<DatosRastro> datosRastros_;
    std::vector<MensajeFase> mensajesFase_;
    std::vector<std::unique_ptr<ObjetoRastro>> rastros_;
    std::unique_ptr<AmbienteRastro> ambiente_;      // tono y particulas del salon
    std::vector<char> rastroVisto_;                 // mensajes de entrada ya mostrados
    int faseVista_ = 1;                             // ultima fase avisada
    std::string escenaRevisada_;                    // ultima escena cuyo mensaje se reviso
    std::array<int, static_cast<int>(Materia::Cantidad)> huellaNotas_{};   // para refrescar el rastro
};
 