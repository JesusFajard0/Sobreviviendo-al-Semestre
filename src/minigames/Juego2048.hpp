#pragma once
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "minigames/Minijuego.hpp"
#include "minigames/Juego2048Logica.hpp"

// PC 3: puzzle 2048. Vista logica 640 x 360.
class Juego2048 : public Minijuego
{
    using L=Juego2048Logica;
    using D=L::Direccion;
    using K=sf::Keyboard::Key;
    enum class Fase { Portada, Jugando, Resultado };
    enum Audio { Inicio, Deslizar, Fusion, Grande, Meta, Especial, Derrota, Menu };
    struct Particula {sf::Vector2f p,v;float vida,total,tam;sf::Color color;};
public:
    Juego2048(StateStack* pila,const sf::Font& fuente,AlTerminar alTerminar)
        :Minijuego(pila,"pc_prueba_3",std::move(alTerminar)),fuente_(fuente)
    {
        const std::string base="assets/audio/minijuegos/juego2048/";
        const std::array<const char*,8> nombres{{"inicio.wav","deslizar.wav","fusion.wav","fusion_grande.wav","meta.wav","especial.wav","derrota.wav","menu.wav"}};
        for(std::size_t i=0;i<nombres.size();++i){
            if(!buffers_[i].loadFromFile(base+nombres[i]))continue;
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i]=std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i]=std::make_unique<sf::Sound>();sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i==Deslizar?24.f:45.f);
        }
        musicaLista_=musica_.openFromFile(base+"ambiente.ogg");
        if(musicaLista_){
#if SFML_VERSION_MAJOR >= 3
            musica_.setLooping(true);
#else
            musica_.setLoop(true);
#endif
            musica_.setVolume(23.f);
        }
        logica_.iniciar();
    }
    void handleEvent(const sf::Event& e) override {
#if SFML_VERSION_MAJOR >= 3
        if(e.is<sf::Event::FocusLost>()){perderFoco();return;}
        if(const auto* k=e.getIf<sf::Event::KeyPressed>())tecla(k->code);
        if(const auto* k=e.getIf<sf::Event::KeyReleased>())soltar(k->code);
#else
        if(e.type==sf::Event::LostFocus){perderFoco();return;}
        if(e.type==sf::Event::KeyPressed)tecla(e.key.code);
        if(e.type==sf::Event::KeyReleased)soltar(e.key.code);
#endif
    }
    void update(float dt) override {
        if(reportado_||pausa_)return;
        dt=std::clamp(dt,0.f,.08f);
        reloj_+=dt;
        transicion_=std::min(1.f,transicion_+dt*4.f);
        aviso_=std::max(0.f,aviso_-dt);
        puntosVista_+= (logica_.puntos()-puntosVista_)*std::min(1.f,dt*13.f);
        for(auto& p:particulas_){p.p+=p.v*dt;p.v.y+=65.f*dt;p.vida-=dt;}
        particulas_.erase(std::remove_if(particulas_.begin(),particulas_.end(),[](const Particula& p){return p.vida<=0;}),particulas_.end());
        if(fase_!=Fase::Jugando)return;
        if(animando_){
            float antes=anim_;anim_+=dt;
            if(antes<DESLIZAR && anim_>=DESLIZAR) impacto();
            if(anim_>=DURACION){
                animando_=false;
                if(logica_.mejor()>=L::META_ESPECIAL||logica_.sinMovimientos()){
                    terminar();return;
                }
                if(pendiente_){auto d=*pendiente_;pendiente_.reset();mover(d);}
            }
        }
    }
    void draw(sf::RenderWindow& v) override {
        caja(v,0,0,640,360,sf::Color(250,248,239));
        redonda(v,23,24,320,320,9,sf::Color(224,215,201));
        redonda(v,20,20,320,320,9,sf::Color(187,173,160));
        for(int i=0;i<16;++i){auto p=pos(i);redonda(v,p.x,p.y,70,70,5,sf::Color(205,193,180));}
        if(animando_&&anim_<DESLIZAR){
            float t=std::clamp(anim_/DESLIZAR,0.f,1.f);t=t*t*(3-2*t);
            for(int i=0;i<ultimo_.cantidad;++i){auto a=ultimo_.trayectos[i];auto p=pos(a.origen),q=pos(a.destino);ficha(v,a.valor,p+(q-p)*t);}
        }else{
            for(int i=0;i<16;++i){int n=logica_.tablero()[i];if(!n)continue;
                float escala=1.f, alfa=1.f;
                if(animando_){float t=std::clamp((anim_-DESLIZAR)/(DURACION-DESLIZAR),0.f,1.f);
                    if(i==ultimo_.nueva){escala=.35f+.65f*t;alfa=t;}
                    else if(ultimo_.fusion[i])escala=1.f+.09f*std::sin(t*PI);
                }
                ficha(v,n,pos(i),escala,alfa);
            }
        }
        panelLateral(v);
        for(const auto& p:particulas_){sf::Color c=p.color;c.a=static_cast<std::uint8_t>(255*std::clamp(p.vida/p.total,0.f,1.f));caja(v,p.p.x,p.p.y,p.tam,p.tam,c);}
        if(fase_==Fase::Portada)overlay(v,"2048","Combina fichas del mismo valor.","Alcanza 256 para completar la actividad.","ESPACIO / ENTER  -  COMENZAR");
        else if(pausa_)overlay(v,"PAUSA","Toma tu tiempo.","Tu tablero sigue intacto.","P / ESPACIO  -  CONTINUAR");
        else if(fase_==Fase::Resultado){
            const bool especial=logica_.mejor()>=L::META_ESPECIAL;
            overlay(v,especial?"2048!":(logica_.gano()?"OBJETIVO CUMPLIDO":"FIN DE PARTIDA"),
                "Mejor ficha: "+std::to_string(logica_.mejor())+"    Puntos: "+std::to_string(logica_.puntos()),
                logica_.gano()?"Has completado la actividad.":"No quedan movimientos posibles.","ENTER / ESPACIO  -  VOLVER");
        }
    }
