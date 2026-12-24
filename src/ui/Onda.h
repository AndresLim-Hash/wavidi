// La fila del audio original: su forma de onda real, los compases encima y la región que se marca sobre ella.
#pragma once
#include "Vista.h"

/** Dibuja el tramo [desde, hasta), en segundos. Una columna por píxel real de la pantalla, con el mínimo y el máximo exactos y la energía
    más viva dentro; de muy cerca, la línea que une las muestras. canal: 0, 1, o -1 para los dos juntos. */
void pintarOnda (juce::Graphics&, Picos&, int canal, juce::Rectangle<float> zona, double desde, double hasta, float ganancia, juce::Colour);

/** Solo la silueta, tenue y más basta: para el fondo de las filas, donde lo que importa son las notas. */
void pintarSilueta (juce::Graphics&, Picos&, juce::Rectangle<float> zona, double desde, double hasta, juce::Colour);

/** Las mismas columnas que se dibujan: cada una se alarga lo justo para tocar a la anterior, sin perder ni inventar picos. */
void enlazar (std::vector<Picos::Columna>&);

class Onda final : public Vista
{
public:
    Onda (Procesador& p, Linea& l) : Vista (p, l) {}
    static constexpr int regla = 20;                  // franja de compases
    int margen() const override { return ancho; }
    void ponerMargen (int m) { if (m != ancho) { ancho = m; repaint(); } }   // el de la vista que tiene debajo
    int alto (bool enNotas) const;                    // lo que quiere ocupar
    bool ampliada() const { return grande; }
    void ampliar (bool si) { grande = si; if (alCambiarAlto) alCambiarAlto(); }
    std::function<void()> alCambiarAlto;

    /** Cuánto se amplía a lo alto. Si no se ha tocado, lo que haga falta para que un audio flojo se vea. */
    float ganancia() const;
    int canales() const { return picos().iguales() ? 1 : 2; }
    /** Enseña un instrumento separado en vez del original entero. Sin clave, vuelve al original. */
    void ponerInstrumento (const juce::String& clave, const juce::String& nombre, juce::Colour);
    const juce::String& instrumento() const { return clave; }
    juce::Rectangle<float> carril (int canal) const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    bool enNombre (juce::Point<int> p) const { return p.x < margen() && p.y >= regla; }
    int borde (float px) const;                       // -1 el izquierdo de la región, 1 el derecho, 0 ninguno
    double encajar (double s, bool) const;            // al pulso más cercano
    Picos& picos() const { auto* p = clave.isEmpty() ? nullptr : proc.ondaDe (clave); return p != nullptr ? *p : proc.picos; }
    juce::String clave, deQuien;
    juce::Colour color;
    int ancho = 214;
    bool grande = false, encima = false, marcando = false;
    double ancla = 0;
};
