#pragma once

// Gestor de recursos: carga texturas, buffers de sonido y fuentes UNA sola vez,
// los guarda por nombre en tablas hash de DeSiGNAR y los entrega cuando se piden.
//
// Convención de errores (sin excepciones):
//   - cargar...  devuelve false y escribe un mensaje en std::cerr si falla.
//   - obtener... devuelve nullptr si el nombre no está cargado.
// Los punteros devueltos siguen siendo válidos mientras el gestor exista
// (o hasta llamar a liberarTodo()).

#include <functional>
#include <list>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <chainedhash.hpp>   // DeSiGNAR: SeparateChainingHashTable

class GestorRecursos
{
public:
    GestorRecursos();

    bool cargarTextura(const std::string& nombre, const std::string& ruta);
    bool cargarSonido (const std::string& nombre, const std::string& ruta);
    bool cargarFuente (const std::string& nombre, const std::string& ruta);

    sf::Texture*     obtenerTextura(const std::string& nombre) const;
    sf::SoundBuffer* obtenerSonido (const std::string& nombre) const;
    sf::Font*        obtenerFuente (const std::string& nombre) const;

    // S3-7: efecto de sonido. "nombre" es el archivo sin extension dentro de
    // assets/audio/sfx/ (p. ej. "puerta_abrir" -> assets/audio/sfx/puerta_abrir.ogg).
    // Se carga la primera vez que se pide; si falta, avisa una sola vez y no suena.
    void reproducirSonido(const std::string& nombre, float volumen = 100.f);

    // S3-7: corta los efectos que esten sonando con ese nombre.
    void detenerSonido(const std::string& nombre);

    // S3-7: volumenes (0 a 100) que cambia el menu de pausa.
    float volumenMusica()  const { return volumenMusica_; }
    float volumenEfectos() const { return volumenEfectos_; }
    // S3-7: pantalla completa. Juego refleja aqui su estado y el menu de pausa
    // pide el cambio; Juego lo atiende en su siguiente actualizar().
    bool pantallaCompleta() const { return pantallaCompleta_; }
    void fijarPantallaCompleta(bool v) { pantallaCompleta_ = v; }
    void pedirAlternarPantalla() { alternarPantalla_ = true; }
    bool tomarPeticionPantalla() { const bool r = alternarPantalla_; alternarPantalla_ = false; return r; }
    void fijarVolumenMusica(float v)  { volumenMusica_  = v < 0.f ? 0.f : (v > 100.f ? 100.f : v); }
    void fijarVolumenEfectos(float v) { volumenEfectos_ = v < 0.f ? 0.f : (v > 100.f ? 100.f : v); }

    // Libera todos los recursos cargados.
    void liberarTodo();

private:
    // Elemento que guarda la tabla: el nombre es la clave y el recurso el dato.
    template <typename T>
    struct Entrada
    {
        std::string        nombre;
        std::shared_ptr<T> recurso;
    };

    // Dos entradas son "iguales" si tienen el mismo nombre.
    template <typename T>
    struct IgualNombre
    {
        bool operator()(const Entrada<T>& a, const Entrada<T>& b) const
        {
            return a.nombre == b.nombre;
        }
    };

    // Función hash: se calcula solo sobre el nombre.
    template <typename T>
    static Designar::nat_t hashEntrada(const Entrada<T>& e)
    {
        return Designar::super_fast_hash(e.nombre);
    }

    template <typename T>
    using Tabla = Designar::SeparateChainingHashTable<Entrada<T>, IgualNombre<T>>;

    // Lógica común a los tres tipos de recurso (definidas en el .cpp).
    template <typename T, typename Cargador>
    bool cargarGenerico(Tabla<T>& tabla, const std::string& nombre, const std::string& ruta,
                        const char* tipo, Cargador cargar);

    template <typename T>
    T* obtenerGenerico(const Tabla<T>& tabla, const std::string& nombre) const;

    Tabla<sf::Texture>     texturas_;
    Tabla<sf::SoundBuffer> sonidos_;
    Tabla<sf::Font>        fuentes_;

    // S3-7: efectos que estan sonando (se declaran al final: se destruyen antes que los buffers).
    struct Activo
    {
        Activo(std::string n, const sf::SoundBuffer& buffer)
            : nombre(std::move(n)), sonido(buffer) {}

        std::string nombre;
        sf::Sound   sonido;
    };
    std::list<Activo> activos_;
    float volumenMusica_  = 70.f;
    float volumenEfectos_ = 100.f;
    bool  pantallaCompleta_ = true;
    bool  alternarPantalla_ = false;
    std::set<std::string> sonidosFallidos_;
};