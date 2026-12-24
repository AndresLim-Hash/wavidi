// Lo que se puede hacer con una pista: los menús y qué cambia cada una de sus líneas.
#pragma once
#include "../Processor.h"

namespace MenuPistas
{
struct Instrumento { const char* nombre; int programa; };      // del General MIDI, de 0 a 127
const std::vector<Instrumento>& instrumentos();

/** Los números de sus líneas. Los que acaban en 00 son el primero de una lista. */
enum Orden { nombre = 1, volver, quitar, deshacer, rehacer, instrumento = 100, unir = 200, recuperar = 300, anadir = 400, anadirBateria = 499 };
juce::PopupMenu dePista (const Procesador&, int pista);        // -1: donde no hay ninguna
/** Las otras pistas a las que pueden ir esas notas, y las que se pueden crear para ellas. */
juce::PopupMenu destinos (const Procesador&, const Eleccion&);

/** Lo que cambia una línea. Vacío si no cambia nada, o si es de las que se tratan aparte (nombre, deshacer y rehacer). */
Paso paso (const Procesador&, int pista, int orden, int* sinCurva = nullptr);
Paso pasar (const Procesador&, const Eleccion&, int orden, int* sinCurva = nullptr, Eleccion* quedan = nullptr);
juce::String avisoCurvas (int perdidas);                       // vacío si ninguna
juce::String avisoQuitar (const Procesador&, int pista);       // antes de quitarla: qué pasa con ella y cómo vuelve
}
