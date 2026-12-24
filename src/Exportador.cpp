#include "Exportador.h"
#include <complex>
#include <map>

namespace
{
constexpr int ppq = 960;
constexpr double pi = juce::MathConstants<double>::pi;
/** Como round() de Python: los empates van al par. Con std::round, algún evento caería un tick más allá que en la referencia. */
double redondo (double x) { return std::nearbyint (x); }
/** ¿Son el mismo tempo, salvo que uno sea el doble del otro? */
bool mismoTempo (double x, double y, double tol)
{
    for (double k : { 0.5, 1.0, 2.0 }) if (std::abs (x * k / y - 1.0) < tol) return true;
    return false;
}
size_t masCercano (const std::vector<double>& t, double x)
{
    size_t m = 0;
    for (size_t i = 1; i < t.size(); ++i) if (std::abs (t[i] - x) < std::abs (t[m] - x)) m = i;
    return m;
}
/** El valor más repetido; si empatan, el menor. */
int moda (const std::vector<int>& v, int siVacio)
{
    std::map<int, int> n;
    for (int x : v) ++n[x];
    int mejor = siVacio, veces = 0;
    for (const auto& [x, c] : n) if (c > veces) { mejor = x; veces = c; }
    return mejor;
}
/** Recorta una nota cuando vuelve a sonar el mismo tono: el MIDI no admite dos a la vez en un canal. */
std::vector<NotaVista> sinSolapes (std::vector<NotaVista> notas, bool ligar)
{
    std::stable_sort (notas.begin(), notas.end(), [] (const auto& a, const auto& b) { return a.inicio < b.inicio; });
    std::map<int, size_t> ultima;
    for (size_t i = 0; i < notas.size(); ++i)
    {
        if (const auto u = ultima.find (notas[i].tono); u != ultima.end())
            notas[u->second].fin = juce::jmin (notas[u->second].fin, notas[i].inicio);
        ultima[notas[i].tono] = i;
    }
    std::erase_if (notas, [] (const auto& n) { return n.fin <= n.inicio; });
    // Con pitch bend, una nota acaba donde empieza la siguiente si se pisan por muy poco: el bend es de todo el canal y le daría un tirón.
    if (ligar)
        for (size_t i = 0; i + 1 < notas.size(); ++i)
            if (const auto& s = notas[i + 1]; ! s.curva.empty() && notas[i].inicio < s.inicio && s.inicio < notas[i].fin && notas[i].fin <= s.inicio + Exportador::ligadura) notas[i].fin = s.inicio;
    return notas;
}
juce::MidiMessage compasMidi (int numerador)   // el de JUCE escribe 96 fusas por negra, y lo normal son 8
{
    const juce::uint8 d[] { 0xff, 0x58, 4, (juce::uint8) numerador, 2, 24, 8 };
    return juce::MidiMessage (d, (int) std::size (d));
}
}

//==============================================================================
double Rejilla::pulso (double s) const
{
    const auto& t = pulsos;
    double x = 0.0;
    if (t.empty())          x = s / periodo;
    else if (s < t.front()) x = (s - t.front()) / periodo;
    else if (s >= t.back()) x = (double) (t.size() - 1) + (s - t.back()) / periodo;
    else
    {
        const auto i = (size_t) (std::upper_bound (t.begin(), t.end(), s) - t.begin()) - 1;
        x = (double) i + (s - t[i]) * (1.0 / (t[i + 1] - t[i]));
    }
    return juce::jmax (0.0, x + desfase);
}

double Rejilla::segundo (double x) const
{
    const auto& t = pulsos;
    x -= desfase;
    if (t.empty()) return x * periodo;
    if (x < 0) return t.front() + x * periodo;
    const auto i = (size_t) x;
    return i + 1 < t.size() ? t[i] + (x - (double) i) * (t[i + 1] - t[i]) : t.back() + (x - (double) (t.size() - 1)) * periodo;
}

