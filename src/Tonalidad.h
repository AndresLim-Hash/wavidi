// En qué escala está el proyecto de Live, qué notas quedan fuera y qué tonalidad tiene lo convertido.
#pragma once
#include "Edicion.h"

struct Escala
{
    int tonica = -1, mascara = 0;                           // doce bits desde la tónica
    juce::String tipo {};                                   // como la llama Live; no cuenta para comparar
    bool hay() const { return tonica >= 0 && mascara != 0; }
    bool contiene (int tono) const { return ! hay() || (mascara >> (((tono - tonica) % 12 + 12) % 12) & 1) != 0; }
    juce::String nombre() const;                            // «Sol mayor»
    bool operator== (const Escala& o) const { return tonica == o.tonica && mascara == o.mascara; }
    static constexpr int mayor = 2741, menor = 1453;
};

struct Tonalidad
{
    Escala escala;                                          // sin ella, no hay notas bastantes
    bool clara = false;                                     // se distingue bien de la segunda más parecida

    /** Compara cuánto suena cada nota, sin la batería, con lo que es habitual en cada tonalidad mayor y menor (perfiles de Albrecht y Shanahan, 2013).
        En 234 piezas de piano con la tonalidad en el título acierta el 82 %, y el 87 % de las claras: pruebas/tonalidad/medir.py.
        «transporte»: los semitonos que Live le suma al clip del que sale. */
    static Tonalidad calcular (const Resultado&, int transporte = 0);
};

namespace Editar
{
Eleccion fueraDeEscala (const Resultado&, int pista, const Escala&, int transporte = 0);   // pista = -1: todas. La batería nunca
/** Cada nota que esté fuera, a la más cercana de dentro, con su curva. A igual distancia, hacia donde ya se desvía su afinación y, si no, abajo. */
Cambios aEscala (const Resultado&, const Eleccion&, const std::vector<AfinacionPista>&, const Escala&, int transporte = 0);
}
