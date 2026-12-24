// Vistas de WAVIDI: por pistas y piano roll (Rollo.h), con la onda encima y el resumen. Comparten el tramo visible, el cursor y la pista elegida (Linea).
#pragma once
#include "BarraEdicion.h"
#include "Ficha.h"
#include "Onda.h"

/** S o M de una fila. */
class BotonOir final : public juce::Button
{
public:
    explicit BotonOir (bool s) : juce::Button (s ? "S" : "M"), sola (s) { setWantsKeyboardFocus (false); }
    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseDown (const juce::MouseEvent& e) override { const auto m = Teclas::alPulsar (e); suma = m.isCommandDown() || m.isShiftDown(); juce::Button::mouseDown (e); }
    bool sumar() { return std::exchange (suma, false); }   // si el último clic llevaba Ctrl o Mayús

private:
    const bool sola;
    bool suma = false;
};

/** Una fila por instrumento. Pulsar su nombre la abre en el piano roll. */
class Pistas final : public Vista, private juce::ScrollBar::Listener
{
public:
    Pistas (Procesador&, Linea&);
    int margen() const override { return 214; }
    void nuevoResultado();
    void corregido();                                 // las mismas pistas con otras notas
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Rectangle<int> fila (int pista) const;
    std::function<void (int)> alAbrir;
    std::function<void (int pista, juce::Rectangle<int> zona)> alMenu;   // -1: donde no hay ninguna. La zona, de esta vista
    std::function<void (const Oidas&)> alOir;
    /** Lo que queda sonando al pulsar S o M. S deja sola esa pista; con «suma», la añade a las que ya lo estén, como en Live. */
    static Oidas pulsar (Oidas, int pista, bool sola, bool suma);
    void refrescarOidas();
    juce::Button* oir (int pista, bool sola) { return botones[2 * pista + (sola ? 0 : 1)]; }
    std::function<void (const juce::String&)> alFallar;   // no se ha podido escribir un MIDI
    Ficha* ficha (int pista, bool cuantizado) { return fichas[2 * pista + (cuantizado ? 1 : 0)]; }

private:
    void scrollBarMoved (juce::ScrollBar*, double) override { colocar(); repaint(); }
    void colocar();
    void rehacer();                                   // las fichas y los botones, si las pistas ya no son las mismas
    bool enPuntos (juce::Point<int> p) const { return p.x >= margen() - 25 && p.x < margen(); }
    juce::Component recorte;                          // las fichas de una fila a medio salir no pisan la onda
    juce::OwnedArray<Ficha> fichas;                   // dos por pista, también las quitadas: fiel y cuantizado
    juce::OwnedArray<BotonOir> botones;               // dos por pista: S y M
    juce::StringArray puestas;                        // los nombres con que se hicieron
    int enCabecera (juce::Point<int>) const;
    juce::ScrollBar barra { true };
    int encima = -1;
    bool sobrePuntos = false;
};

/** Resumen: la onda entera (o las notas, si no hay audio) con el tramo visible encima; arrastrarlo mueve las vistas. */
class Mapa final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Mapa (Procesador&, Linea&);
    void nuevoResultado() { fondo.repaint(); repaint(); }
    void cursor (double segundos);                    // redibuja solo la columna que cambia
    void resized() override { fondo.setBounds (getLocalBounds()); }
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    struct Fondo final : juce::Component
    {
        Fondo (Procesador& p, Linea& l) : proc (p), linea (l) { setInterceptsMouseClicks (false, false); setBufferedToImage (true); }
        void paint (juce::Graphics&) override;
        Procesador& proc; Linea& linea;
    };
    Linea& linea;
    Fondo fondo;
    int columna = -10;
};

/** Marco con el resumen, la onda, la vista elegida, la región y el cabezal. Estos dos van aparte: al moverse no se redibuja lo de debajo. */
class Escenario final : public juce::Component
{
public:
    Escenario (Procesador&, Linea&);
    void nuevoResultado();
    void corregido();                                 // han cambiado las notas, no la conversión
    void verNotas (bool);
    void editar (bool);
    bool enNotas() const { return rollo.isVisible(); }
    void refrescar();                                 // tramo o pista nuevos
    void posicion (double segundos, bool sonando);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void ondaNueva();                                 // se ha leído más audio
    void regionNueva();

    Onda onda;
    Pistas pistas;
    Rollo rollo;
    Mapa mapa;
    BarraEdicion barra;
    const juce::Component& ficha() const { return detalle; }
    const juce::StringArray& textoFicha() const { return detalle.texto; }

private:
    struct Cabezal final : juce::Component
    {
        Cabezal() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };
    struct Zona final : juce::Component
    {
        explicit Zona (Escenario& e) : esc (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        Escenario& esc;
    };
    /** La ficha de la nota que hay bajo el ratón. Va encima de la vista para no redibujarla. */
    struct Detalle final : juce::Component
    {
        Detalle() { setInterceptsMouseClicks (false, false); }
        void poner (const juce::StringArray&, int x, juce::Range<int> nota, juce::Rectangle<int> dentro, juce::Colour);
        void paint (juce::Graphics&) override;
        static juce::Font fuente (int linea) { return linea == 0 ? Theme::letra (13.0f, true) : Theme::letra (11.5f); }
        juce::StringArray texto;
        juce::Colour color;
    };
    Vista& vista() { return rollo.isVisible() ? static_cast<Vista&> (rollo) : pistas; }
    Linea& linea;
    Zona zona { *this };
    Cabezal cabezal;
    Detalle detalle;
};