Rejilla Exportador::conTempo (const Ritmo& r, double bpm, double duracion)
{
    Rejilla g;
    const double nuevo = g.periodo = 60.0 / bpm;
    g.origen = "manual"; g.estable = true;
    const bool detectado = r.claro && r.paso > 0 && ! r.pulsos.empty();
    double fase = 0.0;
    if (detectado && mismoTempo (60.0 / r.paso, bpm, 0.005))
    {
        std::complex<double> z;
        for (double p : r.pulsos) z += std::polar (1.0, 2.0 * pi * p / nuevo);
        fase = std::arg (z) / (2.0 * pi) * nuevo;
        if (std::abs (r.paso / nuevo - 1.0) > 0.25)   // los pulsos van al doble o a la mitad: basta con uno que caiga en la rejilla
            fase = std::fmod (r.pulsos.front(), nuevo);
    }
    const double fin = juce::jmax (duracion, r.pulsos.empty() ? 0.0 : r.pulsos.back(), 8.0 * nuevo);
    const int n = (int) std::ceil ((fin - fase) / nuevo) + 1;
    for (int i = 0; i < n; ++i)
        if (const double t = fase + nuevo * i; t > -0.1 * nuevo) g.pulsos.push_back (t);

    // Los tiempos fuertes solo valen si el pulso detectado va a este mismo tempo; si no, 4/4 desde el principio.
    auto cae = [&] (double x) { return std::abs (g.pulsos[masCercano (g.pulsos, x)] - x) < 0.07; };
    std::vector<double> fuertes;
    if (detectado && std::abs (60.0 / r.paso / bpm - 1.0) < 0.005) { for (double f : r.fuertes) if (cae (f)) fuertes.push_back (f); }
    else if (fase != 0.0) { for (double p : r.pulsos) if (cae (p)) { fuertes.push_back (p); break; } }
    if (fuertes.empty()) fuertes.push_back (g.pulsos.front());

    std::vector<int> indices, distancias, restos;
    for (double f : fuertes) indices.push_back ((int) masCercano (g.pulsos, f));
    for (size_t i = 1; i < indices.size(); ++i)
        if (const int d = indices[i] - indices[i - 1]; d >= 2 && d <= 7) distancias.push_back (d);
    g.compas = moda (distancias, 4);
    for (int i : indices) restos.push_back (i % g.compas);
    const int primero = moda (restos, 0);
    // Los tiempos fuertes, al principio de compás y sin posiciones negativas.
    g.desfase = juce::jmax (0, (int) std::ceil (g.pulsos.front() / nuevo - 0.1));
    while ((g.desfase + primero) % g.compas) ++g.desfase;
    return g;
}

int Exportador::pulsoDe (double x) { return (int) std::floor (x + 0.08); }

std::map<int, int> Exportador::divisionPorPulso (const std::vector<PistaVista>& pistas, const Rejilla& r, const Cuantizacion& c)
{
    std::map<int, std::vector<double>> porPulso;
    for (const auto& p : pistas) for (const auto& n : p.notas) { const double x = r.pulso (n.inicio); porPulso[pulsoDe (x)].push_back (x); }
    std::map<int, int> division;
    for (const auto& [b, xs] : porPulso)
    {
        if (c.division > 0) { division[b] = c.division; continue; }
        auto error = [&xs = xs] (int d) { double s = 0; for (double x : xs) s += std::abs (x * d - redondo (x * d)) / d; return s / (double) xs.size(); };
        // El tresillo solo gana si encaja claramente mejor y hay notas dentro del pulso que lo justifiquen.
        int dentro = 0;
        for (double x : xs) dentro += x - b > 0.15 && x - b < 0.85;
        division[b] = dentro >= 2 && error (3) < 0.6 * error (4) ? 3 : 4;
    }
    return division;
}

std::vector<PistaVista> Exportador::cuantizar (const std::vector<PistaVista>& pistas, const Rejilla& r, const Cuantizacion& c)
{
    auto division = divisionPorPulso (pistas, r, c);
    const double f = juce::jlimit (0.0, 1.0, c.fuerza);
    auto acercar = [f] (double x, double sitio) { return f >= 1.0 ? sitio : x + (sitio - x) * f; };
    std::vector<PistaVista> salida;
    for (const auto& p : pistas)
    {
        PistaVista q { p.nombre, p.bateria, {}, p.programa, {} };   // lo demás no llega al MIDI
        std::map<std::pair<double, int>, NotaVista> vistas;   // ordenadas por tiempo y tono
        for (const auto& n : p.notas)
        {
            const double a = r.pulso (n.inicio), z = r.pulso (n.fin);
            const int d = division[pulsoDe (a)];
            const double ini = acercar (a, redondo (a * d) / d), dur = p.bateria ? 1.0 / d : acercar (z - a, juce::jmax (1.0 / d, redondo ((z - a) * d) / d));
            const auto [i, nueva] = vistas.try_emplace ({ ini, n.tono }, NotaVista { ini, ini + dur, n.tono, n.vel, -1.0f, {}, n.id });
            if (! nueva) { i->second.fin = juce::jmax (i->second.fin, ini + dur); i->second.vel = juce::jmax (i->second.vel, n.vel); }
        }
        for (auto& [k, n] : vistas) q.notas.push_back (std::move (n));
        for (const auto& [a, b] : p.pedal)
            if (const double u = r.pulso (a), v = r.pulso (b), x = acercar (u, redondo (u * 4) / 4), y = acercar (v, redondo (v * 4) / 4); y > x) q.pedal.emplace_back (x, y);
        salida.push_back (std::move (q));
    }
    return salida;
}

