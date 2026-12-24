// Las conversiones hechas: una carpeta cada una, con lo que se ha corregido en ella.
#pragma once
#include "Edicion.h"

/** Lo que hace falta para enseñar una sin abrirla. Va junto al resultado, en sesion.json; las correcciones, en correcciones.dat. */
struct Sesion
{
    juce::File carpeta, audio;                                 // el audio puede no existir ya
    juce::Time cuando;
    juce::String modo { "auto" };
    double duracion = 0.0;
    struct Pista { juce::String nombre, instrumento; bool bateria = false; int notas = 0; };
    std::vector<Pista> pistas;                                 // las que se ven
    int cambios = 0;                                           // notas corregidas
    bool pistasCambiadas = false;
    double tempo = 0.0, tempoUsado = 0.0;                      // los ajustes con los que se dejó
    int bend = 2, division = 0;
    double fuerza = 1.0;
    juce::int64 ocupa = 0;                                     // en bytes, con todo lo suyo

    juce::File resultado() const { return carpeta.getChildFile ("resultado.json"); }
    int notas() const { int n = 0; for (const auto& p : pistas) n += p.notas; return n; }
    /** Las anteriores a la 0.8 no llevan sesion.json: sale del resultado y se deja escrito. Nada si la carpeta no es una conversión terminada. */
    static std::optional<Sesion> leer (const juce::File& carpeta);
    static juce::ValueTree correcciones (const juce::File& carpeta);   // las escritas; sin nada dentro si no hay
    static juce::ValueTree correcciones (const Resultado& detectado, const Resultado& actual);
    void contar (const Resultado&);                            // pistas y duración
    bool escribir (const Resultado& detectado, const Resultado& actual, int cambiadas);
    bool escribirFicha() const;
};

/** Escribe las correcciones un momento después de la última, en otro hilo. */
class Autoguardado final : private juce::Thread
{
public:
    Autoguardado() : juce::Thread ("WAVIDI: guardar") {}
    ~Autoguardado() override { acabar(); signalThreadShouldExit(); notify(); stopThread (5000); }
    struct Nota { Sesion sesion; std::shared_ptr<const Resultado> detectado, actual; int cambiadas = 0; };
    void apuntar (Nota);
    bool acabar();                                             // lo que falte, ya. Falso si lo último no se ha podido escribir
    static constexpr int espera = 1500;

private:
    void run() override;
    juce::CriticalSection cerrojo, escribiendo;
    std::optional<Nota> pendiente;                             // con el primero
    juce::uint32 desde = 0;
    bool bien = true;                                          // con el segundo
};

/** La lista de las hechas, que se lee en otro hilo. */
class Sesiones final : private juce::Thread
{
public:
    Sesiones() : juce::Thread ("WAVIDI: recientes") {}
    ~Sesiones() override { signalThreadShouldExit(); notify(); stopThread (10000); }
    static juce::File carpeta();                               // donde están todas
    /** El resultado de una guardada con esa ruta en otro ordenador, o con otro usuario, si su carpeta está entre las de aquí. */
    static juce::File laDeAqui (const juce::String& ruta);
    void mirar();                                              // las vuelve a leer
    std::vector<Sesion> lista() const { const juce::ScopedLock l (cerrojo); return hechas; }   // la última, primero
    int version() const { return cuenta.load(); }              // cambia con la lista
    bool mirando() const { return pedidas.load() != leidas.load(); }
    /** A la papelera de Windows, de donde se puede recuperar. Falso si no se ha podido: por ejemplo, si está abierta en otra pista. */
    static bool aPapelera (const Sesion&);
    static std::function<bool (const juce::File&)> papelera;   // las pruebas ponen otra

private:
    void run() override;
    juce::CriticalSection cerrojo;
    std::vector<Sesion> hechas;
    std::atomic<int> cuenta { 0 }, pedidas { 0 }, leidas { 0 };
};
