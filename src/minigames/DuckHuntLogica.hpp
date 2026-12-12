#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>

// Reglas independientes de SFML: cinco rondas, dos patos, tres tiros.
class DuckHuntLogica
{
public:
    enum class Fase { Portada, Busqueda, Vuelo, Salida, Perro, Resultado };
    enum class EstadoPato { Volando, Cayendo, Recogido, Huyendo, Escapado };
    enum Evento : unsigned { Inicio=1, Aleteo=2, Tiro=4, Acierto=8,
        Escape=16, Recoge=32, Risa=64, Victoria=128, Derrota=256, Ladrido=512 };
    struct Pato {
        float x=0, y=0, vx=0, vy=0, giro=0, caida=0;
        EstadoPato estado=EstadoPato::Volando;
    };
    static constexpr int RONDAS=5, META=7, TIROS=3;
    static constexpr float DURACION=7.f;
    Fase fase=Fase::Portada;
    std::array<Pato,2> patos{};
    int ronda=0, aciertos=0, aciertosRonda=0, municion=TIROS;
    float tiempo=0, restante=DURACION, total=0;

    explicit DuckHuntLogica(unsigned semilla=std::random_device{}()): rng_(semilla) {}
    void empezar() { if(fase==Fase::Portada){ eventos_|=Inicio; nuevaRonda(); } }
    bool gano() const { return aciertos>=META; }
    int nota() const { return aciertos*10; }
    unsigned tomarEventos() { unsigned e=eventos_; eventos_=0; return e; }
    void disparar(float x,float y)
    {
        if(fase!=Fase::Vuelo || municion<=0 || x<12 || x>628 || y<48 || y>282) return;
        --municion; eventos_|=Tiro;
        int elegido=-1; float mejor=2.f;
        for(int i=0;i<2;++i){
            auto& p=patos[i]; if(p.estado!=EstadoPato::Volando) continue;
            // Elipse ajustada al cuerpo, cabeza y alas del sprite.
            float dx=(x-p.x)/23.f, dy=(y-p.y)/15.f;
            float d=dx*dx+dy*dy;
            if(d<=1.f && d<mejor){ mejor=d; elegido=i; }
        }
        if(elegido>=0){ auto& p=patos[elegido]; p.estado=EstadoPato::Cayendo;
            p.caida=0; p.vy=0; ++aciertos; ++aciertosRonda; eventos_|=Acierto; }
        if(municion==0 || aciertosRonda==2) cerrarVuelo();
    }
    void update(float dt)
    {
        if(fase==Fase::Portada || fase==Fase::Resultado || dt<=0) return;
        // El adaptador SFML suministra pasos fijos de 1/120 s.
        tiempo+=dt; total+=dt;
        switch(fase){
        case Fase::Busqueda:
            if(tiempo>=1.45f){ fase=Fase::Vuelo; tiempo=0; eventos_|=Aleteo; }
            break;
        case Fase::Vuelo:
            restante=std::max(0.f,restante-dt);
            for(auto& p:patos){
                if(p.estado==EstadoPato::Volando) mover(p,dt);
                else animarSalida(p,dt);
            }
            if(restante<=0) cerrarVuelo();
            break;
        case Fase::Salida:
            for(auto& p:patos) animarSalida(p,dt);
            if(tiempo>=1.35f){
                for(auto& p:patos) p.estado=p.estado==EstadoPato::Cayendo||p.estado==EstadoPato::Recogido?EstadoPato::Recogido:EstadoPato::Escapado;
                fase=Fase::Perro; tiempo=0; eventos_|=(aciertosRonda?Recoge:Risa);
            }
            break;
        case Fase::Perro:
            if(tiempo>=1.85f){
                if(ronda==RONDAS){ fase=Fase::Resultado; tiempo=0; eventos_|=(gano()?Victoria:Derrota); }
                else nuevaRonda();
            }
            break;
        default: break;
        }
    }
private:
    std::mt19937 rng_;
    unsigned eventos_=0;
    float azar(float a,float b){return std::uniform_real_distribution<float>(a,b)(rng_);}
    void nuevaRonda()
    {
        ++ronda; aciertosRonda=0; municion=TIROS; restante=DURACION;
        fase=Fase::Busqueda; tiempo=0; eventos_|=Ladrido;
        for(int i=0;i<2;++i){
            auto& p=patos[i]; p=Pato{};
            p.x=i==0?azar(86,218):azar(422,554); p.y=azar(185,244);
            float rapidez=75.f+15.f*(ronda-1);
            p.vx=(i==0?1.f:-1.f)*rapidez*azar(.85f,1.15f);
            p.vy=-rapidez*azar(.45f,.8f); p.giro=azar(.5f,1.1f);
        }
    }
    void mover(Pato& p,float dt)
    {
        p.giro-=dt;
        if(p.giro<=0){
            float rapidez=75.f+15.f*(ronda-1);
            p.vy=azar(-.95f,.95f)*rapidez;
            if(std::abs(p.vy)<22) p.vy=p.vy<0?-22:22;
            if(azar(0,1)<.30f) p.vx=-p.vx;
            p.giro=azar(.50f,1.05f);
        }
        p.x+=p.vx*dt; p.y+=p.vy*dt;
        if(p.x<38){p.x=38;p.vx=std::abs(p.vx);}
        if(p.x>602){p.x=602;p.vx=-std::abs(p.vx);}
        if(p.y<68){p.y=68;p.vy=std::abs(p.vy);}
        if(p.y>258){p.y=258;p.vy=-std::abs(p.vy);}
    }
    void cerrarVuelo()
    {
        fase=Fase::Salida; tiempo=0;
        bool huyeron=false;
        for(auto& p:patos) if(p.estado==EstadoPato::Volando){p.estado=EstadoPato::Huyendo;p.vy=-245;huyeron=true;}
        if(huyeron) eventos_|=Escape;
    }
    void animarSalida(Pato& p,float dt)
    {
        if(p.estado==EstadoPato::Cayendo){
            p.caida+=dt;
            if(p.caida>.17f){p.vy+=480.f*dt;p.y+=p.vy*dt;}
            if(p.y>=286) p.estado=EstadoPato::Recogido;
        }else if(p.estado==EstadoPato::Huyendo){
            p.y+=p.vy*dt; p.x=std::clamp(p.x+p.vx*.35f*dt,38.f,602.f);
            if(p.y<26) p.estado=EstadoPato::Escapado;
        }
    }
};
