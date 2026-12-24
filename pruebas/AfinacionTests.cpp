// Prueba lo que se dice y se dibuja de la afinación: AtmTests afinacion [gestos | vista carpeta resultado.json... | analizar resultado.json salida.json | fotos carpeta resultado.json]
#include <numeric>
#include "Comun.h"
#include "../src/Afinacion.h"

namespace
{
using u = juce::String;
u u8 (const char* t) { return u::fromUTF8 (t); }

/** Una curva calculada, con un temblor parecido al de una voz real (±4 cents) y a paso de 5 ms. */
struct Voz
{
    PistaVista p { "Voz", false, {}, 0, {} };
    juce::Random azar { 7 };
    float temblor = 0.04f;
    void nota (double a, double b, int tono, std::function<double (double)> altura)
    {
        NotaVista n { a, b, tono, 90, -1.0f, {} };
        double t1 = 0, t2 = 0;
        for (auto k = (juce::int64) std::ceil (a / 0.005); (double) k * 0.005 < b; ++k)
        {
            t1 += 0.35 * (azar.nextDouble() * 2 - 1 - t1); t2 += 0.35 * (t1 - t2);
            n.curva.push_back ({ (double) k * 0.005, altura ((double) k * 0.005) - tono + t2 * 3.2 * temblor });
        }
        p.notas.push_back (std::move (n));
    }
    AfinacionPista ver() const { return AfinacionPista::analizar (p); }
};
u contar (const AfinacionPista& a)
{
    static const char* n[] { "vibrato", "entrada", "salida", "desliza", "enlace" };
    u s;
    for (const auto& g : a.gestos) s << (s.isEmpty() ? "" : "; ") << n[g.tipo] << " " << u (g.a, 3) << "-" << u (g.b, 3) << " " << u (g.valor, 2) << (g.hz > 0 ? " " + u (g.hz, 2) + " Hz" : u());
    return s.isEmpty() ? "nada" : s;
}

void gestos()
{
    const double pi2 = juce::MathConstants<double>::twoPi;
    // Notas sostenidas con temblor: no hay nada que contar.
    {
        int falsos = 0;
        for (int s = 0; s < 200; ++s) { Voz v; v.azar.setSeed (s); v.nota (1.0, 3.0, 60, [] (double) { return 60.15; }); falsos += ! v.ver().gestos.empty(); }
        ok (falsos <= 2, "200 notas sostenidas con temblor de voz: " + u (falsos) + " con algo inventado");
        Voz v; v.nota (1.0, 3.0, 60, [] (double) { return 60.15; });
        ok (std::abs (v.ver().centro[0] - 0.15f) < 0.02f, "se sostiene 15 cents alta: mide " + u (v.ver().centro[0] * 100, 1));
    }
    // Vibratos de 4 a 8 Hz y de ±20 a ±150 cents, también con la nota subiendo despacio.
    {
        int vistos = 0, total = 0; double peorHz = 0, peorFondo = 0, peorBorde = 0;
        for (double hz : { 4.0, 5.0, 5.5, 6.0, 7.0, 8.0 }) for (double f : { 0.2, 0.35, 0.6, 1.0, 1.5 }) for (double sube : { 0.0, 0.3 })
        {
            Voz v; v.azar.setSeed ((int) (hz * 10 + f * 1000));
            v.nota (0.5, 3.0, 57, [=] (double t) { return 57 + sube * (t - 0.5) / 2.5 + (t > 1.0 ? f * std::sin (pi2 * hz * (t - 1.0)) : 0.0); });
            const auto a = v.ver();
            ++total;
            const auto n = std::count_if (a.gestos.begin(), a.gestos.end(), [] (const auto& g) { return g.tipo == Gesto::vibrato; });
            if (n != 1 || a.gestos.size() != 1) { std::cout << "    " << hz << " Hz ±" << f << ": " << contar (a) << std::endl; continue; }
            ++vistos;
            const auto& g = a.gestos[0];
            peorHz = juce::jmax (peorHz, std::abs (g.hz / hz - 1)); peorFondo = juce::jmax (peorFondo, std::abs (g.valor - f) / f); peorBorde = juce::jmax (peorBorde, std::abs (g.a - 1.0) * hz, std::abs (g.b - 3.0) * hz);
        }
        ok (vistos == total, u8 ("vibratos: ") + u (vistos) + " de " + u (total));
        ok (peorHz < 0.04 && peorFondo < 0.2 && peorBorde <= 0.55, u8 ("peor error: velocidad ") + u (peorHz * 100, 1) + " %, profundidad " + u (peorFondo * 100, 1) + " %, bordes " + u (peorBorde, 2) + " ondulaciones");
    }
    // Un vibrato lento de menos de dos vueltas, o una ondulación irregular, no lo es.
    {
        Voz v; v.nota (0.0, 2.0, 60, [=] (double t) { return 60 + 0.5 * std::sin (pi2 * 1.0 * t); });
        const auto a = v.ver();
        ok (std::none_of (a.gestos.begin(), a.gestos.end(), [] (const auto& g) { return g.tipo == Gesto::vibrato; }), "una ondulacion de 1 Hz no es vibrato");
    }
    // Entradas, salidas y deslizamientos.
    auto rampa = [] (double t, double a, double b, double x, double y) { return t <= a ? x : t >= b ? y : x + (y - x) * 0.5 * (1 - std::cos (juce::MathConstants<double>::pi * (t - a) / (b - a))); };
    for (const double cuanto : { -3.0, -1.0, 1.5 })
    {
        Voz v; v.nota (1.0, 2.0, 62, [=] (double t) { return 62 + rampa (t, 1.0, 1.12, cuanto, 0); });
        const auto a = v.ver();
        const bool bien = a.gestos.size() == 1 && a.gestos[0].tipo == Gesto::entrada && std::abs (a.gestos[0].valor + cuanto) < 0.2 && std::abs (a.gestos[0].b - 1.12) < 0.03 && std::abs (a.centro[0]) < 0.03f;
        ok (bien, "entrada desde " + u (cuanto, 1) + " semitonos: " + contar (a));
        Voz w; w.nota (1.0, 2.0, 62, [=] (double t) { return 62 + rampa (t, 1.8, 2.0, 0, cuanto); });
        const auto b = w.ver();
        ok (b.gestos.size() == 1 && b.gestos[0].tipo == Gesto::salida && std::abs (b.gestos[0].valor - cuanto) < 0.25 && std::abs (b.gestos[0].a - 1.8) < 0.04, "salida hasta " + u (cuanto, 1) + ": " + contar (b));
    }
    for (const auto& [de, a_, largo] : { std::tuple (0.0, 2.0, 0.3), std::tuple (0.0, -5.0, 0.5), std::tuple (0.0, 12.0, 1.0), std::tuple (0.0, 2.0, 1.0) })
    {
        Voz v; const double y = a_, l = largo; v.nota (1.0, 3.0, 60, [=] (double t) { return 60 + rampa (t, 1.5, 1.5 + l, 0, y); });
        const double arranca = l * std::acos (1 - 2 * juce::jmin (0.12, 0.06 * std::abs (y)) / std::abs (y)) / juce::MathConstants<double>::pi;   // cuando ya se ha movido 12 cents
        const auto a = v.ver();
        ok (a.gestos.size() == 1 && a.gestos[0].tipo == Gesto::desliza && std::abs (a.gestos[0].valor - y) < 0.25 + 0.05 * std::abs (y) && std::abs (a.gestos[0].a - 1.5 - arranca) < 0.03 && std::abs (a.gestos[0].b - 1.5 - l + arranca) < 0.03,
            "una sola nota que se desliza " + u (y, 0) + " semitonos en " + u (l, 1) + " s: " + contar (a));
    }
    // Un deslizamiento que afloja a medio camino sin pararse es uno solo; si se para, son dos.
    for (const double pausa : { 0.0, 0.3 })
    {
        Voz v; v.nota (1.0, 3.0, 60, [=] (double t) { return 60 + rampa (t, 1.5, 1.7, 0, 2) + (pausa > 0 ? 0.0 : 0.8 * juce::jlimit (0.0, 0.12, t - 1.68)) + rampa (t, 1.78 + pausa, 1.98 + pausa, 0, 2); });
        const auto a = v.ver();
        ok (a.gestos.size() == (pausa > 0 ? 2u : 1u) && std::abs (std::accumulate (a.gestos.begin(), a.gestos.end(), 0.0f, [] (float x, const auto& g) { return x + g.valor; }) - 4.1f) < 0.25f, "sube, " + u (pausa > 0 ? "se para" : "afloja") + " y sigue: " + contar (a));
    }
    // Notas ligadas: el corte puede caer antes, en medio o después del recorrido.
    for (const double corte : { 1.99, 2.05, 2.11 }) for (const double dura : { 0.10, 0.25 })
    {
        Voz v; auto f = [=] (double t) { return 60 + rampa (t, 2.0, 2.0 + dura, 0, 4); };
        const double c = corte > 2.1 ? 2.0 + dura + 0.01 : corte;
        v.nota (1.0, c, 60, f); v.nota (c, 3.0, 64, f);
        const auto a = v.ver();
        ok (a.gestos.size() == 1 && a.gestos[0].tipo == Gesto::enlace && a.gestos[0].nota == 0 && a.gestos[0].otra == 1 && std::abs (a.gestos[0].valor - 4) < 0.4
            && a.gestos[0].portamento() == (dura > 0.2) && std::abs (a.centro[0]) < 0.06f && std::abs (a.centro[1] ) < 0.06f, "enlace de " + u (dura, 2) + " s con el corte en " + u (c, 2) + ": " + contar (a));
    }
    {   // una melodía con vibrato en la nota larga
        Voz v; auto f = [=] (double t) { return t < 1.45 ? 60 + rampa (t, 0.95, 1.05, 0, 2) : 62 + rampa (t, 1.45, 1.55, 0, 3) + (t > 1.8 ? 0.5 * std::sin (pi2 * 5.5 * (t - 1.8)) : 0); };
        v.nota (0.5, 1.0, 60, f); v.nota (1.0, 1.5, 62, f); v.nota (1.5, 3.0, 65, f);
        const auto a = v.ver();
        ok (a.gestos.size() == 3 && a.gestos[0].tipo == Gesto::enlace && a.gestos[1].tipo == Gesto::enlace && a.gestos[2].tipo == Gesto::vibrato && a.gestos[2].nota == 2, "melodia ligada: " + contar (a));
    }
    {   // sin curva no se inventa nada
        PistaVista p { "Piano", false, { { 0, 1, 60, 90, 60.2f, {} } }, 0, {} };
        const auto a = AfinacionPista::analizar (p);
        ok (! a.hay && a.gestos.empty() && std::abs (a.centro[0] - 0.2f) < 1e-3f && AfinacionPista::analizar ({}).gestos.empty(), "sin curva no hay gestos");
        Voz v; v.nota (0, 1, 60, [] (double t) { return 60 + (t > 0.9 ? 3.0 : 0.0); });
        ok (notasRecortadas ({ v.p }, 2) == 1 && notasRecortadas ({ v.p }, 12) == 0, "cuenta las notas que no caben en el pitch bend");
    }
}

/** Para medir desde Python: los gestos de un resultado, tal como los usa la ventana. */
int analizar (const juce::File& json, const juce::File& salida)
{
    const auto r = Resultado::leer (json);
    if (r == nullptr) return 1;
    juce::Array<juce::var> pistas;
    double ms = 0;
    for (const auto& p : r->pistas)
    {
        const auto t = juce::Time::getMillisecondCounterHiRes();
        const auto a = AfinacionPista::analizar (p);
        ms += juce::Time::getMillisecondCounterHiRes() - t;
        juce::Array<juce::var> g, c;
        for (const auto& x : a.gestos) g.add (juce::var (juce::Array<juce::var> { (int) x.tipo, x.nota, x.a, x.b, x.valor, x.hz, x.otra }));
        for (float x : a.centro) c.add (x);
        auto* o = new juce::DynamicObject; o->setProperty ("nombre", p.nombre); o->setProperty ("gestos", g); o->setProperty ("centro", c);
        pistas.add (juce::var (o));
    }
    salida.replaceWithText (juce::JSON::toString (juce::var (pistas), true));
    std::cout << "analizado en " << ms << " ms" << std::endl;
    return 0;
}

/** Un ratón que se mueve, arrastra o gira la rueda sobre un componente. */
juce::MouseEvent raton (juce::Component& c, juce::Point<float> p, juce::Point<float> desde, juce::ModifierKeys k = {}, bool arrastrando = false)
{
    const auto t = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p, k, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, t, desde, t, 1, arrastrando };
}
void mirar (Rollo& r, juce::Point<float> p) { r.mouseMove (raton (r, p, p)); }

