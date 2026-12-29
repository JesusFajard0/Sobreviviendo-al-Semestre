#pragma once
#include <algorithm>
#include <array>
#include <random>
#include <cstdint>

// Logica independiente de SFML. 0 significa casilla vacia.
class Juego2048Logica
{
public:
    static constexpr int META=256, META_ESPECIAL=2048;
    enum class Direccion { Izquierda, Derecha, Arriba, Abajo };
    using Tablero=std::array<int,16>;
    struct Trayecto { int origen=0, destino=0, valor=0; };
    struct Movimiento {
        bool cambio=false;
        int ganancia=0, nueva=-1, cantidad=0;
        std::array<Trayecto,16> trayectos{};
        std::array<bool,16> fusion{};
        Tablero despuesFusion{};
    };
    explicit Juego2048Logica(unsigned semilla=std::random_device{}()):rng_(semilla){}
    void iniciar(){ tablero_.fill(0); puntos_=0; movimientos_=0; alcanzada_=false; generar(); generar(); }
    const Tablero& tablero() const { return tablero_; }
    int puntos() const {return puntos_;}
    int movimientos() const {return movimientos_;}
    int mejor() const {return *std::max_element(tablero_.begin(),tablero_.end());}
    bool gano() const {return alcanzada_;}
    int nota() const {return gano()?100:std::min(99,mejor()*100/META);}
    bool sinMovimientos() const {
        for(int i=0;i<16;++i){
            if(tablero_[i]==0)return false;
            if(i%4!=3 && tablero_[i]==tablero_[i+1])return false;
            if(i<12 && tablero_[i]==tablero_[i+4])return false;
        }
        return true;
    }
    // Operacion pura: compacta y fusiona una vez por ficha, sin azar.
    static Movimiento calcular(const Tablero& original,Direccion d){
        Movimiento m;
        for(int linea=0;linea<4;++linea){
            std::array<int,4> indices{}, ocupadas{}; int n=0, salida=0;
            for(int j=0;j<4;++j){
                int i=indice(d,linea,j);indices[j]=i;
                if(original[i])ocupadas[n++]=i;
            }
            for(int j=0;j<n;){
                const int a=ocupadas[j++], destino=indices[salida++];
                int valor=original[a];
                m.trayectos[m.cantidad++]={a,destino,valor};
                if(j<n && original[ocupadas[j]]==valor){
                    m.trayectos[m.cantidad++]={ocupadas[j++],destino,valor};
                    valor*=2; m.ganancia+=valor; m.fusion[destino]=true;
                }
                m.despuesFusion[destino]=valor;
            }
        }
        m.cambio=m.despuesFusion!=original;
        return m;
    }
    Movimiento mover(Direccion d){
        Movimiento m=calcular(tablero_,d);
        if(!m.cambio)return m;
        tablero_=m.despuesFusion; puntos_+=m.ganancia; ++movimientos_;
        m.nueva=generar(); alcanzada_=alcanzada_||mejor()>=META;
        return m;
    }
private:
    Tablero tablero_{};
    int puntos_=0,movimientos_=0;
    bool alcanzada_=false;
    std::mt19937 rng_;
    static int indice(Direccion d,int l,int j){
        switch(d){
            case Direccion::Izquierda:return l*4+j;
            case Direccion::Derecha:return l*4+3-j;
            case Direccion::Arriba:return j*4+l;
            case Direccion::Abajo:return (3-j)*4+l;
        }return 0;
    }
    int generar(){
        std::array<int,16> libres{};int n=0;
        for(int i=0;i<16;++i)if(!tablero_[i])libres[n++]=i;
        if(!n)return -1;
        const int i=libres[std::uniform_int_distribution<int>(0,n-1)(rng_)];
        tablero_[i]=std::bernoulli_distribution(.9)(rng_)?2:4;
        return i;
    }
};
