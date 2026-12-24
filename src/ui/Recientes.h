// Las conversiones anteriores: un clic abre una con sus correcciones.
#pragma once
#include "../Sesiones.h"
#include "Tema.h"

/** Texto que se puede pulsar. */
class Enlace final : public juce::Button
{
public:
    explicit Enlace (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
    static juce::Font fuente() { return Theme::letra (11.5f); }
};

class Recientes final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Recientes (Sesiones&);
    /** Cuál es la que está abierta (no se puede borrar) y la lista de ahora. */
    void poner (const juce::File& abierta);
    int cuantas() const { return (int) lista.size(); }
    const Sesion& dame (int fila) const { return lista[(size_t) fila]; }
    std::function<void (const Sesion&)> alAbrir, alBorrar;
    juce::Rectangle<int> fila (int i) { return tabla.getRowPosition (i, true); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { senalar (-1, false); }

    static juce::String cuando (juce::Time, juce::Time ahora);   // «hoy, 14:46», «ayer, 22:10», «21 dic, 19:02», «3 ene 2025»
    static juce::String tamano (juce::int64);                    // «312 MB»
    static juce::String resumen (const Sesion&);                 // «6 pistas · 2.940 notas», «Voz · 28 notas»
    static juce::String cambios (const Sesion&);                 // «12 con cambios»; vacío si no hay

private:
    int getNumRows() override { return (int) lista.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    void returnKeyPressed (int i) override { if (juce::isPositiveAndBelow (i, (int) lista.size()) && alAbrir) alAbrir (lista[(size_t) i]); }
    void deleteKeyPressed (int i) override { if (juce::isPositiveAndBelow (i, (int) lista.size()) && ! esAbierta (i) && alBorrar) alBorrar (lista[(size_t) i]); }
    juce::String getNameForRow (int) override;
    juce::String getTooltipForRow (int) override;
    juce::MouseCursor getMouseCursorForRow (int) override { return juce::MouseCursor::PointingHandCursor; }
    bool esAbierta (int i) const { return lista[(size_t) i].carpeta == abierta; }
    void senalar (int fila, bool aspa);
    static constexpr int paso = 48, alto = 42, anchoAspa = 44;
    Sesiones& sesiones;
    std::vector<Sesion> lista;
    juce::File abierta;
    int version = -1, encima = -1;
    bool sobreAspa = false;
    juce::ListBox tabla;
    Enlace carpeta { "Abrir la carpeta" };
};
