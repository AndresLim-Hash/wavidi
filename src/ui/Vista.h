// Lo común de las vistas de WAVIDI: el tramo visible, el cursor, la región y los gestos para moverse.
#pragma once
#include "../Afinacion.h"
#include "../Processor.h"
#include "Tema.h"
#include "Teclas.h"

/** Qué enseña el piano roll: lo que ha oído el motor, o cada MIDI tal como sale. */
enum class Ver { detectado, fiel, cuantizado };

struct Linea
{
    double duracion = 10, inicio = 0, visible = 10, cursor = 0;
    bool seguir = true;
    int pista = -1;                                   // la que muestra el piano roll; -1 = todas menos la batería
    float altura = 0;                                 // cuánto se amplía la onda a lo alto; 0 = lo justo para verla bien
    juce::Range<double> region;                       // la marcada, también mientras se arrastra
    std::vector<juce::Colour> colores;                // uno por pista
    std::vector<AfinacionPista> afinacion;            // una por pista
    std::vector<int> versiones;                       // de qué versión de cada pista es esa afinación
    Ver ver = Ver::detectado;
    std::function<void()> alCambiar;                  // ha cambiado el tramo o la pista
    std::function<void (double)> alPulsar;            // clic en la línea de tiempo
    std::function<void (bool fin)> alMarcar;          // ha cambiado la región; fin = se ha soltado el ratón

    static constexpr double cerca = 0.005;            // lo más que se acerca: unas 220 muestras a lo ancho
    void nuevo (const Resultado*);
    void corregido (const Edicion&);                  // vuelve a mirar la afinación de las pistas que han cambiado
    void colorear (const Resultado*);
    static int unica (const Resultado&);              // la única pista que se ve; -1 si hay varias
    void poner (double inicioNuevo, double visibleNuevo);
    void acercar (double factor, double centro);      // factor < 1 acerca; «centro», en segundos, no se mueve
};

juce::String miles (int);                             // 6694 -> 6.694
juce::String minutos (double s, int decimales = 0);   // 0:07 o 0:07,25
juce::String coma (double, int decimales);            // 5,6
juce::String nombreNota (int tono);                   // en español y con el do central como Do3, igual que Reanima y Live
juce::String nombreGolpe (int tono);
constexpr int familias = 6;
int familia (int tono);                               // de batería, de arriba abajo: platos, charles, percusión, toms, caja y bombo

/** Junta las notas por fuerza y las pinta de una vez por tono de color. */
struct Pincel
{
    juce::RectangleList<float> capas[4];
    void nota (float x, float y, float w, float h, int vel) { capas[juce::jlimit (0, 3, vel / 32)].addWithoutMerging ({ x, y, w, h }); }
    void pintar (juce::Graphics& g, juce::Colour c, float opacidad = 1.0f)
    {
        static constexpr float a[] { 0.45f, 0.6f, 0.8f, 1.0f };
        for (int i = 0; i < 4; ++i)
            if (! capas[i].isEmpty()) { g.setColour (c.withAlpha (a[i] * opacidad)); g.fillRectList (capas[i]); }
    }
};

/** Márgenes, rueda para acercar, arrastrar para moverse y clic para mover la escucha. */
class Vista : public juce::Component, public juce::SettableTooltipClient
{
public:
    Vista (Procesador& p, Linea& l);
    virtual int margen() const = 0;
    float x (double segundos) const;
    double segundo (float px) const;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

protected:
    /** Compases, o tiempo si no hay pulso o se está tan cerca que no cabe ni uno. */
    void pintarRejilla (juce::Graphics&, float arriba, float abajo, bool rotulos = false) const;
    Procesador& proc;
    Linea& linea;

private:
    double inicioAlPulsar = 0;
};