/** Un resultado inventado, con la afinación exacta que interesa. */
juce::File resultadoDe (const juce::File& carpeta, const std::vector<PistaVista>& pistas, double dura)
{
    carpeta.createDirectory();
    juce::Array<juce::var> ps, pulsos;
    for (const auto& p : pistas)
    {
        juce::Array<juce::var> notas, exactos;
        auto* curvas = new juce::DynamicObject;
        for (size_t i = 0; i < p.notas.size(); ++i)
        {
            const auto& n = p.notas[i];
            notas.add (juce::var (juce::Array<juce::var> { n.inicio, n.fin, n.tono, n.vel }));
            juce::Array<juce::var> c;
            for (const auto& q : n.curva) c.add (juce::var (juce::Array<juce::var> { q.t, q.semitonos }));
            if (! c.isEmpty()) curvas->setProperty (juce::Identifier (u ((int) i)), c);
        }
        auto* o = new juce::DynamicObject;
        o->setProperty ("nombre", p.nombre); o->setProperty ("bateria", p.bateria); o->setProperty ("programa", 0);
        o->setProperty ("notas", notas); o->setProperty ("curvas", juce::var (curvas));
        ps.add (juce::var (o));
    }
    for (double t = 0.1; t < dura; t += 0.5) pulsos.add (t);
    auto* a = new juce::DynamicObject; a->setProperty ("pulsos", pulsos); a->setProperty ("periodo", 0.5); a->setProperty ("compas", 4); a->setProperty ("desfase", 1); a->setProperty ("origen", "detectado"); a->setProperty ("estable", true);
    auto* t = new juce::DynamicObject; t->setProperty ("pulsos", pulsos); t->setProperty ("fuertes", juce::Array<juce::var>()); t->setProperty ("paso", 0.5); t->setProperty ("claro", true); t->setProperty ("auto", juce::var (a));
    auto* r = new juce::DynamicObject;
    r->setProperty ("duracion", dura); r->setProperty ("bpm", 120.0); r->setProperty ("compas", 4); r->setProperty ("tempo_detectado", true); r->setProperty ("fiel", ""); r->setProperty ("cuantizado", "");
    r->setProperty ("ritmo", juce::var (t)); r->setProperty ("pistas", ps);
    const auto f = carpeta.getChildFile ("resultado.json");
    f.replaceWithText (juce::JSON::toString (juce::var (r)));
    return f;
}

