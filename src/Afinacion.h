// Qué hace la afinación de cada nota: vibrato, entradas, salidas, deslizamientos y enlaces. Sale solo de las curvas, así que sirve también para resultados viejos
// y se puede rehacer cuando una curva cambia. Las notas no se tocan: un deslizamiento es una nota que se mueve, no una escalera de notas.
#pragma once
#include "Musica.h"

struct Gesto
{
    enum Tipo { vibrato, entrada, salida, desliza, enlace };
    Tipo tipo;
    int nota;                                               // la que lo hace; en un enlace, de la que sale
    double a, b;                                            // principio y final, en segundos
    float valor;                                            // vibrato: cuánto se aparta a cada lado; los demás: cuánto recorre, con su signo. En semitonos
    float hz = 0.0f;                                        // vibrato: ondulaciones por segundo
    int otra = -1;                                          // enlace: la nota a la que llega

    double dura() const { return b - a; }
    /** Un cambio de nota normal al cantar dura menos de una décima; a partir de ahí se oye el recorrido. */
    bool portamento() const { return tipo == enlace && dura() >= 0.12; }
};

struct AfinacionPista
{
    std::vector<Gesto> gestos;                              // por orden de tiempo
    std::vector<float> centro;                              // por nota: a cuánto del tono se sostiene, en semitonos
    bool hay = false;                                       // alguna nota tiene curva

    static AfinacionPista analizar (const PistaVista&);
};

/** Cuántas notas se apartan más de lo que admite ese pitch bend: al exportar se recortan. */
int notasRecortadas (const std::vector<PistaVista>&, int bend);
