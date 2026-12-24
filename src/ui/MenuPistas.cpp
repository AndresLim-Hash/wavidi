#include "MenuPistas.h"
#include "Vista.h"

using Theme::u8;

namespace MenuPistas
{
const std::vector<Instrumento>& instrumentos()
{
    // Los mismos nombres que pone el motor: así llevan el mismo color.
    static const std::vector<Instrumento> v {
        { "Voz", 52 }, { "Piano", 0 }, { "Piano eléctrico", 4 }, { "Órgano", 16 }, { "Guitarra", 27 }, { "Guitarra acústica", 25 }, { "Guitarra distorsionada", 30 },
        { "Bajo", 33 }, { "Contrabajo", 43 }, { "Violín", 40 }, { "Chelo", 42 }, { "Cuerdas", 48 }, { "Arpa", 46 }, { "Trompeta", 56 }, { "Trombón", 57 }, { "Metales", 61 },
        { "Saxo", 65 }, { "Clarinete", 71 }, { "Flauta", 73 }, { "Percusión cromática", 11 }, { "Sinte solista", 81 }, { "Sinte pad", 89 } };
    return v;
}

namespace
{
juce::PopupMenu lista (int desde, int marcado = -1)
{
    juce::PopupMenu m;
    for (int i = 0; i < (int) instrumentos().size(); ++i) m.addItem (desde + i, u8 (instrumentos()[(size_t) i].nombre), true, instrumentos()[(size_t) i].programa == marcado);
    return m;
}
const Instrumento* cual (int orden, int desde) { const int i = orden - desde; return juce::isPositiveAndBelow (i, (int) instrumentos().size()) ? &instrumentos()[(size_t) i] : nullptr; }
}

juce::PopupMenu dePista (const Procesador& p, int pista)
{
    juce::PopupMenu m;
    const auto r = p.resultado();
    if (r == nullptr || ! p.puedeEditar()) return m;
    const auto& pistas = r->pistas;
    juce::PopupMenu quitadas;
    for (int i = 0; i < (int) p.detectado()->pistas.size(); ++i) if (pistas[(size_t) i].quitada) quitadas.addItem (recuperar + i, pistas[(size_t) i].nombre);
    auto nueva = lista (anadir);
    nueva.addItem (anadirBateria, u8 ("Batería"));
    if (juce::isPositiveAndBelow (pista, (int) pistas.size()))
    {
        const auto& q = pistas[(size_t) pista];
        juce::PopupMenu otras;
        for (int i = 0; i < (int) pistas.size(); ++i) if (i != pista && ! pistas[(size_t) i].quitada && pistas[(size_t) i].bateria == q.bateria) otras.addItem (unir + i, pistas[(size_t) i].nombre);
        m.addSectionHeader (q.nombre);
        m.addItem (nombre, u8 ("Cambiar nombre…"));
        m.addSubMenu ("Instrumento", lista (instrumento, q.programa), ! q.bateria);
        m.addSubMenu ("Unir con", otras, otras.getNumItems() > 0);
        m.addItem (volver, "Volver a lo detectado", ! paso (p, pista, volver).vacio());
        m.addSeparator();
        m.addItem (quitar, "Quitar pista", r->visibles() > 1);
        m.addSeparator();
    }
    if (quitadas.getNumItems() > 0) m.addSubMenu ("Recuperar pista", quitadas);
    m.addSubMenu (u8 ("Añadir pista vacía"), nueva, (int) pistas.size() < Edicion::maxPistas);
    m.addItem (deshacer, "Deshacer", p.porDeshacer().isNotEmpty());
    m.addItem (rehacer, "Rehacer", p.porRehacer().isNotEmpty());
    if (juce::isPositiveAndBelow (pista, (int) pistas.size()))
        if (const auto& modelo = pistas[(size_t) pista].modelo; modelo.isNotEmpty()) { m.addSeparator(); m.addItem (99999, "Transcrita con " + modelo, false); }
    return m;
}

juce::PopupMenu destinos (const Procesador& p, const Eleccion& e)
{
    juce::PopupMenu m;
    const auto r = p.resultado();
    if (r == nullptr || e.empty()) return m;
    std::set<int> de;
    for (const auto& c : e) de.insert (c.pista);
    const bool bateria = r->pistas[(size_t) *de.begin()].bateria;
    for (int i = 0; i < (int) r->pistas.size(); ++i)
        if (const auto& q = r->pistas[(size_t) i]; ! q.quitada && q.bateria == bateria && ! (de.size() == 1 && de.contains (i))) m.addItem (unir + i, q.nombre);
    if (m.getNumItems() > 0) m.addSeparator();
    const bool cabe = (int) r->pistas.size() < Edicion::maxPistas;
    if (bateria) m.addItem (anadirBateria, u8 ("Nueva pista de batería"), cabe);
    else m.addSubMenu ("Nueva pista", lista (anadir), cabe);
    return m;
}

Paso paso (const Procesador& p, int pista, int orden, int* sinCurva)
{
    const auto r = p.resultado();
    if (r == nullptr) return {};
    if (orden == volver) return Editar::volver (p.edicion(), pista);
    if (orden == quitar) return r->visibles() > 1 ? Editar::quitar (*r, pista) : Paso {};
    if (orden == anadirBateria) return Editar::crear (*r, u8 ("Batería"), 0, true);
    if (const auto* i = cual (orden, anadir)) return Editar::crear (*r, u8 (i->nombre), i->programa, false);
    if (orden >= recuperar) return Editar::volver (p.edicion(), orden - recuperar);
    if (orden >= unir) return Editar::unir (p.edicion(), pista, orden - unir, sinCurva);
    if (const auto* i = cual (orden, instrumento)) return Editar::cambiarInstrumento (*r, pista, u8 (i->nombre), i->programa);
    return {};
}

Paso pasar (const Procesador& p, const Eleccion& e, int orden, int* sinCurva, Eleccion* quedan)
{
    const auto r = p.resultado();
    if (r == nullptr || e.empty()) return {};
    if (orden >= unir && orden < recuperar) return Editar::pasar (p.edicion(), e, orden - unir, sinCurva, quedan);
    auto crea = orden >= anadir ? paso (p, -1, orden) : Paso {};
    if (crea.pistas.empty()) return {};
    auto s = Editar::pasar (p.edicion(), e, (int) r->pistas.size(), sinCurva, quedan);
    if (s.vacio()) return {};
    // La pista nace con el sonido separado de las notas que le llegan.
    for (const auto& c : e) for (const auto& k : r->pistas[(size_t) c.pista].separadas) crea.pistas[0].despues->separadas.addIfNotAlreadyThere (k);
    s.pistas = std::move (crea.pistas);
    return s;
}

juce::String avisoQuitar (const Procesador& p, int pista)
{
    const auto r = p.resultado();
    if (r == nullptr || ! juce::isPositiveAndBelow (pista, (int) r->pistas.size())) return {};
    const auto t = u8 ("«") + r->pistas[(size_t) pista].nombre + u8 ("» no irá en los MIDI. ");
    if (pista >= (int) p.detectado()->pistas.size()) return t + u8 ("Para que vuelva, deshaz con Ctrl+Z");   // la había añadido el usuario: no hay de dónde sacarla
    return t + (paso (p, pista, volver).vacio() ? u8 ("Puedes recuperarla en el menú de cualquier pista") : u8 ("Si la recuperas, vuelve como se detectó. Con Ctrl+Z, con tus cambios"));
}

juce::String avisoCurvas (int n)
{
    return n == 0 ? juce::String() : miles (n) + (n == 1 ? u8 (" nota ha perdido su afinación") : u8 (" notas han perdido su afinación")) + u8 (": ahora suena") + (n == 1 ? "" : "n") + " a la vez que otras en la misma pista.";
}
}