juce::MidiFile Exportador::midi (const Resultado& r, const Rejilla& rejilla, const Opciones& o)
{
    const auto pistas = o.cuantizado ? cuantizar (r.pistas, rejilla, o.cuant) : r.pistas;   // siempre con todas: la división de cada pulso no depende de cuál se lleve
    const double bpm = o.cuantizado || o.bpmProyecto <= 0 ? rejilla.bpm() : o.bpmProyecto;
    auto tick = [&] (double x) { return o.cuantizado ? redondo (x * ppq) : redondo (x * bpm / 60.0 * ppq); };

    juce::MidiFile f;
    f.setTicksPerQuarterNote (ppq);
    juce::MidiMessageSequence maestra;
    maestra.addEvent (juce::MidiMessage::tempoMetaEvent ((int) redondo (60.0e6 / bpm)));
    maestra.addEvent (compasMidi (rejilla.compas));
    f.addTrack (maestra);

    // Todas las pistas acaban a la vez, en un final de compás: Live corta cada clip en su última nota, y en bucle se irían desfasando.
    // Un audio que se pasa por muy poco de un compás exacto es un bucle de ese largo.
    const double compas = rejilla.compas * ppq, fin = juce::jmax (1.0, std::ceil ((tick (o.cuantizado ? rejilla.pulso (r.duracion) : r.duracion) - ppq / 10) / compas)) * compas;
    auto hasta = [&] (double a, double b) { return a < fin && b > fin && b <= fin + ppq / 2 ? fin : b; };
    auto finNota = [&] (const NotaVista& n) { const double a = tick (n.inicio); return hasta (a, juce::jmax (a + 1.0, tick (n.fin))); };
    double ultimo = 0;
    for (const auto& p : pistas)
    {
        for (const auto& n : sinSolapes (p.notas, ! o.cuantizado)) ultimo = juce::jmax (ultimo, finNota (n));
        for (const auto& [a, b] : p.pedal) ultimo = juce::jmax (ultimo, hasta (tick (a), tick (b)));
    }
    const double final = juce::jmax (fin, std::ceil (ultimo / compas) * compas);

    int k = 0;
    for (int i = 0; i < (int) pistas.size(); ++i)
    {
        const auto& p = pistas[(size_t) i];
        if (p.notas.empty() || (o.pista >= 0 && i != o.pista)) continue;
        const int libre = k % 15, canal = p.bateria ? 10 : libre + (libre >= 9 ? 2 : 1);   // el 10 es el de la batería
        if (! p.bateria) ++k;

        struct Evento { double t; int orden; juce::MidiMessage m; };   // en el mismo instante: apagar, control y, al final, atacar
        std::vector<Evento> ev;
        const bool conBend = ! o.cuantizado && std::any_of (p.notas.begin(), p.notas.end(), [] (const auto& n) { return ! n.curva.empty(); });
        if (! p.bateria) ev.push_back ({ 0.0, 0, juce::MidiMessage::programChange (canal, p.programa) });
        if (conBend)
            for (const auto& [cc, v] : std::initializer_list<std::pair<int, int>> { { 101, 0 }, { 100, 0 }, { 6, o.bend }, { 38, 0 }, { 101, 127 }, { 100, 127 } })
                ev.push_back ({ 0.0, 0, juce::MidiMessage::controllerEvent (canal, cc, v) });
        for (const auto& n : sinSolapes (p.notas, ! o.cuantizado))
        {
            const double a = tick (n.inicio), b = finNota (n);
            ev.push_back ({ a, 3, juce::MidiMessage::noteOn (canal, n.tono, (juce::uint8) n.vel) });
            ev.push_back ({ b, 1, juce::MidiMessage::noteOff (canal, n.tono, (juce::uint8) 0) });
            if (! conBend) continue;
            auto bend = [&] (double t, int v) { if (t >= a && t < b) ev.push_back ({ t, 2, juce::MidiMessage::pitchWheel (canal, v + 8192) }); return t >= a && t < b; };
            if (n.curva.empty()) { bend (a, 0); continue; }
            int previo = 1 << 20;
            for (size_t j = 0; j < n.curva.size(); ++j)
            {
                const int v = (int) juce::jlimit (-8192.0, 8191.0, redondo ((double) n.curva[j].semitonos / o.bend * 8192.0));
                if (std::abs (v - previo) >= juce::jmax (2, 80 / o.bend) && bend (j == 0 ? a : tick (n.curva[j].t), v)) previo = v;
            }
        }
        for (const auto& [a, b] : p.pedal)
        {
            ev.push_back ({ tick (a), 2, juce::MidiMessage::controllerEvent (canal, 64, 127) });
            ev.push_back ({ hasta (tick (a), tick (b)), 1, juce::MidiMessage::controllerEvent (canal, 64, 0) });
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const auto& x, const auto& y) { return x.t != y.t ? x.t < y.t : x.orden < y.orden; });

        juce::MidiMessageSequence s;
        s.addEvent (juce::MidiMessage::textMetaEvent (3, p.nombre));
        for (auto& e : ev) s.addEvent (e.m.withTimeStamp (e.t));
        // Live no hace caso a la marca de fin de pista, pero sí a un evento: se repite el apagado de la última nota, que ni suena ni se ve.
        if (const auto t = sinSolapes (p.notas, ! o.cuantizado); ! t.empty() && ev.back().t < final)
            s.addEvent (juce::MidiMessage::noteOff (canal, t.back().tono, (juce::uint8) 0).withTimeStamp (final));
        f.addTrack (s);
    }
    return f;
}