private:
    static constexpr float PI=3.14159265f, DESLIZAR=.12f,DURACION=.27f;
    const sf::Font& fuente_;
    L logica_;
    L::Movimiento ultimo_;
    Fase fase_=Fase::Portada;
    std::array<sf::SoundBuffer,8> buffers_;
    std::array<std::unique_ptr<sf::Sound>,8> sonidos_;
    sf::Music musica_;
    bool musicaLista_=false,pausa_=false,reportado_=false,animando_=false;
    bool pPulsada_=false,confirmPulsada_=false;
    float anim_=0,reloj_=0,aviso_=0,puntosVista_=0,transicion_=0;
    std::optional<D> pendiente_;
    std::vector<Particula> particulas_;
    std::mt19937 rng_{std::random_device{}()};
    static sf::Color tinta(){return sf::Color(103,94,84);}
    static sf::Color suave(){return sf::Color(135,119,105);}
    static sf::Color papel(){return sf::Color(255,251,241);}
    static sf::Vector2f pos(int i){return {29.f+77.f*(i%4),29.f+77.f*(i/4)};}
    void sonido(Audio a){if(sonidos_[a])sonidos_[a]->play();}
    void empezar(){logica_.iniciar();fase_=Fase::Jugando;transicion_=0;sonido(Inicio);if(musicaLista_)musica_.play();}
    void cambiarPausa(bool p){if(fase_!=Fase::Jugando||pausa_==p)return;pausa_=p;pendiente_.reset();sonido(Menu);if(musicaLista_){if(p)musica_.pause();else musica_.play();}}
    void perderFoco(){pPulsada_=confirmPulsada_=false;cambiarPausa(true);}
    void soltar(K k){if(k==K::P)pPulsada_=false;if(k==K::Enter||k==K::Space)confirmPulsada_=false;}
    void tecla(K k){
        if(reportado_)return;
        if(k==K::Escape){
            if(fase_==Fase::Resultado||logica_.gano()){confirmar();return;}
            if(!puedeCancelarConEscape())return;
            reportado_=true;musica_.stop();finalizar(EstadoMinijuego::Cancelado,logica_.nota());
            return;
        }
        if(k==K::P){if(!pPulsada_){pPulsada_=true;cambiarPausa(!pausa_);}return;}
        if(k==K::Enter||k==K::Space){
            if(confirmPulsada_)return;
            confirmPulsada_=true;
            if(fase_==Fase::Portada)empezar();
            else if(fase_==Fase::Resultado)confirmar();
            else if(pausa_)cambiarPausa(false);
            else if(k==K::Enter&&logica_.gano())terminar();
            return;
        }
        if(fase_!=Fase::Jugando||pausa_)return;
        std::optional<D> d;
        if(k==K::Left||k==K::A)d=D::Izquierda;
        if(k==K::Right||k==K::D)d=D::Derecha;
        if(k==K::Up||k==K::W)d=D::Arriba;
        if(k==K::Down||k==K::S)d=D::Abajo;
        if(d){if(animando_)pendiente_=d;else mover(*d);}
    }
    void mover(D d){
        bool antes=logica_.gano();ultimo_=logica_.mover(d);
        if(!ultimo_.cambio){if(logica_.sinMovimientos())terminar();return;}
        anim_=0;animando_=true;sonido(Deslizar);
        if(!antes&&logica_.gano())aviso_=3.f;
    }
    void impacto(){
        int mayor=0;
        for(int i=0;i<16;++i)if(ultimo_.fusion[i]){int n=ultimo_.despuesFusion[i];mayor=std::max(mayor,n);auto p=pos(i);p.x+=35;p.y+=35;emitir(p,n>=128?15:5,colorFicha(n));}
        if(mayor>=L::META_ESPECIAL){sonido(Especial);celebrar(80);}
        else if(mayor>=L::META&&aviso_>2.6f){sonido(Meta);celebrar(46);}
        else if(mayor>=64)sonido(Grande);else if(mayor)sonido(Fusion);
    }
    void terminar(){if(fase_==Fase::Resultado)return;fase_=Fase::Resultado;pausa_=false;animando_=false;pendiente_.reset();transicion_=0;musica_.stop();if(!logica_.gano())sonido(Derrota);else if(logica_.mejor()<L::META_ESPECIAL)sonido(Meta);}
    void confirmar(){if(reportado_)return;reportado_=true;musica_.stop();finalizar(logica_.gano()?EstadoMinijuego::Completado:EstadoMinijuego::Fallido,logica_.nota());}
    float azar(float a,float b){return std::uniform_real_distribution<float>(a,b)(rng_);}
    void emitir(sf::Vector2f p,int n,sf::Color c){for(int i=0;i<n&&particulas_.size()<160;++i){float ang=azar(0,2*PI),vel=azar(30,95),vida=azar(.25f,.7f);particulas_.push_back({p,{std::cos(ang)*vel,std::sin(ang)*vel-18},vida,vida,azar(2,4),c});}}
    void celebrar(int n){for(int i=0;i<n;++i)emitir({azar(30,600),azar(55,170)},1,i%2?sf::Color(216,170,66):sf::Color(139,172,138));}
    static sf::Color colorFicha(int n){switch(n){case 2:return {238,228,218};case 4:return {237,224,200};case 8:return {242,177,121};case 16:return {245,149,99};case 32:return {246,124,95};case 64:return {246,94,59};case 128:return {237,207,114};case 256:return {237,204,97};case 512:return {237,200,80};case 1024:return {237,197,63};case 2048:return {237,194,46};default:return {60,58,50};}}
    static void caja(sf::RenderWindow& v,float x,float y,float w,float h,sf::Color c){if(w<=0||h<=0)return;sf::RectangleShape s({w,h});s.setPosition({x,y});s.setFillColor(c);v.draw(s);}
    static void redonda(sf::RenderWindow& v,float x,float y,float w,float h,float r,sf::Color c){
        if(w<=0||h<=0)return;
        r=std::min({r,w/2,h/2});
        sf::ConvexShape s(28);int k=0;
        const std::array<sf::Vector2f,4> centros{{{w-r,r},{w-r,h-r},{r,h-r},{r,r}}};
        for(int q=0;q<4;++q)for(int i=0;i<7;++i){float a=(-.5f+q*.5f+i/12.f)*PI;s.setPoint(k++,{centros[q].x+r*std::cos(a),centros[q].y+r*std::sin(a)});}
        s.setPosition({x,y});s.setFillColor(c);v.draw(s);
    }
    void texto(sf::RenderWindow& v,const std::string& s,unsigned tam,float x,float y,sf::Color c,bool centrado=false,bool negrita=false){
#if SFML_VERSION_MAJOR >= 3
        sf::Text t(fuente_,s,tam);
#else
        sf::Text t(s,fuente_,tam);
#endif
        if(negrita)t.setStyle(sf::Text::Bold);
        auto b=t.getLocalBounds();
#if SFML_VERSION_MAJOR >= 3
        t.setOrigin({b.position.x+(centrado?b.size.x/2:0),b.position.y+b.size.y/2});
#else
        t.setOrigin({b.left+(centrado?b.width/2:0),b.top+b.height/2});
#endif
        t.setPosition({x,y});t.setFillColor(c);v.draw(t);
    }
    void ficha(sf::RenderWindow& v,int n,sf::Vector2f p,float escala=1,float alfa=1){
        float lado=70*escala; p.x+=(70-lado)/2;p.y+=(70-lado)/2;
        auto c=colorFicha(n);c.a=static_cast<std::uint8_t>(255*alfa);
        redonda(v,p.x,p.y,lado,lado,5,c);
        auto fg=n<=4?tinta():papel();fg.a=c.a;
        unsigned tam=static_cast<unsigned>(std::max(8.f,(n>=1000?22.f:n>=100?27.f:35.f)*escala));
        texto(v,std::to_string(n),tam,p.x+lado/2,p.y+lado/2,fg,true,true);
    }
    void panelLateral(sf::RenderWindow& v){
        texto(v,"2048",43,367,43,tinta(),false,true);texto(v,"DESAFIO DE LOGICA",12,369,72,suave());
        redonda(v,368,91,119,53,6,sf::Color(187,173,160));redonda(v,495,91,125,53,6,sf::Color(187,173,160));
        texto(v,"PUNTUACION",11,427.5f,104,papel(),true,true);texto(v,"MEJOR FICHA",11,557.5f,104,papel(),true,true);
        texto(v,std::to_string(static_cast<int>(std::lround(puntosVista_))),23,427.5f,127,papel(),true,true);texto(v,std::to_string(logica_.mejor()),23,557.5f,127,papel(),true,true);
        redonda(v,368,155,252,79,6,sf::Color(238,228,218));
        texto(v,logica_.gano()?"OBJETIVO CUMPLIDO":"OBJETIVO DE LA ACTIVIDAD",11,380,168,tinta(),false,true);
        texto(v,std::to_string(logica_.mejor())+" / "+std::to_string(logica_.gano()?L::META_ESPECIAL:L::META),21,380,190,tinta(),false,true);
        float f=std::min(1.f,logica_.mejor()/static_cast<float>(logica_.gano()?L::META_ESPECIAL:L::META));
        redonda(v,380,207,228,7,3,sf::Color(213,200,186));redonda(v,380,207,228*f,7,3,sf::Color(209,164,63));
        texto(v,logica_.gano()?"ENTER: terminar con exito":"Alcanza 256 para ganar",10,380,224,tinta());
        texto(v,"CONTROLES",12,369,251,tinta(),false,true);
        texto(v,"Flechas / WASD: mover fichas",12,369,269,tinta());
        texto(v,puedeCancelarConEscape()?"P: pausa     ESC: salir":"P: pausa",12,369,287,tinta());
        texto(v,"Movimientos: "+std::to_string(logica_.movimientos()),11,369,307,suave());
        if(aviso_>0){redonda(v,368,320,252,25,5,sf::Color(225,199,123));texto(v,"META 256 CONSEGUIDA!",12,494,332,tinta(),true,true);}
        else texto(v,logica_.gano()?"Sigue jugando hasta 2048 si quieres.":"Cada movimiento cuenta.",10,369,335,suave());
    }
    void overlay(sf::RenderWindow& v,const std::string& titulo,const std::string& a,const std::string& b,const std::string& c){
        float t=pausa_?1.f:transicion_;caja(v,0,0,640,360,sf::Color(103,94,84,static_cast<std::uint8_t>(115*t)));
        redonda(v,103,95,434,178,12,sf::Color(119,105,89,120));redonda(v,99,90,434,178,12,papel());
        texto(v,titulo,30,316,123,tinta(),true,true);texto(v,a,15,316,160,tinta(),true);texto(v,b,13,316,184,suave(),true);
        redonda(v,145,210,342,35,6,sf::Color(187,145,79));texto(v,c,13,316,227,papel(),true,true);
    }
};