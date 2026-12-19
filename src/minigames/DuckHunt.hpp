#pragma once
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include "minigames/Minijuego.hpp"
#include "minigames/DuckHuntLogica.hpp"

// PC 2: arcade de patos. Vista logica de 640 x 360.
class DuckHunt : public Minijuego
{
    using L=DuckHuntLogica;
    using F=L::Fase;
    using E=L::EstadoPato;
public:
    DuckHunt(StateStack* pila,const sf::Font& fuente,AlTerminar alTerminar)
        : Minijuego(pila,"pc_prueba_2",std::move(alTerminar)),fuente_(fuente)
    {
        const std::array<const char*,15> archivos{{"campo.png","cesped.png","pato_0.png","pato_1.png","pato_2.png","pato_caida.png","perro_paso_0.png","perro_paso_1.png","perro_salto.png","perro_risa_0.png","perro_risa_1.png","perro_uno.png","perro_dos.png","crt.png","pato_caida_1.png"}};
        for(std::size_t i=0;i<archivos.size();++i){
            cargado_[i]=texturas_[i].loadFromFile(std::string("assets/minijuegos/duck_hunt/")+archivos[i]);
            if(cargado_[i])texturas_[i].setSmooth(false);
        }
        const std::array<const char*,10> audios{{"inicio.wav","aleteo.wav","disparo.wav","acierto.wav","escape.wav","recoge.wav","risa.wav","victoria.wav","derrota.wav","ladrido.wav"}};
        for(std::size_t i=0;i<audios.size();++i){
            if(!buffers_[i].loadFromFile(std::string("assets/audio/minijuegos/duck_hunt/")+audios[i]))continue;
#if SFML_VERSION_MAJOR >= 3
            sonidos_[i]=std::make_unique<sf::Sound>(buffers_[i]);
#else
            sonidos_[i]=std::make_unique<sf::Sound>(); sonidos_[i]->setBuffer(buffers_[i]);
#endif
            sonidos_[i]->setVolume(i==2?38.f:48.f);
        }
    }
    void handleEvent(const sf::Event& evento) override
    {
#if SFML_VERSION_MAJOR >= 3
        if(evento.is<sf::Event::FocusLost>()){ perderFoco();return; }
        if(const auto* k=evento.getIf<sf::Event::KeyPressed>())tecla(k->code);
        if(const auto* k=evento.getIf<sf::Event::KeyReleased>())if(k->code==sf::Keyboard::Key::P)pPresionada_=false;
        if(const auto* m=evento.getIf<sf::Event::MouseButtonPressed>())
            if(m->button==sf::Mouse::Button::Left) clic(m->position);
#else
        if(evento.type==sf::Event::LostFocus){perderFoco();return;}
        if(evento.type==sf::Event::KeyPressed)tecla(evento.key.code);
        if(evento.type==sf::Event::KeyReleased && evento.key.code==sf::Keyboard::Key::P)pPresionada_=false;
        if(evento.type==sf::Event::MouseButtonPressed && evento.mouseButton.button==sf::Mouse::Left)
            clic({evento.mouseButton.x,evento.mouseButton.y});
#endif
    }
    void update(float dt) override
    {
        if(pausa_||reportado_)return;
        dt=std::clamp(dt,0.f,.10f);
        destello_=std::max(0.f,destello_-dt); marca_=std::max(0.f,marca_-dt);
        acumulado_+=dt;
        while(acumulado_>=PASO){acumulado_-=PASO;logica_.update(PASO);}
        procesarSonidos();
    }
    void draw(sf::RenderWindow& v) override
    {
        ventana_=&v; vista_=v.getView();
        caja(v,0,0,640,360,sf::Color(16,28,34));
        if(cargado_[0]) sprite(v,0,320,180);
        else {caja(v,12,48,616,234,sf::Color(109,192,216));caja(v,12,255,616,53,sf::Color(71,139,59));}
        if(logica_.fase==F::Busqueda) dibujarBusqueda(v);
        if(logica_.fase==F::Vuelo||logica_.fase==F::Salida){
            for(const auto& p:logica_.patos){
                if(p.estado==E::Recogido||p.estado==E::Escapado)continue;
                const int frame=p.estado==E::Cayendo?(p.caida<.17f?5:14):2+(static_cast<int>(logica_.total*12+(p.x>320?1:0))%3);
                if(cargado_[frame])sprite(v,frame,p.x,p.y,p.vx<0);
                else {caja(v,p.x-15,p.y-8,30,16,sf::Color(50,45,37));caja(v,p.x+9,p.y-9,12,8,sf::Color(42,104,71));}
            }
        }
        if(logica_.fase==F::Perro)dibujarPerro(v);
        if(cargado_[1])sprite(v,1,320,180);
        // HUD opaco: tambien recorta los sprites cuando salen del campo.
        caja(v,12,8,616,39,oscuro());caja(v,12,47,616,2,sf::Color(226,193,110));
        caja(v,12,284,616,67,oscuro());caja(v,12,284,616,2,sf::Color(226,193,110));
        texto(v,"DUCK HUNT",22,92,27,crema());
        texto(v,"RONDA "+std::to_string(std::max(1,logica_.ronda))+"/5",13,242,26,crema());
        texto(v,"PUNTOS "+std::to_string(logica_.aciertos*100),13,383,26,crema());
        texto(v,"META 7/10",13,553,26,crema());
        texto(v,"MUNICION",11,73,298,crema());
        for(int i=0;i<3;++i){float x=38+i*26;
            caja(v,x,309,12,18,i<logica_.municion?sf::Color(224,179,73):sf::Color(56,69,68));
            caja(v,x,309,12,4,i<logica_.municion?crema():sf::Color(88,100,98));
            caja(v,x,323,12,4,sf::Color(128,83,53));}
        texto(v,"PATOS  "+std::to_string(logica_.aciertos)+"/10",11,298,298,crema());
        for(int i=0;i<10;++i){
            const int hechos=logica_.fase==F::Resultado?10:(logica_.fase==F::Portada?0:(logica_.ronda-1)*2+(logica_.fase==F::Perro?2:0));
            sf::Color c=i<logica_.aciertos?sf::Color(137,217,108):(i<hechos?sf::Color(175,87,70):sf::Color(58,77,72));
            caja(v,180+i*24,310,20,15,c);caja(v,182+i*24,312,16,2,sf::Color(255,255,255,65));}
        texto(v,"TIEMPO",11,539,298,crema());
        caja(v,468,310,142,15,sf::Color(53,69,68));
        const float f=std::clamp(logica_.restante/L::DURACION,0.f,1.f);
        caja(v,470,312,138*f,11,f<.25f?sf::Color(222,105,67):sf::Color(148,200,104));
        texto(v,puedeCancelarConEscape()
                  ? "CLIC: DISPARAR   |   P: PAUSA   |   ESC: SALIR"
                  : "CLIC: DISPARAR   |   P: PAUSA",
              10,320,340,crema());
        if(logica_.fase==F::Vuelo||logica_.fase==F::Salida){
            if(destello_>0)caja(v,12,49,616,233,sf::Color(255,245,207,static_cast<std::uint8_t>(100*destello_/.08f)));
            if(marca_>0) mira(v,ultimoTiro_,acierto_?sf::Color(245,223,100):sf::Color(240,108,79),12.f);
            sf::Vector2f m=v.mapPixelToCoords(sf::Mouse::getPosition(v),vista_);
            if(logica_.fase==F::Vuelo&&enCampo(m)&&!pausa_)mira(v,m,sf::Color(255,255,236),9.f);
        }
        if(logica_.fase==F::Busqueda) aviso(v,"RONDA "+std::to_string(logica_.ronda)+"  /  PREPARATE");
        if(logica_.fase==F::Salida) aviso(v,logica_.aciertosRonda==2?"DOBLE ACIERTO!":(logica_.municion==0?"SIN MUNICION":"TIEMPO AGOTADO"));
        if(logica_.fase==F::Perro) aviso(v,logica_.aciertosRonda==2?"EXCELENTE!":(logica_.aciertosRonda==1?"UN PATO!":"JA JA JA!"));
        if(logica_.fase==F::Portada)panel(v,"DUCK HUNT","5 rondas - 2 patos - 3 disparos","Acierta 7 de 10 para ganar","ESPACIO / ENTER para comenzar");
        else if(pausa_)panel(v,"PAUSA","Partida detenida","P o ESPACIO para continuar",
                             puedeCancelarConEscape()?"ESC para cancelar":"");
        else if(logica_.fase==F::Resultado)panel(v,logica_.gano()?"VICTORIA!":"FIN DE PARTIDA",std::to_string(logica_.aciertos)+" de 10 patos acertados",logica_.gano()?"Objetivo conseguido":"Necesitabas al menos 7", "ESPACIO / ENTER para volver");
        if(cargado_[13])sprite(v,13,320,180);
    }
private:
    static constexpr float PASO=1.f/120.f;
    const sf::Font& fuente_;
    L logica_;
    std::array<sf::Texture,15> texturas_;
    std::array<bool,15> cargado_{};
    std::array<sf::SoundBuffer,10> buffers_;
    std::array<std::unique_ptr<sf::Sound>,10> sonidos_;
    sf::RenderWindow* ventana_=nullptr;
    sf::View vista_;
    float acumulado_=0, destello_=0, marca_=0;
    sf::Vector2f ultimoTiro_{0,0};
    bool pausa_=false, pPresionada_=false, reportado_=false, acierto_=false;
    static sf::Color oscuro(){return sf::Color(21,36,40);}
    static sf::Color crema(){return sf::Color(247,230,178);}
    static bool enCampo(sf::Vector2f m){return m.x>=12&&m.x<=628&&m.y>=49&&m.y<=282;}
    void procesarSonidos(){unsigned ev=logica_.tomarEventos();for(std::size_t i=0;i<sonidos_.size();++i)if((ev&(1u<<i))&&sonidos_[i])sonidos_[i]->play();}
    void detenerSonidos(){for(auto& s:sonidos_)if(s)s->stop();}
    void perderFoco(){pPresionada_=false;if(logica_.fase!=F::Portada&&logica_.fase!=F::Resultado){pausa_=true;acumulado_=0;}}
    void tecla(sf::Keyboard::Key k)
    {
        using K=sf::Keyboard::Key;
        if(reportado_)return;
        if(k==K::Escape){
            if(logica_.fase==F::Resultado){confirmar();return;}
            if(!puedeCancelarConEscape())return;
            reportado_=true;detenerSonidos();finalizar(EstadoMinijuego::Cancelado,logica_.nota());return;
        }
        if(k==K::P&&!pPresionada_){pPresionada_=true;if(logica_.fase!=F::Portada&&logica_.fase!=F::Resultado){pausa_=!pausa_;acumulado_=0;}return;}
        if(k!=K::Enter&&k!=K::Space)return;
        if(pausa_){pausa_=false;return;}
        if(logica_.fase==F::Portada){logica_.empezar();procesarSonidos();}
        else if(logica_.fase==F::Resultado)confirmar();
    }
    void confirmar(){if(reportado_)return;reportado_=true;detenerSonidos();finalizar(logica_.gano()?EstadoMinijuego::Completado:EstadoMinijuego::Fallido,logica_.nota());}
    void clic(sf::Vector2i pixel)
    {
        if(!ventana_||pausa_||reportado_||logica_.fase!=F::Vuelo)return;
        const auto p=ventana_->mapPixelToCoords(pixel,vista_);
        if(!enCampo(p))return;
        const int antes=logica_.aciertos, tiros=logica_.municion;
        logica_.disparar(p.x,p.y);
        if(tiros!=logica_.municion){ultimoTiro_=p;destello_=.08f;marca_=.2f;acierto_=antes!=logica_.aciertos;procesarSonidos();}
    }
    static void caja(sf::RenderWindow& v,float x,float y,float w,float h,sf::Color c){sf::RectangleShape r({w,h});r.setPosition({x,y});r.setFillColor(c);v.draw(r);}
    void texto(sf::RenderWindow& v,const std::string& s,unsigned tam,float x,float y,sf::Color c)
    {
#if SFML_VERSION_MAJOR >= 3
        sf::Text t(fuente_,s,tam);
#else
        sf::Text t(s,fuente_,tam);
#endif
        const auto b=t.getLocalBounds();
#if SFML_VERSION_MAJOR >= 3
        t.setOrigin({b.position.x+b.size.x/2,b.position.y+b.size.y/2});
#else
        t.setOrigin({b.left+b.width/2,b.top+b.height/2});
#endif
        t.setPosition({x,y});t.setFillColor(c);v.draw(t);
    }
    void sprite(sf::RenderWindow& v,int i,float x,float y,bool espejo=false)
    {
        if(!cargado_[i])return;
        sf::Sprite s(texturas_[i]);const auto size=texturas_[i].getSize();
        s.setOrigin({size.x*.5f,size.y*.5f});s.setPosition({std::round(x),std::round(y)});
        if(espejo)s.setScale({-1.f,1.f});
        v.draw(s);
    }
    void dibujarBusqueda(sf::RenderWindow& v)
    {
        float t=logica_.tiempo;
        if(t<.95f){sprite(v,6+static_cast<int>(t*8)%2,105+215*t,265);}
        else {float u=std::clamp((t-.95f)/.5f,0.f,1.f);sprite(v,8,310,265-54*std::sin(u*3.14159265f)+30*u);}
    }
    void dibujarPerro(sf::RenderWindow& v)
    {
        float t=logica_.tiempo;
        float subida=std::min({1.f,t/.24f,(1.85f-t)/.30f});
        float y=318-69*std::max(0.f,subida);
        int frame=logica_.aciertosRonda==0?9+static_cast<int>(t*7)%2:(logica_.aciertosRonda==1?11:12);
        if(cargado_[frame])sprite(v,frame,320,y);
        else {caja(v,294,y-18,52,35,sf::Color(175,103,51));texto(v,logica_.aciertosRonda?"BIEN!":"JA JA!",11,320,y,crema());}
    }
    static void mira(sf::RenderWindow& v,sf::Vector2f p,sf::Color c,float radio)
    {
        sf::CircleShape a(radio,24);a.setOrigin({radio,radio});a.setPosition(p);a.setFillColor(sf::Color::Transparent);a.setOutlineThickness(1.f);a.setOutlineColor(c);v.draw(a);
        caja(v,p.x-radio-4,p.y-.5f,6,1,c);caja(v,p.x+radio-2,p.y-.5f,6,1,c);
        caja(v,p.x-.5f,p.y-radio-4,1,6,c);caja(v,p.x-.5f,p.y+radio-2,1,6,c);
    }
    void aviso(sf::RenderWindow& v,const std::string& s){caja(v,196,55,248,23,sf::Color(21,36,40,220));texto(v,s,13,320,66,crema());}
    void panel(sf::RenderWindow& v,const std::string& titulo,const std::string& a,const std::string& b,const std::string& c)
    {
        caja(v,12,49,616,233,sf::Color(11,25,32,115));caja(v,112,83,416,172,sf::Color(9,19,25,190));
        caja(v,108,79,416,172,sf::Color(228,189,106));caja(v,112,83,408,164,oscuro());
        caja(v,120,91,392,148,sf::Color(31,53,57));
        texto(v,titulo,30,316,116,crema());texto(v,a,15,316,158,sf::Color::White);
        texto(v,b,14,316,182,sf::Color(175,222,144));texto(v,c,12,316,222,crema());
    }
};