/** El valor del pitch bend que oye el instrumento en un instante. */
double bendEn (const Exportador::PistaLeida& p, double t)
{
    const auto b = std::upper_bound (p.bends.begin(), p.bends.end(), t, [] (double x, const PuntoCurva& q) { return x < q.t; });
    return b == p.bends.begin() ? 0.0 : std::prev (b)->semitonos;
}

/** Lo que se ve en Notas: dónde se dibuja, que el MIDI enseñado es el que se lleva, los gestos del ratón y el tiempo de dibujo. */
void vista (const juce::File& salida, const juce::StringArray& resultados)
{
    const double pi2 = juce::MathConstants<double>::twoPi;
    salida.createDirectory();
    Voz v; v.temblor = 0.0f;
    v.nota (1.0, 3.0, 60, [=] (double t) { return 60.0 + 0.8 * std::sin (pi2 * 5.0 * (t - 1.0)); });
    v.nota (3.0, 3.5, 62, [] (double t) { return 62.0 - 3.0 * juce::jmax (0.0, 1 - (t - 3.0) / 0.1); });
    v.nota (4.0, 5.0, 64, [] (double) { return 64.0; });
    const PistaVista piano { "Piano", false, { { 0.5, 1.5, 48, 100, -1.0f, {} }, { 0.5, 1.5, 55, 60, -1.0f, {} } }, 0, {} }, bateria { "Batería", true, { { 0.5, 0.6, 36, 100, -1.0f, {} }, { 1.0, 1.1, 42, 100, -1.0f, {} } }, 0, {} };
    const auto json = resultadoDe (salida.getChildFile ("inventado"), { v.p, piano, bateria }, 6.0);
    Procesador p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    p.cargarResultado (json);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780);
    auto& l = e.tramo(); auto& r = e.vistas().rollo;
    e.verNotas (true, 0); l.poner (0.9, 2.2);

    // 1. Los píxeles de la línea están donde dice la curva.
    {
        const auto im = r.createComponentSnapshot (r.getLocalBounds(), true, 2.0f);
        double peor = 0; int columnas = 0;
        for (double t = 1.03; t < 2.97; t += 0.011)
        {
            const float px = r.x (t), py = r.yTono (60.0 + 0.8 * std::sin (pi2 * 5.0 * (t - 1.0)));
            float mejor = 1e9f;
            for (int y = 0; y < im.getHeight(); ++y)
            {
                const auto c = im.getPixelAt (juce::roundToInt (px * 2), y);
                if (c.getBlue() > 200 && c.getRed() < 120 && c.getGreen() > 150) mejor = juce::jmin (mejor, std::abs (((float) y + 0.5f) * 0.5f - py));
            }
            peor = juce::jmax (peor, (double) mejor); ++columnas;
        }
        ok (peor < 2.0, u (columnas) + u8 (" columnas: la línea azul del vibrato pasa a menos de ") + u (peor, 2) + u8 (" puntos de su sitio"));
    }
    // 2. La ficha de cada nota.
    auto texto = [&] { return e.vistas().ficha().isVisible() ? e.vistas().textoFicha().joinIntoString (" | ") : u(); };
    mirar (r, { r.x (2.0), r.yTono (60) });
    ok (texto().startsWith ("Do3") && texto().contains ("5,0 Hz") && texto().contains (u8 ("±79")) && texto().contains (u8 ("0:01,000 – 0:03,000 · 2,00 s · fuerza 90")), texto());
    mirar (r, { r.x (3.05), r.yTono (62) });
    ok (texto().contains (u8 ("Re3")) && (texto().contains ("Ligada desde Do3") || texto().contains (u8 ("más abajo"))), texto());
    mirar (r, { r.x (2.0), r.yTono (66) });
    ok (texto().isEmpty(), "fuera de las notas no hay ficha");
    // 3. Lo que se enseña como MIDI fiel: igual a la curva salvo lo que no cabe.
    auto comparar = [&] (Procesador& q, Rollo& ro, int pista)
    {
        double peor = 0; int puntos = 0, fuera = 0;
        const auto& m = ro.leido()[0];
        for (const auto& n : q.resultado()->pistas[(size_t) pista].notas)
            for (size_t k = 0; k + 1 < n.curva.size(); ++k)
            {
                const double t = n.curva[k].t + 0.001, d = n.curva[k].semitonos;
                if (t < n.inicio || t >= n.fin || n.curva[k + 1].t - n.curva[k].t > 0.011) continue;
                if (std::any_of (q.resultado()->pistas[(size_t) pista].notas.begin(), q.resultado()->pistas[(size_t) pista].notas.end(), [&] (const auto& o) { return &o != &n && o.inicio <= t + 0.002 && o.fin > t && o.inicio > n.inicio; })) continue;
                if (std::abs (d) > q.bend) { ++fuera; peor = juce::jmax (peor, std::abs (std::abs (bendEn (m, t)) - q.bend)); }
                else peor = juce::jmax (peor, std::abs (bendEn (m, t) - d));
                ++puntos;
            }
        return std::tuple (peor * 100, puntos, fuera);
    };
    e.verMidi (Ver::fiel);
    for (int b : { 2, 12, 24, 48 })
    {
        p.bend = b; esperar ([] { return false; }, 60); e.verMidi (Ver::fiel);
        const auto [peor, n, fuera] = comparar (p, r, 0);
        ok (r.leido().size() == 1 && r.leido()[0].rango == b && peor < 1.7 && (fuera > 0) == (b == 2), u8 ("±") + u (b) + ": el MIDI sigue la curva a menos de " + u (peor, 2) + " cents en " + u (n) + " puntos; " + u (fuera) + " fuera de rango");
    }
    p.bend = 2; e.verMidi (Ver::fiel);
    ok (e.avisoBend() == u8 ("1 nota no cabe en ±2: con ±12 sí."), e.avisoBend());
    l.poner (2.9, 1.0); mirar (r, { r.x (3.3), r.yTono (62) });
    ok (texto().contains (u8 ("Recortada: no cabe en ±2")), texto());
    // 4. El cuantizado, donde caerá: sin bend, y se rehace al cambiar el tempo.
    e.verMidi (Ver::cuantizado);
    ok (r.leido().size() == 1 && r.leido()[0].bends.empty() && std::abs (r.leido()[0].notas[0].inicio - 0.975) < 1e-3 && r.leyenda().size() == 1, "cuantizado: la primera nota pasa de 1,000 a " + u (r.leido()[0].notas[0].inicio, 3) + " s");
    p.tempoManual = 90; e.verMidi (Ver::cuantizado);
    const double otra = r.leido()[0].notas[0].inicio;
    ok (std::abs (otra - 0.975) > 0.01, "a 90 BPM pasa a " + u (otra, 3) + " s");
    p.tempoManual = 0; e.verMidi (Ver::detectado);
    // 5. Ampliar a lo alto y moverse.
    l.poner (0.9, 2.2);
    const float antes = r.altoFila(), yRaton = r.yTono (60);
    for (int i = 0; i < 3; ++i) r.mouseWheelMove (raton (r, { 600, yRaton }, {}, juce::ModifierKeys::altModifier), { 0.0f, 0.5f, false, false, false });
    ok (r.altoFila() > antes * 2 && std::abs (r.yTono (60) - yRaton) < 0.6f && l.visible == 2.2, "Alt + rueda amplia a lo alto sin mover la nota del raton ni el tiempo");
    const float y0 = r.yTono (60); const double t0 = l.inicio;
    r.mouseDown (raton (r, { 600, 200 }, { 600, 200 }, juce::ModifierKeys::leftButtonModifier));
    r.mouseDrag (raton (r, { 500, 240 }, { 600, 200 }, juce::ModifierKeys::leftButtonModifier, true));
    ok (std::abs (r.yTono (60) - y0 - 40) < 0.5f && l.inicio > t0, "arrastrar mueve en las dos direcciones");
    for (int i = 0; i < 30; ++i) r.mouseWheelMove (raton (r, { 600, 100 }, {}, juce::ModifierKeys::altModifier), { 0.0f, 1.0f, false, false, false });
    ok (std::abs (r.altoFila() * 3 - (float) r.getHeight()) < 0.01f, "como mucho, tres semitonos");
    e.verNotas (false); e.verNotas (true);
    ok (r.altoFila() * 3 > (float) r.getHeight() - 1.0f, "al ir a Pistas y volver se conserva");
    r.verTodo();
    ok (std::abs (r.altoFila() - antes) < 1e-3f, "Todo lo deshace");
    // 6. Las demás pistas.
    l.poner (0.4, 2.2); e.verNotas (true, 1); mirar (r, { r.x (1.0), r.yTono (48) });
    ok (texto() == u8 ("Do2 | 0:00,500 – 0:01,500 · 1,00 s · fuerza 100") && r.leyenda().empty(), texto());
    e.verNotas (true, 2);
    for (auto ver : { Ver::detectado, Ver::fiel, Ver::cuantizado }) { e.verMidi (ver); captura (e, salida.getChildFile ("bateria.png")); mirar (r, { r.x (0.5) + 5, (float) r.getHeight() * 0.75f }); ok (texto().startsWith ("Bombo"), texto()); }
    for (auto ver : { Ver::fiel, Ver::cuantizado }) { e.verNotas (true, -1); e.verMidi (ver); captura (e, salida.getChildFile ("todas.png")); ok (r.leido().size() == 3, "con todas las pistas se leen las tres"); }
    e.verMidi (Ver::detectado);

    // 7. Resultados de verdad, también de versiones anteriores: el MIDI enseñado se guarda para contrastarlo con otro lector, y se mide el dibujo.
    juce::Array<juce::var> indice;
    for (const auto& ruta : resultados)
    {
        Procesador q; q.setPlayConfigDetails (2, 2, 48000, 512); q.prepareToPlay (48000, 512);
        q.cargarResultado (juce::File (ruta));
        if (q.resultado() == nullptr) { ok (false, "no se abre " + ruta); continue; }
        std::unique_ptr<juce::AudioProcessorEditor> b2 (q.createEditor()); auto& f = dynamic_cast<Editor&> (*b2); f.setSize (1800, 1170);
        auto& ro = f.vistas().rollo;
        double peorMs = 0; u donde;
        for (int pista = -1; pista < (int) q.resultado()->pistas.size(); ++pista)
            for (auto ver : { Ver::detectado, Ver::fiel, Ver::cuantizado })
            {
                f.verNotas (true, pista); f.verMidi (ver);
                for (double w : { f.tramo().duracion, f.tramo().duracion / 6, 4.0 })
                {
                    f.tramo().poner (f.tramo().duracion * 0.3, w);
                    juce::Image im (juce::Image::ARGB, ro.getWidth() * 3 / 2, ro.getHeight() * 3 / 2, true);
                    double ms = 1e9;
                    for (int v2 = 0; v2 < 3; ++v2)
                    {
                        juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (1.5f));
                        const auto t = juce::Time::getMillisecondCounterHiRes(); ro.paint (g); ms = juce::jmin (ms, juce::Time::getMillisecondCounterHiRes() - t);
                    }
                    if (ms > peorMs) { peorMs = ms; donde = "pista " + u (pista) + ", vista " + u ((int) ver) + ", " + u (w, 0) + " s"; }
                }
                if (ver == Ver::detectado || (ver == Ver::cuantizado && ! q.puedeCuantizar())) continue;
                auto* o = new juce::DynamicObject; juce::Array<juce::var> ps;
                for (const auto& x : ro.leido())
                {
                    juce::Array<juce::var> ns, bs;
                    for (const auto& n : x.notas) ns.add (juce::var (juce::Array<juce::var> { n.inicio, n.fin, n.tono, n.vel }));
                    for (const auto& c : x.bends) bs.add (juce::var (juce::Array<juce::var> { c.t, c.semitonos }));
                    ps.add (juce::var (juce::Array<juce::var> { x.nombre, ns, bs, x.rango }));
                }
                juce::Array<juce::var> pulsos; for (double t : q.rejilla().pulsos) pulsos.add (t);
                o->setProperty ("archivo", q.archivoMidi (ver == Ver::cuantizado, pista).getFullPathName()); o->setProperty ("cuantizado", ver == Ver::cuantizado); o->setProperty ("pistas", ps);
                o->setProperty ("pulsos", pulsos); o->setProperty ("periodo", q.rejilla().periodo); o->setProperty ("desfase", q.rejilla().desfase);
                indice.add (juce::var (o));
            }
        ok (peorMs < 16.0, juce::File (ruta).getParentDirectory().getFileName() + ": lo que mas tarda en dibujarse, " + u (peorMs, 1) + " ms (" + donde + ")");
    }
    salida.getChildFile ("leido.json").replaceWithText (juce::JSON::toString (juce::var (indice), true));
}