std::vector<Exportador::PistaLeida> Exportador::leer (const juce::MidiFile& f, const Rejilla& r, bool cuantizado)
{
    double porPulso = 0.5;                                  // segundos; el tempo es uno para todo el archivo
    if (const auto* t = f.getTrack (0))
        for (const auto* e : *t) if (e->message.isTempoMetaEvent()) porPulso = e->message.getTempoSecondsPerQuarterNote();
    auto segundos = [&] (double tick) { const double x = tick / f.getTimeFormat(); return cuantizado ? r.segundo (x) : x * porPulso; };
    std::vector<PistaLeida> sal;
    for (int k = 1; k < f.getNumTracks(); ++k)
    {
        PistaLeida p;
        std::map<int, size_t> abiertas;
        int rpn[2] { 127, 127 };
        for (const auto* e : *f.getTrack (k))
        {
            const auto& m = e->message;
            const double t = segundos (m.getTimeStamp());
            if (m.isTrackNameEvent()) p.nombre = m.getTextFromTextMetaEvent();
            else if (m.isNoteOn())
            {
                p.bateria = m.getChannel() == 10;
                abiertas[m.getNoteNumber()] = p.notas.size();
                p.notas.push_back ({ t, t, m.getNoteNumber(), m.getVelocity(), -1.0f, {}, -1 });
            }
            else if (m.isNoteOff())
            {
                if (const auto i = abiertas.find (m.getNoteNumber()); i != abiertas.end()) { p.notas[i->second].fin = t; abiertas.erase (i); }
            }
            else if (m.isController())
            {
                const int c = m.getControllerNumber(), v = m.getControllerValue();
                if (c == 101 || c == 100) rpn[c - 100] = v;
                else if (c == 6 && rpn[0] == 0 && rpn[1] == 0) p.rango = v;
            }
            else if (m.isPitchWheel()) p.bends.push_back ({ t, (m.getPitchWheelValue() - 8192) / 8192.0 * (p.rango > 0 ? p.rango : 2) });
        }
        sal.push_back (std::move (p));
    }
    return sal;
}

juce::MidiFile Exportador::separar (const juce::MidiFile& todo, int cual)
{
    juce::MidiFile f;
    f.setTicksPerQuarterNote (todo.getTimeFormat());
    for (int i : { 0, cual + 1 })
        if (const auto* t = todo.getTrack (i)) f.addTrack (*t);
    return f;
}
