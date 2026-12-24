// Escribe el MIDI a partir de los datos que se ven. Da los mismos eventos que motor/atm/midi.py (AtmTests exportar lo comprueba).
#pragma once
#include "Musica.h"
#include <map>

namespace Exportador
{
/** La rejilla para un tempo escrito a mano: respeta dónde caen los pulsos detectados si van a ese tempo. */
Rejilla conTempo (const Ritmo&, double bpm, double duracion);

/** Cómo se ajusta a la rejilla. Tal como viene, igual que el motor. */
struct Cuantizacion
{
    int division = 0;                                       // partes de cada pulso; 0 = semicorcheas o tresillos, lo que mejor encaje en cada uno
    double fuerza = 1.0;                                    // cuánto se acerca cada nota a su sitio: 1 = del todo
    bool operator== (const Cuantizacion&) const = default;
};
constexpr int divisiones[] { 0, 1, 2, 4, 8, 3, 6 };

/** Partes en que se divide cada pulso que tiene notas. */
std::map<int, int> divisionPorPulso (const std::vector<PistaVista>&, const Rejilla&, const Cuantizacion&);
int pulsoDe (double x);                                     // en qué pulso cuenta una nota: las que se adelantan muy poco, en el siguiente

/** Ajusta los ataques y las duraciones. Devuelve los tiempos en pulsos. */
std::vector<PistaVista> cuantizar (const std::vector<PistaVista>&, const Rejilla&, const Cuantizacion& = {});

constexpr double ligadura = 0.03;                           // si una nota pisa a la siguiente menos que esto, y la siguiente lleva curva, acaba donde ella empieza

struct Opciones
{
    bool cuantizado = false;
    int pista = -1;                                         // -1 = todas
    double bpmProyecto = 0;                                 // 0 = sin DAW: el fiel se escribe al tempo de la rejilla
    int bend = 2;                                           // semitonos
    Cuantizacion cuant {};
};
juce::MidiFile midi (const Resultado&, const Rejilla&, const Opciones&);

/** Lo que hay dentro de un MIDI, leído de sus eventos y puesto en el tiempo del audio. Es lo que se enseña como «lo que se exporta». */
struct PistaLeida
{
    juce::String nombre;
    bool bateria = false;
    std::vector<NotaVista> notas;                           // sin curva
    std::vector<PuntoCurva> bends;                          // cada orden de pitch bend, en semitonos; vale hasta la siguiente
    int rango = 0;                                          // el que declara el archivo, en semitonos; 0 = no lleva pitch bend
};
std::vector<PistaLeida> leer (const juce::MidiFile&, const Rejilla&, bool cuantizado);

/** Una sola pista de un MIDI ya escrito: para resultados viejos, que no guardaban los pulsos. «cual» cuenta solo las que tienen notas. */
juce::MidiFile separar (const juce::MidiFile&, int cual);
}