/** Capturas para revisar el dibujo a ojo: AtmTests afinacion fotos carpeta resultado.json */
int fotos (const juce::File& salida, const juce::File& json)
{
    salida.createDirectory();
    Procesador p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    const auto n = json.getParentDirectory().getFileName();
    p.ultimoAudio = p.audioResultado = json.getParentDirectory().getChildFile (n + ".wav");
    p.cargarResultado (json);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780);
    esperar ([&] { return p.picos.completo(); }, 20000);
    auto foto = [&] (const char* q) { esperar ([] { return false; }, 80); captura (e, salida.getChildFile (n + "_" + q + ".png"), 1.5f); };
    auto& l = e.tramo(); auto& r = e.vistas().rollo;
    int pista = 0;
    for (int i = 0; i < (int) p.resultado()->pistas.size(); ++i) if (l.afinacion[(size_t) i].hay) { pista = i; break; }
    e.verNotas (true, pista);
    const auto& notas = p.resultado()->pistas[(size_t) pista].notas;
    l.poner (l.duracion * 0.25, juce::jmin (l.duracion * 0.6, 10.0)); foto ("1_detectado");
    // La nota con más que contar, de cerca.
    std::map<int, int> cuantos; int mejor = 0;
    for (const auto& g : l.afinacion[(size_t) pista].gestos) if (++cuantos[g.nota] > cuantos[mejor] || g.tipo == Gesto::vibrato) mejor = g.nota;
    const auto& b = notas[(size_t) mejor];
    l.poner (b.inicio - 0.8, juce::jmax (2.0, (b.fin - b.inicio) * 2.5));
    r.mouseWheelMove (raton (r, { 500.0f, r.yTono (b.tono) }, {}, juce::ModifierKeys::altModifier), { 0.0f, 0.8f, false, false, false });
    mirar (r, { r.x ((b.inicio + b.fin) * 0.5), r.yTono (b.tono) }); foto ("2_de_cerca");
    e.verMidi (Ver::fiel); mirar (r, { r.x ((b.inicio + b.fin) * 0.5), r.yTono (b.tono) }); foto ("3_fiel");
    r.verTodo(); l.poner (l.duracion * 0.25, juce::jmin (l.duracion * 0.6, 10.0)); foto ("4_fiel_lejos");
    e.verMidi (Ver::cuantizado);
    if (! r.leido().empty()) { const auto& q = r.leido()[0].notas[r.leido()[0].notas.size() / 2]; mirar (r, { r.x (q.inicio) + 4, r.yTono (q.tono) }); }
    foto ("5_cuantizado");
    e.verMidi (Ver::detectado); l.poner (0, l.duracion); foto ("6_entero");
    if (p.resultado()->pistas.size() > 1) { e.verNotas (true, -1); l.poner (l.duracion * 0.25, 12.0); foto ("7_todas"); }
    return 0;
}
}

int pruebaAfinacion (const juce::StringArray& a)
{
    if (a[0] == "analizar") return analizar (juce::File (a[1]), juce::File (a[2]));
    if (a[0] == "fotos") return fotos (juce::File (a[1]), juce::File (a[2]));
    if (a[0].isEmpty() || a[0] == "gestos") gestos();
    if (a[0] == "vista") { auto r = a; r.removeRange (0, 2); r.removeEmptyStrings(); vista (juce::File (a[1]), r); }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
