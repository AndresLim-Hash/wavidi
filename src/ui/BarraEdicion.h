// La barra que aparece debajo de las notas al editar: todo lo que se puede hacer con el teclado y el ratón, también con botones.
#pragma once
#include "Rollo.h"

/** Un número que se cambia arrastrando, a los lados o arriba y abajo. Mientras se arrastra avisa con alMover, y al soltar con alSoltar. */
class Mando final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Mando (juce::String n, double desde, double hasta, double porPixel) : nombre (std::move (n)), bajo (desde), alto (hasta), paso (porPixel) { setTitle (nombre); setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); }
    void poner (double v) { if (! arrastrando && v != valor) { valor = v; repaint(); } }
    double dame() const { return valor; }
    std::function<juce::String (double)> texto;
    std::function<void (double)> alMover, alSoltar;
    std::function<void()> alEmpezar, alDobleClic;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { alPulsar = valor; if (alEmpezar) alEmpezar(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (isEnabled() && alDobleClic) alDobleClic(); }
    void enablementChanged() override { repaint(); }

private:
    juce::String nombre;
    double bajo, alto, paso, valor = 0, alPulsar = 0;
    bool arrastrando = false;
};

class BarraEdicion final : public juce::Component
{
public:
    static constexpr int alto = 38;
    BarraEdicion (Procesador&, Linea&, Rollo&);
    void refrescar();                                 // otra elección, otra herramienta u otras notas
    void alDia();                                     // qué se puede deshacer, y los límites de Dudosas
    void avisar (const juce::String&);                // un mensaje que se queda hasta que se hace otra cosa
    void menu (juce::Component& donde, juce::Rectangle<int> zona);
    void orden (int);                                 // una línea de ese menú
    void buscarDudosas (bool si) { ponerModo (si ? Modo::dudosas : Modo::herramientas); }
    void verEscala (bool si) { ponerModo (si ? Modo::escala : Modo::herramientas); }   // las notas que no están en la escala de Live
    std::function<void()> alQuitarTodo;
    std::function<void (const Paso&, const Eleccion& quedan, const juce::String& aviso)> alPasar;   // notas a otra pista
    bool buscando() const { return modo != Modo::herramientas; }
    bool enEscala() const { return modo == Modo::escala; }
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String estado() const { return aviso.isNotEmpty() ? aviso : resumen; }

    juce::TextButton notas { "Notas" }, curva { "Curva" }, deshacer { "Deshacer" }, rehacer { "Rehacer" }, borrar { "Borrar" }, rejilla { "A la rejilla" }, mas { "+" }, buscar { "Dudosas" }, listo { "Listo" }, escala { "Escala" }, llevar { "Llevar a la escala" };
    Mando cents { "Cents", -100.0, 100.0, 0.5 }, expresion { Theme::u8 ("Expresión"), 0.0, 300.0, 1.0 }, fuerza { "Fuerza", 1.0, 127.0, 0.5 };
    Mando cortas { Theme::u8 ("Más cortas de"), 0.0, 500.0, 1.0 }, flojas { Theme::u8 ("Más flojas de"), 0.0, 127.0, 0.5 };

private:
    void hacer (const Cambios& c) { if (! c.empty() && rollo.alEditar) rollo.alEditar (c); }
    enum class Modo { herramientas, dudosas, escala };
    void ponerModo (Modo);
    bool escalaAlDia();                               // si ha cambiado en Live, o la pista, las elige otra vez; falso si ya no hay con qué comparar
    juce::String porQueSinEscala() const;             // vacío si se puede
    void dudar();
    void limites (double masCortas, double masFlojas);
    double mediaCents() const;
    Procesador& proc;
    Linea& linea;
    Rollo& rollo;
    juce::String aviso, resumen;
    Modo modo = Modo::herramientas;
    Escala escalaVista;                               // con la que se eligieron, y en qué pista
    int pistaVista = -9;
    int gesto = 0;
};
