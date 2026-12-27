#include "Edicion.h"
#include <map>

namespace
{
constexpr double paso = 0.005;
constexpr int formato = 1;
/** La misma nota, salvo lo que se pierde al sumar y restar tiempos. */
bool casi (const NotaVista& a, const NotaVista& b)
{
    auto cerca = [] (double x, double y) { return std::abs (x - y) < 1.0e-7; };
    return a.tono == b.tono && a.vel == b.vel && a.curva.size() == b.curva.size() && std::abs (a.exacto - b.exacto) < 1.0e-3f && cerca (a.inicio, b.inicio) && cerca (a.fin, b.fin)
           && std::equal (a.curva.begin(), a.curva.end(), b.curva.begin(), [&] (const auto& p, const auto& q) { return cerca (p.t, q.t) && cerca (p.semitonos, q.semitonos); });
}
/** La misma nota, esté en la pista que esté. */
bool misma (const NotaVista& a, const NotaVista& b)
{
    return a.inicio == b.inicio && a.fin == b.fin && a.tono == b.tono && a.vel == b.vel && a.exacto == b.exacto && a.curva == b.curva;
}
bool antesQue (const NotaVista& a, const NotaVista& b) { return a.inicio != b.inicio ? a.inicio < b.inicio : a.id < b.id; }
}

//==============================================================================
void Edicion::nuevo (Datos d)
{
    original = ahora = std::move (d);
    hechos.clear(); deshechos.clear();
    distintas.clear(); marcadas.clear(); siguiente.clear(); versiones.clear();
    cuenta = 0;
    if (original)
    {
        distintas.resize (original->pistas.size());
        marcadas.resize (original->pistas.size());
        versiones.assign (original->pistas.size(), 0);
        for (const auto& p : original->pistas) siguiente.push_back ((int) p.notas.size());
    }
}

const NotaVista* Edicion::enSuSitio (Cual c) const
{
    return juce::isPositiveAndBelow (c.id, detectadasEn (c.pista)) ? &original->pistas[(size_t) c.pista].notas[(size_t) c.id] : nullptr;
}

const NotaVista* Edicion::detectada (Cual c) const
{
    const auto o = origen (c);
    return o ? enSuSitio (*o) : nullptr;
}

bool Edicion::aplicar (const Paso& pedido)
{
    if (ahora == nullptr) return false;
    Paso hecho;
    int total = (int) ahora->pistas.size();
    std::map<int, Rasgos> quedan;                            // cómo acaba cada pista que cambia
    for (const auto& c : pedido.pistas)
    {
        if (! c.despues || c.pista < 0 || c.pista > total || c.pista >= maxPistas || quedan.contains (c.pista)) continue;
        CambioPista x { c.pista, {}, c.despues };
        if (c.pista < total) x.antes = ahora->pistas[(size_t) c.pista].rasgos(); else ++total;
        if (x.antes == x.despues) continue;
        quedan[c.pista] = *c.despues;
        hecho.pistas.push_back (std::move (x));
    }
    const std::set<int> ninguna;
    for (int i = 0; i < total; ++i)
    {
        std::map<int, NotaVista> antes, notas;               // antes: solo las que cambian y ya existían
        std::set<int> tocadas, tonos;
        bool toca = false;
        for (const auto& c : pedido.notas) toca = toca || c.pista == i;
        if (! toca) continue;
        const bool habia = i < (int) ahora->pistas.size();
        const auto& suyas = habia ? distintas[(size_t) i] : ninguna;
        const bool fuera = quedan.contains (i) ? quedan[i].quitada : ahora->pistas[(size_t) i].quitada;   // en una pista quitada no puede quedar nada
        if (habia) for (const auto& n : ahora->pistas[(size_t) i].notas) notas.emplace (n.id, n);
        auto recordar = [&] (int id) { if (tocadas.insert (id).second) if (const auto n = notas.find (id); n != notas.end()) antes.emplace (id, n->second); };   // como estaba antes de este cambio
        std::set<int> nuevas;
        for (const auto& c : pedido.notas)
        {
            if (c.pista != i) continue;
            const int id = c.despues ? c.despues->id : c.antes ? c.antes->id : -1;
            if (id < 0) continue;
            recordar (id); nuevas.insert (id);
            if (! c.despues || fuera) { notas.erase (id); continue; }
            auto n = *c.despues;
            n.tono = juce::jlimit (0, 127, n.tono); n.vel = juce::jlimit (1, 127, n.vel);
            n.inicio = juce::jmax (0.0, n.inicio);
            const auto* o = detectada ({ i, id });
            const bool deAntes = c.antes || id >= deOtra;    // una que ya existía, aquí o en otra pista
            if (! deAntes) n.inicio = juce::jlimit (0.0, juce::jmax (0.0, original->duracion - minima), n.inicio);
            if (n.fin > original->duracion && ! (c.antes && c.antes->fin >= n.fin) && ! (o != nullptr && o->fin >= n.fin)) { n.fin = original->duracion; Editar::recortarCurva (n); }   // después del audio no hay nada
            n.fin = juce::jmax (n.inicio + 0.001, n.fin);
            if (o != nullptr && casi (n, *o)) { n = *o; n.id = id; }
            tonos.insert (n.tono);
            notas.insert_or_assign (id, std::move (n));
        }
        // Las del mismo tono que ahora se pisan.
        for (int tono : tonos)
        {
            std::vector<int> f;
            for (const auto& [id, n] : notas) if (n.tono == tono) f.push_back (id);
            std::sort (f.begin(), f.end(), [&] (int a, int b) { return antesQue (notas[a], notas[b]); });
            for (size_t k = 0; k + 1 < f.size();)
            {
                auto &a = notas[f[k]], &b = notas[f[k + 1]];
                if (a.fin <= b.inicio || (! nuevas.contains (a.id) && ! nuevas.contains (b.id))) { ++k; continue; }
                if (b.inicio - a.inicio < 0.005)
                {
                    const size_t sobra = nuevas.contains (a.id) && ! nuevas.contains (b.id) ? k + 1 : ! nuevas.contains (a.id) ? k : a.fin - a.inicio < b.fin - b.inicio ? k : k + 1;
                    recordar (f[sobra]);
                    notas.erase (f[sobra]); f.erase (f.begin() + (std::ptrdiff_t) sobra);
                    if (sobra == k && k > 0) --k;
                    continue;
                }
                recordar (a.id);
                a.fin = b.inicio;
                Editar::recortarCurva (a);
                ++k;
            }
        }
        // Al escribir el MIDI, una nota acaba donde empieza la siguiente si la pisa por muy poco y esa lleva curva. Aquí también, para que se vea.
        {
            std::vector<int> f;
            for (const auto& [id, n] : notas) f.push_back (id);
            std::sort (f.begin(), f.end(), [&] (int a, int b) { return antesQue (notas[a], notas[b]); });
            auto suya = [&] (int id) { return nuevas.contains (id) || suyas.contains (id) || tocadas.contains (id); };
            for (size_t k = 0; k + 1 < f.size(); ++k)
                if (auto &a = notas[f[k]], &b = notas[f[k + 1]]; ! b.curva.empty() && a.inicio < b.inicio && a.fin > b.inicio && a.fin <= b.inicio + Exportador::ligadura && (suya (a.id) || suya (b.id)))
                    { recordar (a.id); a.fin = b.inicio; Editar::recortarCurva (a); }
        }
        for (int id : tocadas)
        {
            Cambio c { i, {}, {} };
            if (const auto a = antes.find (id); a != antes.end()) c.antes = a->second;
            if (const auto n = notas.find (id); n != notas.end()) c.despues = n->second;
            if (c.antes != c.despues) hecho.notas.push_back (std::move (c));
        }
    }
    if (hecho.vacio()) return false;
    poner (hecho, false);
    recordar (std::move (hecho));
    return true;
}

void Edicion::recordar (Paso s)
{
    hechos.push_back (std::move (s));
    if (hechos.size() > pasos) hechos.erase (hechos.begin());
    deshechos.clear();
    ++apuntes;
}

namespace
{
/** nada = se borra. */
void ponerNotas (std::vector<NotaVista>& notas, const std::map<int, const NotaVista*>& nuevas)
{
    std::erase_if (notas, [&] (const auto& n) { return nuevas.contains (n.id); });
    for (const auto& [id, n] : nuevas) if (n != nullptr) notas.push_back (*n);
    std::stable_sort (notas.begin(), notas.end(), antesQue);
}
}

void Edicion::poner (const Paso& que, bool alReves)
{
    auto r = std::make_shared<Resultado> (*ahora);
    // Primero aparecen las pistas nuevas; después, las notas; y al final desaparecen las que sobran, ya vacías.
    for (const auto& c : que.pistas)
        if (const auto& x = alReves ? c.antes : c.despues; x)
        {
            if (c.pista == (int) r->pistas.size())
            {
                r->pistas.emplace_back();
                distintas.emplace_back(); marcadas.emplace_back(); siguiente.push_back (0); versiones.push_back (0);
            }
            r->pistas[(size_t) c.pista].poner (*x);
            versiones[(size_t) c.pista] = ++contador;
        }
    for (int i = 0; i < (int) r->pistas.size(); ++i)
    {
        std::map<int, const NotaVista*> nuevas;
        for (const auto& c : que.notas)
            if (c.pista == i)
            {
                const auto& n = alReves ? c.antes : c.despues;
                nuevas[(n ? *n : alReves ? *c.despues : *c.antes).id] = n ? &*n : nullptr;
            }
        if (nuevas.empty()) continue;
        versiones[(size_t) i] = ++contador;
        auto& d = distintas[(size_t) i];
        for (const auto& [id, n] : nuevas)
        {
            if (id < deOtra) siguiente[(size_t) i] = juce::jmax (siguiente[(size_t) i], id + 1);
            const auto* o = enSuSitio ({ i, id });
            if ((n == nullptr) != (o == nullptr) || (n != nullptr && *n != *o)) d.insert (id); else d.erase (id);
        }
        if (d.empty() && i < (int) original->pistas.size()) r->pistas[(size_t) i].notas = original->pistas[(size_t) i].notas;   // en el mismo orden que salieron del motor
        else ponerNotas (r->pistas[(size_t) i].notas, nuevas);
    }
    for (auto c = que.pistas.rbegin(); c != que.pistas.rend(); ++c)
        if (! (alReves ? c->antes : c->despues) && c->pista == (int) r->pistas.size() - 1)
        {
            r->pistas.pop_back(); distintas.pop_back(); marcadas.pop_back(); siguiente.pop_back(); versiones.pop_back();
        }
    bool igual = r->pistas.size() == original->pistas.size();
    for (size_t i = 0; igual && i < r->pistas.size(); ++i) igual = distintas[i].empty() && r->pistas[i].rasgos() == original->pistas[i].rasgos();
    ahora = igual ? original : std::move (r);
    contar();
}

void Edicion::contar()
{
    std::set<Cual> fuera;                                    // las detectadas que ahora están en otra pista
    for (int i = 0; i < (int) ahora->pistas.size(); ++i)
        for (const auto& n : ahora->pistas[(size_t) i].notas) if (n.id >= deOtra) if (const auto o = origen ({ i, n.id })) fuera.insert (*o);
    cuenta = 0;
    for (int i = 0; i < (int) ahora->pistas.size(); ++i)
    {
        auto quedan = distintas[(size_t) i];
        auto& m = marcadas[(size_t) i];
        m.clear();
        if (! quedan.empty())
            for (const auto& n : ahora->pistas[(size_t) i].notas)
                if (quedan.erase (n.id) > 0)
                    if (const auto* o = detectada ({ i, n.id }); o == nullptr || ! misma (*o, n)) m.insert (n.id);
        if (! ahora->pistas[(size_t) i].quitada)
            for (int id : quedan) if (! fuera.contains ({ i, id })) m.insert (id);   // borradas
        cuenta += (int) m.size();
    }
}

bool Edicion::deshacer()
{
    if (hechos.empty()) return false;
    poner (hechos.back(), true);
    deshechos.push_back (std::move (hechos.back())); hechos.pop_back();
    return true;
}
bool Edicion::rehacer()
{
    if (deshechos.empty()) return false;
    poner (deshechos.back(), false);
    hechos.push_back (std::move (deshechos.back())); deshechos.pop_back();
    return true;
}

bool Edicion::restaurarTodo()
{
    return hayCambios() && cargar ({}, {}, true);
}

//==============================================================================
namespace
{
void escribirCambios (juce::OutputStream& m, const std::map<int, const NotaVista*>& cambian)
{
    m.writeInt ((int) cambian.size());
    for (const auto& [id, x] : cambian)
    {
        m.writeInt (id); m.writeBool (x != nullptr);
        if (x == nullptr) continue;
        m.writeDouble (x->inicio); m.writeDouble (x->fin); m.writeByte ((char) x->tono); m.writeByte ((char) x->vel); m.writeFloat (x->exacto);
        m.writeInt ((int) x->curva.size());
        for (const auto& q : x->curva) { m.writeDouble (q.t); m.writeDouble (q.semitonos); }
    }
}

/** Lo que cambia de «de» a «a», en orden. Devuelve cuántas. */
int escribir (juce::OutputStream& m, const std::vector<NotaVista>& de, const std::vector<NotaVista>& a)
{
    std::map<int, const NotaVista*> cambian;
    for (const auto& x : de) cambian[x.id] = nullptr;
    for (const auto& x : a)
        if (x.id < (int) de.size() && x == de[(size_t) x.id]) cambian.erase (x.id); else cambian[x.id] = &x;
    escribirCambios (m, cambian);
    return (int) cambian.size();
}

using Leidas = std::map<int, std::optional<NotaVista>>;     // sin nota, borrada
/** Al revés. Falso si los datos están dañados. */
bool leerCambios (juce::MemoryInputStream& m, int detectadas, Leidas& leidas)
{
    auto quedan = [&m] (juce::int64 n) { return n >= 0 && m.getNumBytesRemaining() >= n; };
    if (! quedan (4)) return false;
    const int n = m.readInt();
    if (! quedan ((juce::int64) n * 5)) return false;
    for (int k = 0, anterior = -1; k < n; ++k)
    {
        if (! quedan (5)) return false;
        const int id = m.readInt();
        if (id <= anterior) return false;
        anterior = id;
        auto& x = leidas[id];
        if (! m.readBool()) { if (id >= detectadas) return false; continue; }
        if (! quedan (26)) return false;
        x.emplace();
        x->id = id; x->inicio = m.readDouble(); x->fin = m.readDouble(); x->tono = m.readByte(); x->vel = m.readByte(); x->exacto = m.readFloat();
        const int puntos = m.readInt();
        if (! std::isfinite (x->inicio) || ! std::isfinite (x->fin) || ! std::isfinite (x->exacto) || x->inicio < 0 || x->fin <= x->inicio || x->fin > 1.0e6 || x->tono < 0 || x->vel < 1 || ! quedan ((juce::int64) puntos * 16)) return false;
        for (int q = 0; q < puntos; ++q)
        {
            PuntoCurva y { m.readDouble(), 0.0 };
            y.semitonos = m.readDouble();
            if (! std::isfinite (y.t) || ! std::isfinite (y.semitonos) || std::abs (y.semitonos) > 128.0) return false;
            x->curva.push_back (y);
        }
    }
    return true;
}

/** Pone los cambios sobre las notas detectadas. Falso si los datos están dañados. */
bool leerNotas (juce::MemoryInputStream& m, std::vector<NotaVista>& notas)
{
    Leidas leidas;
    if (! leerCambios (m, (int) notas.size(), leidas)) return false;
    std::map<int, const NotaVista*> nuevas;
    for (const auto& [id, x] : leidas) nuevas[id] = x ? &*x : nullptr;
    if (! nuevas.empty()) ponerNotas (notas, nuevas);
    return true;
}

juce::MemoryBlock comprimir (const juce::MemoryOutputStream& m)
{
    juce::MemoryBlock b;
    juce::MemoryOutputStream z (b, false);
    { juce::GZIPCompressorOutputStream g (z, 6); g.write (m.getData(), m.getDataSize()); }
    z.flush();
    return b;
}
juce::MemoryBlock descomprimir (const juce::MemoryBlock& b)
{
    juce::MemoryInputStream z (b, false);
    juce::GZIPDecompressorInputStream g (z);
    juce::MemoryBlock todo;
    { juce::MemoryOutputStream s (todo, false); s.writeFromInputStream (g, 512 * 1024 * 1024); }
    return todo;
}
}

juce::MemoryBlock Edicion::guardar (const Resultado& o, const Resultado& c)
{
    juce::MemoryOutputStream m;
    m.writeInt (formato);
    m.writeInt ((int) o.pistas.size());
    for (const auto& p : o.pistas) m.writeInt ((int) p.notas.size());
    int total = 0;
    for (size_t i = 0; i < o.pistas.size(); ++i) total += escribir (m, o.pistas[i].notas, c.pistas[i].notas);
    return total == 0 ? juce::MemoryBlock() : comprimir (m);
}

juce::ValueTree Edicion::guardarPistas (const Resultado& o, const Resultado& c)
{
    juce::ValueTree t ("PISTAS");
    for (int i = 0; i < (int) c.pistas.size(); ++i)
    {
        const bool nueva = i >= (int) o.pistas.size();
        const auto& p = c.pistas[(size_t) i];
        const auto r = p.rasgos(), antes = nueva ? Rasgos {} : o.pistas[(size_t) i].rasgos();
        if (! nueva && r == antes) continue;
        juce::ValueTree x ("P");
        x.setProperty ("i", i, nullptr);
        x.setProperty ("nombre", r.nombre, nullptr);
        x.setProperty ("instrumento", r.instrumento, nullptr);
        x.setProperty ("programa", r.programa, nullptr);
        x.setProperty ("bateria", r.bateria, nullptr);
        x.setProperty ("quitada", r.quitada, nullptr);
        x.setProperty ("separadas", r.separadas.joinIntoString ("|"), nullptr);
        if (r.pedal != antes.pedal)
        {
            juce::MemoryOutputStream m;
            for (const auto& [a, b] : r.pedal) { m.writeDouble (a); m.writeDouble (b); }
            x.setProperty ("pedal", m.getMemoryBlock(), nullptr);
        }
        if (nueva && ! p.notas.empty())
        {
            juce::MemoryOutputStream m;
            escribir (m, {}, p.notas);
            x.setProperty ("notas", comprimir (m), nullptr);
        }
        t.appendChild (x, nullptr);
    }
    return t.getNumChildren() > 0 ? t : juce::ValueTree();
}

std::optional<Resultado> Edicion::leer (const juce::MemoryBlock& b, const juce::ValueTree& pistas) const
{
    auto r = *original;
    if (! b.isEmpty())
    {
        const auto todo = descomprimir (b);
        juce::MemoryInputStream m (todo, false);
        auto quedan = [&m] (juce::int64 n) { return m.getNumBytesRemaining() >= n; };
        if (! quedan (8) || m.readInt() != formato || m.readInt() != (int) original->pistas.size()) return {};
        for (const auto& p : original->pistas) if (! quedan (4) || m.readInt() != (int) p.notas.size()) return {};
        for (auto& p : r.pistas) if (! leerNotas (m, p.notas)) return {};
    }
    // Las pistas van aparte. Si eso está dañado, se conservan al menos las notas.
    auto conPistas = r;
    auto leerPistas = [&]
    {
        for (const auto x : pistas)
        {
            const int i = x["i"];
            if (i < 0 || i > (int) conPistas.pistas.size() || i >= maxPistas) return false;
            const bool nueva = i == (int) conPistas.pistas.size();
            if (nueva) conPistas.pistas.emplace_back();
            auto& p = conPistas.pistas[(size_t) i];
            auto q = p.rasgos();
            q.nombre = x["nombre"].toString().substring (0, 200);
            q.instrumento = x["instrumento"].toString().substring (0, 200);
            q.programa = juce::jlimit (0, 127, (int) x["programa"]);
            if (nueva) q.bateria = x["bateria"];
            q.quitada = x["quitada"];
            q.separadas.clear();
            for (const auto& s : juce::StringArray::fromTokens (x["separadas"].toString(), "|", {})) if (original->separadas.contains (s)) q.separadas.addIfNotAlreadyThere (s);
            if (x.hasProperty ("pedal"))
            {
                q.pedal.clear();
                if (const auto* d = x["pedal"].getBinaryData())
                {
                    juce::MemoryInputStream m (*d, false);
                    while (m.getNumBytesRemaining() >= 16)
                    {
                        const double a = m.readDouble(), z = m.readDouble();
                        if (! std::isfinite (a) || ! std::isfinite (z) || a < 0 || z <= a || z > 1.0e6) return false;
                        q.pedal.emplace_back (a, z);
                    }
                }
            }
            if (nueva)
                if (const auto* d = x["notas"].getBinaryData())
                {
                    const auto todo = descomprimir (*d);
                    juce::MemoryInputStream m (todo, false);
                    if (! leerNotas (m, p.notas)) return false;
                }
            if (q.nombre.trim().isEmpty()) return false;
            if (! p.notas.empty()) q.quitada = false;        // una versión anterior ha podido añadir notas en ella
            p.poner (q);
        }
        return true;
    };
    if (pistas.isValid() && leerPistas()) return conPistas;
    return r;
}

Paso Edicion::diferencia (const Resultado& de, const Resultado& a)
{
    Paso s;
    for (int i = 0; i < (int) juce::jmax (de.pistas.size(), a.pistas.size()); ++i)
    {
        const auto* x = i < (int) de.pistas.size() ? &de.pistas[(size_t) i] : nullptr;
        const auto* y = i < (int) a.pistas.size() ? &a.pistas[(size_t) i] : nullptr;
        CambioPista c { i, {}, {} };
        if (x != nullptr) c.antes = x->rasgos();
        if (y != nullptr) c.despues = y->rasgos();
        if (c.antes != c.despues) s.pistas.push_back (std::move (c));
        std::map<int, std::pair<const NotaVista*, const NotaVista*>> d;
        if (x != nullptr) for (const auto& n : x->notas) d[n.id].first = &n;
        if (y != nullptr) for (const auto& n : y->notas) d[n.id].second = &n;
        for (const auto& [id, n] : d)
        {
            if (n.first != nullptr && n.second != nullptr && *n.first == *n.second) continue;
            Cambio k { i, {}, {} };
            if (n.first != nullptr) k.antes = *n.first;
            if (n.second != nullptr) k.despues = *n.second;
            s.notas.push_back (std::move (k));
        }
    }
    return s;
}

bool Edicion::cargar (const juce::MemoryBlock& b, const juce::ValueTree& pistas, bool conPaso)
{
    if (original == nullptr) return false;
    const auto pedido = leer (b, pistas);
    if (! pedido) return false;
    auto s = diferencia (*ahora, *pedido);
    if (s.vacio()) return true;
    poner (s, false);
    if (conPaso) recordar (std::move (s));
    else { hechos.clear(); deshechos.clear(); }
    return true;
}

namespace
{
juce::String huella (const PistaVista& p)
{
    juce::MemoryOutputStream m;
    m.writeBool (p.bateria);
    for (const auto& n : p.notas) { m.writeInt (juce::roundToInt (n.inicio * 1000.0)); m.writeInt (juce::roundToInt (n.fin * 1000.0)); m.writeInt (n.tono); m.writeInt (n.vel); }
    juce::uint64 h = 14695981039346656037ull;               // FNV-1a
    const auto* d = static_cast<const juce::uint8*> (m.getData());
    for (size_t i = 0; i < m.getDataSize(); ++i) h = (h ^ d[i]) * 1099511628211ull;
    return juce::String::toHexString ((juce::int64) h);
}
}

juce::String Edicion::huellas (const Resultado& r)
{
    juce::StringArray s;
    for (const auto& p : r.pistas) s.add (huella (p) + " " + p.nombre.replaceCharacters ("\r\n", "  "));
    return s.joinIntoString ("\n");
}

std::optional<Edicion::Encaje> Edicion::cargarLoQueEncaje (const juce::MemoryBlock& b, const juce::ValueTree& pistas, const juce::String& textoHuellas)
{
    if (original == nullptr) return {};
    const int ahoraHay = (int) original->pistas.size();
    const auto lineas = juce::StringArray::fromTokens (textoHuellas, "\n", {});
    const bool conHuellas = textoHuellas.isNotEmpty();

    // Lo que se guardó, tal cual: cuántas notas tenía cada pista y qué cambiaba en ella.
    int habia = conHuellas ? lineas.size() : ahoraHay;
    std::vector<int> cuantasNotas;
    std::vector<Leidas> cambios;
    if (! b.isEmpty())
    {
        const auto todo = descomprimir (b);
        juce::MemoryInputStream m (todo, false);
        if (m.getNumBytesRemaining() < 8 || m.readInt() != formato) return {};
        const int n = m.readInt();
        if (n < 0 || n > maxPistas || (conHuellas && n != habia) || m.getNumBytesRemaining() < (juce::int64) n * 4) return {};
        habia = n;
        for (int i = 0; i < n; ++i) cuantasNotas.push_back (m.readInt());
        cambios.resize ((size_t) n);
        for (int i = 0; i < n; ++i) if (! leerCambios (m, cuantasNotas[(size_t) i], cambios[(size_t) i])) return {};
    }
    if (habia > maxPistas) return {};
    cambios.resize ((size_t) habia);

    // Qué pista de ahora es cada una de las de entonces.
    std::map<int, int> van;
    if (conHuellas)
    {
        std::vector<juce::String> son;
        for (const auto& p : original->pistas) son.push_back (huella (p));
        std::set<int> usadas;
        const auto busca = [&] (int i, int j) { if (! van.contains (i) && ! usadas.contains (j) && lineas[i].upToFirstOccurrenceOf (" ", false, false) == son[(size_t) j]) { van[i] = j; usadas.insert (j); } };
        for (int i = 0; i < juce::jmin (habia, ahoraHay); ++i) busca (i, i);
        for (int i = 0; i < habia; ++i) for (int j = 0; j < ahoraHay; ++j) busca (i, j);
    }
    else if (habia == ahoraHay)
        for (int i = 0; i < habia; ++i)
            if (cuantasNotas.empty() || cuantasNotas[(size_t) i] == (int) original->pistas[(size_t) i].notas.size()) van[i] = i;

    // Las creadas van detrás de las detectadas, y sus notas, con ellas.
    std::map<int, juce::ValueTree> rasgos;
    for (const auto x : pistas)
    {
        const int i = x["i"];
        if (i < 0 || i >= maxPistas || rasgos.contains (i) || (i >= habia && i != (int) cambios.size())) return {};
        rasgos[i] = x;
        if (i < habia) continue;
        cambios.emplace_back();
        if (const auto* d = x["notas"].getBinaryData())
        {
            const auto todo = descomprimir (*d);
            juce::MemoryInputStream m (todo, false);
            if (! leerCambios (m, 0, cambios.back())) return {};
        }
    }

    // Las que se pasaron notas dependen unas de otras: si una no encaja, se quedarían notas repetidas o perdidas.
    const int todas = (int) cambios.size();
    std::vector<int> grupo;
    for (int i = 0; i < todas; ++i) grupo.push_back (i);
    for (int i = 0; i < todas; ++i)
        for (const auto& [id, n] : cambios[(size_t) i])
            if (id >= deOtra)
            {
                const int de = id / deOtra - 1;
                if (de >= habia) return {};
                const int a = grupo[(size_t) i], z = grupo[(size_t) de];
                if (a != z) std::replace (grupo.begin(), grupo.end(), a, z);
            }
    std::set<int> rotos;
    for (int i = 0; i < habia; ++i) if (! van.contains (i)) rotos.insert (grupo[(size_t) i]);

    Encaje e { van, {} };
    // La que ha salido con otras notas sigue siendo la misma pista si está en su sitio y, si se sabe, se llama igual: su S y su M valen.
    if (habia == ahoraHay)
        for (int i = 0; i < habia; ++i)
            if (! van.contains (i) && (! conHuellas || lineas[i].fromFirstOccurrenceOf (" ", false, false) == original->pistas[(size_t) i].nombre)
                && std::none_of (van.begin(), van.end(), [i] (const auto& v) { return v.second == i; })) e.pistas[i] = i;
    std::vector<const Leidas*> notasDe ((size_t) ahoraHay, nullptr);
    std::vector<std::pair<int, int>> creadas;                // de entonces, de ahora
    juce::ValueTree otras ("PISTAS");
    bool algo = false;
    const auto conIds = [&] (const Leidas& l)
    {
        std::map<int, const NotaVista*> m;
        for (const auto& [id, n] : l) m[id >= deOtra ? (van.at (id / deOtra - 1) + 1) * deOtra + id % deOtra : id] = n ? &*n : nullptr;
        return m;
    };
    std::map<int, juce::ValueTree> puestas;                  // por orden de las de ahora
    for (int i = 0; i < todas; ++i)
    {
        const bool creada = i >= habia, cambiada = creada || ! cambios[(size_t) i].empty() || rasgos.contains (i);
        if (! cambiada) continue;
        if (rotos.contains (grupo[(size_t) i]))
        {
            auto nombre = rasgos.contains (i) ? rasgos[i]["nombre"].toString() : conHuellas ? lineas[i].fromFirstOccurrenceOf (" ", false, false) : i < ahoraHay ? original->pistas[(size_t) i].nombre : juce::String();
            e.fuera.addIfNotAlreadyThere (nombre.trim().isEmpty() ? "Pista " + juce::String (i + 1) : nombre);
            continue;
        }
        algo = true;
        const int j = creada ? ahoraHay + (int) creadas.size() : van.at (i);
        if (creada) { creadas.emplace_back (i, j); e.pistas[i] = j; }
        else notasDe[(size_t) j] = &cambios[(size_t) i];
        if (! rasgos.contains (i)) continue;
        auto x = rasgos[i].createCopy();
        x.setProperty ("i", j, nullptr);
        if (creada && ! cambios[(size_t) i].empty())
        {
            juce::MemoryOutputStream m;
            escribirCambios (m, conIds (cambios[(size_t) i]));
            x.setProperty ("notas", comprimir (m), nullptr);
        }
        puestas[j] = x;
    }
    if (! algo) return {};
    for (const auto& [j, x] : puestas) otras.appendChild (x, nullptr);

    // Escrito como si fuera de esta conversión, se lee por el camino de siempre.
    juce::MemoryOutputStream m;
    m.writeInt (formato);
    m.writeInt (ahoraHay);
    for (const auto& p : original->pistas) m.writeInt ((int) p.notas.size());
    for (const auto* l : notasDe) escribirCambios (m, l != nullptr ? conIds (*l) : std::map<int, const NotaVista*> {});
    if (! cargar (comprimir (m), otras, true)) return {};
    return e;
}

//==============================================================================
namespace Editar
{
const NotaVista* buscar (const Resultado& r, Cual c)
{
    if (juce::isPositiveAndBelow (c.pista, (int) r.pistas.size()))
        for (const auto& n : r.pistas[(size_t) c.pista].notas) if (n.id == c.id) return &n;
    return nullptr;
}

namespace
{
/** Pasa por las elegidas. f recibe una copia para cambiarla, y su puesto en la pista. */
template <typename F> Cambios cada (const Resultado& r, const Eleccion& e, F f)
{
    Cambios cs;
    for (auto i = e.begin(); i != e.end();)
    {
        const int pista = i->pista;
        std::set<int> ids;
        for (; i != e.end() && i->pista == pista; ++i) ids.insert (i->id);
        if (! juce::isPositiveAndBelow (pista, (int) r.pistas.size())) continue;
        const auto& p = r.pistas[(size_t) pista];
        for (size_t k = 0; k < p.notas.size(); ++k)
        {
            if (! ids.contains (p.notas[k].id)) continue;
            Cambio c { pista, p.notas[k], p.notas[k] };
            f (*c.despues, p, k);
            if (c.antes != c.despues) cs.push_back (std::move (c));
        }
    }
    return cs;
}
void correr (NotaVista& n, double s) { if (s != 0) { n.inicio += s; n.fin += s; for (auto& q : n.curva) q.t += s; } }
double cabe (const Resultado& r, const Eleccion& e, double s)
{
    double primera = 1.0e9, ultima = 0;
    cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t) { primera = juce::jmin (primera, n.inicio); ultima = juce::jmax (ultima, n.inicio); });
    return juce::jmax (-primera, juce::jmin (s, juce::jmax (0.0, r.duracion - Edicion::minima - ultima)));
}
}

void recortarCurva (NotaVista& n) { std::erase_if (n.curva, [&] (const auto& q) { return q.t < n.inicio - 1.0e-9 || q.t > n.fin + 1.0e-9; }); }

std::vector<PuntoCurva> curvaPlana (const NotaVista& n, double v)
{
    std::vector<PuntoCurva> c;
    for (int i = 0; n.inicio + i * paso < n.fin; ++i) c.push_back ({ n.inicio + i * paso, v });
    return c;
}

double enCurva (const NotaVista& n, double t)
{
    if (n.curva.empty()) return 0.0;
    const auto b = std::lower_bound (n.curva.begin(), n.curva.end(), t, [] (const PuntoCurva& q, double x) { return q.t < x; });
    if (b == n.curva.begin()) return b->semitonos;
    if (b == n.curva.end()) return n.curva.back().semitonos;
    const auto a = std::prev (b);
    return a->semitonos + (b->semitonos - a->semitonos) * (b->t > a->t ? (t - a->t) / (b->t - a->t) : 1.0);
}

Cambios mover (const Resultado& r, const Eleccion& e, double s, int semitonos, bool dejar)
{
    s = cabe (r, e, s);
    int bajo = 127, alto = 0;
    cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t) { bajo = juce::jmin (bajo, n.tono); alto = juce::jmax (alto, n.tono); });
    semitonos = juce::jlimit (-bajo, juce::jmax (-bajo, 127 - alto), semitonos);
    return cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t)
    {
        correr (n, s);
        n.tono += semitonos;
        if (dejar) for (auto& q : n.curva) q.semitonos -= semitonos;
        else if (n.exacto >= 0) n.exacto += (float) semitonos;
    });
}

Cambios cambiarGolpe (const Resultado& r, const Eleccion& e, double s, const std::function<int (int)>& tono)
{
    s = cabe (r, e, s);
    return cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t) { correr (n, s); n.tono = tono (n.tono); });
}

Cambios alargar (const Resultado& r, const Eleccion& e, double principio, double final)
{
    return cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t)
    {
        const double corta = juce::jmin (Edicion::minima, n.fin - n.inicio);   // una que ya era más corta no se alarga sola
        if (principio != 0) n.inicio = juce::jlimit (0.0, juce::jmax (0.0, n.fin - corta), n.inicio + principio);
        if (final != 0) n.fin = juce::jlimit (n.inicio + corta, juce::jmax (n.fin, r.duracion), n.fin + final);
        recortarCurva (n);
    });
}

Cambios borrar (const Resultado& r, const Eleccion& e)
{
    Cambios cs;
    for (const auto& c : e) if (const auto* n = buscar (r, c)) cs.push_back ({ c.pista, *n, {} });
    return cs;
}

Cambios fuerza (const Resultado& r, const Eleccion& e, int cuanto)
{
    return cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t) { n.vel = juce::jlimit (1, 127, n.vel + cuanto); });
}

Cambios afinar (const Resultado& r, const Eleccion& e, double s)
{
    return cada (r, e, [&] (NotaVista& n, const PistaVista& p, size_t)
    {
        if (p.bateria || s == 0) return;
        if (n.curva.empty()) n.curva = curvaPlana (n, s);
        else for (auto& q : n.curva) q.semitonos += s;
    });
}

Cambios centrar (const Resultado& r, const Eleccion& e, const std::vector<AfinacionPista>& a)
{
    Cambios cs;
    for (const auto& c : e)
        if (const auto* n = buscar (r, c); n != nullptr && ! n->curva.empty())
            for (auto& x : afinar (r, { c }, -(double) a[(size_t) c.pista].centro[(size_t) (n - r.pistas[(size_t) c.pista].notas.data())])) cs.push_back (std::move (x));
    return cs;
}

Cambios expresion (const Resultado& r, const Eleccion& e, const std::vector<AfinacionPista>& a, double factor)
{
    Cambios cs;
    for (const auto& c : e)
        if (const auto* n = buscar (r, c); n != nullptr && ! n->curva.empty())
        {
            const double centro = a[(size_t) c.pista].centro[(size_t) (n - r.pistas[(size_t) c.pista].notas.data())];
            auto x = *n;
            for (auto& q : x.curva) q.semitonos = centro + (q.semitonos - centro) * factor;
            if (x != *n) cs.push_back ({ c.pista, *n, std::move (x) });
        }
    return cs;
}

Cambios sinCurva (const Resultado& r, const Eleccion& e)
{
    return cada (r, e, [] (NotaVista& n, const PistaVista&, size_t) { n.curva.clear(); n.exacto = -1.0f; });
}

Cambios encajar (const Resultado& r, const Eleccion& e, const std::vector<AfinacionPista>& a)
{
    Cambios cs;
    for (const auto& c : e)
        if (const auto* n = buscar (r, c))
            if (const int s = juce::roundToInt (a[(size_t) c.pista].centro[(size_t) (n - r.pistas[(size_t) c.pista].notas.data())]); s != 0 && ! r.pistas[(size_t) c.pista].bateria)
                for (auto& x : mover (r, { c }, 0.0, s, true)) cs.push_back (std::move (x));
    return cs;
}

Cambios dibujar (const Resultado& r, Cual c, std::vector<PuntoCurva> trazo)
{
    const auto* n = buscar (r, c);
    if (n == nullptr) return {};
    std::erase_if (trazo, [&] (const auto& q) { return q.t < n->inicio || q.t > n->fin; });
    if (trazo.empty()) return {};
    auto x = *n;
    if (x.curva.empty()) x.curva = curvaPlana (x, 0.0);
    const double a = trazo.front().t, b = trazo.back().t;
    std::vector<PuntoCurva> nueva;
    for (const auto& q : x.curva) if (q.t < a) nueva.push_back (q);
    // A pasos iguales, y con el último punto exacto.
    size_t k = 0;
    for (int i = 0; a + i * paso < b; ++i)
    {
        const double t = a + i * paso;
        while (k + 1 < trazo.size() && trazo[k + 1].t <= t) ++k;
        const auto &p = trazo[k], &q = trazo[juce::jmin (k + 1, trazo.size() - 1)];
        nueva.push_back ({ t, q.t > p.t ? p.semitonos + (q.semitonos - p.semitonos) * (t - p.t) / (q.t - p.t) : p.semitonos });
    }
    nueva.push_back (trazo.back());
    for (const auto& q : x.curva) if (q.t > b) nueva.push_back (q);
    x.curva = std::move (nueva);
    return { { c.pista, *n, std::move (x) } };
}

Cambios ajustar (const Resultado& r, const Eleccion& e, const Rejilla& g, const Exportador::Cuantizacion& q)
{
    auto division = Exportador::divisionPorPulso (r.pistas, g, q);
    return cada (r, e, [&] (NotaVista& n, const PistaVista&, size_t)
    {
        const double x = g.pulso (n.inicio);
        const int d = division[Exportador::pulsoDe (x)];
        const double sitio = juce::jmax (0.0, g.segundo (std::nearbyint (x * d) / d));
        correr (n, (sitio - n.inicio) * q.fuerza);
    });
}

Cambios restaurar (const Edicion& ed, const Eleccion& e)
{
    Cambios cs;
    for (const auto& c : e)
        if (const auto* o = ed.detectada (c); o != nullptr && ed.cambiada (c))
        {
            const auto* n = buscar (*ed.actual(), c);
            auto x = *o;                                     // si viene de otra pista, se queda en esta
            x.id = c.id;
            cs.push_back ({ c.pista, n != nullptr ? std::optional (*n) : std::nullopt, std::move (x) });
        }
    return cs;
}

Eleccion dudosas (const Resultado& r, int pista, double cortas, int flojas)
{
    Eleccion e;
    for (int i = 0; i < (int) r.pistas.size(); ++i)
        if (pista >= 0 ? i == pista : ! r.pistas[(size_t) i].bateria)
            for (const auto& n : r.pistas[(size_t) i].notas)
                if ((! r.pistas[(size_t) i].bateria && n.fin - n.inicio < cortas) || n.vel < flojas) e.insert ({ i, n.id });
    return e;
}

bool admiteCurva (const Resultado& r, Cual c)
{
    const auto* n = buscar (r, c);
    if (n == nullptr || r.pistas[(size_t) c.pista].bateria) return false;
    if (! n->curva.empty()) return true;
    for (const auto& x : r.pistas[(size_t) c.pista].notas)
        if (x.id != c.id && juce::jmin (x.fin, n->fin) - juce::jmax (x.inicio, n->inicio) > Exportador::ligadura) return false;
    return true;
}

Eleccion conCurva (const Resultado& r, const Eleccion& e)
{
    Eleccion s;
    for (const auto& c : e) if (admiteCurva (r, c)) s.insert (c);
    return s;
}

//==============================================================================
juce::String nombreLibre (const Resultado& r, const juce::String& instrumento, int menos)
{
    juce::StringArray hay;
    for (int i = 0; i < (int) r.pistas.size(); ++i) if (i != menos && ! r.pistas[(size_t) i].quitada) { hay.add (r.pistas[(size_t) i].instrumento); hay.add (r.pistas[(size_t) i].nombre); }
    auto n = instrumento;
    for (int k = 2; hay.contains (n); ++k) n = instrumento + " " + juce::String (k);
    return n;
}

namespace
{
/** El cambio de rasgos de una pista; f recibe una copia. */
template <typename F> CambioPista rasgos (const Resultado& r, int pista, F f)
{
    CambioPista c { pista, r.pistas[(size_t) pista].rasgos(), r.pistas[(size_t) pista].rasgos() };
    f (*c.despues);
    return c;
}
bool existe (const Resultado& r, int pista) { return juce::isPositiveAndBelow (pista, (int) r.pistas.size()); }
}

Paso renombrar (const Resultado& r, int pista, const juce::String& nombre)
{
    const auto n = nombre.trim().substring (0, 60);
    if (! existe (r, pista) || n.isEmpty()) return {};
    return { {}, { rasgos (r, pista, [&] (Rasgos& q) { q.nombre = n; }) } };
}

Paso cambiarInstrumento (const Resultado& r, int pista, const juce::String& instrumento, int programa)
{
    if (! existe (r, pista) || r.pistas[(size_t) pista].bateria) return {};
    return { {}, { rasgos (r, pista, [&] (Rasgos& q)
    {
        const bool puesto = q.nombre != q.instrumento;       // el usuario le ha dado un nombre: se respeta
        q.instrumento = nombreLibre (r, instrumento, pista);
        q.programa = programa;
        if (! puesto) q.nombre = q.instrumento;
    }) } };
}

Paso crear (const Resultado& r, const juce::String& instrumento, int programa, bool bateria)
{
    if ((int) r.pistas.size() >= Edicion::maxPistas) return {};
    const auto n = nombreLibre (r, instrumento);
    return { {}, { { (int) r.pistas.size(), {}, Rasgos { n, n, programa, bateria, false, {}, {} } } } };
}

Paso quitar (const Resultado& r, int pista)
{
    if (! existe (r, pista) || r.pistas[(size_t) pista].quitada) return {};
    Paso s;
    for (const auto& n : r.pistas[(size_t) pista].notas) s.notas.push_back ({ pista, n, {} });
    s.pistas.push_back (rasgos (r, pista, [] (Rasgos& q) { q.quitada = true; q.pedal.clear(); }));
    return s;
}

Paso pasar (const Edicion& ed, const Eleccion& e, int destino, int* sinCurva, Eleccion* quedan)
{
    const auto& r = *ed.actual();
    const bool nueva = destino == (int) r.pistas.size();     // la va a crear el mismo paso
    if (! nueva && (! existe (r, destino) || r.pistas[(size_t) destino].quitada)) return {};
    Paso s;
    // de: la pista en la que está ahora. detectada: donde la oyó el motor, si no se ha movido ni se le ha dibujado una curva que no tenía.
    struct Una { NotaVista n; int de; int detectada; bool sin = false; };
    std::vector<Una> v;
    std::set<int> usadas;
    auto detectada = [&] (Cual c, const NotaVista& n)
    {
        const auto* o = ed.detectada (c);
        return o != nullptr && o->inicio == n.inicio && o->fin == n.fin && o->tono == n.tono && (n.curva.empty() || ! o->curva.empty()) ? ed.origen (c)->pista : -1;
    };
    if (! nueva) for (const auto& n : r.pistas[(size_t) destino].notas) { v.push_back ({ n, destino, detectada ({ destino, n.id }, n) }); usadas.insert (n.id); }
    int libre = nueva ? 0 : ed.siguienteId (destino);
    for (const auto& c : e)
    {
        const auto* n = c.pista == destino ? nullptr : buscar (r, c);
        if (n == nullptr || (! nueva && r.pistas[(size_t) c.pista].bateria != r.pistas[(size_t) destino].bateria)) continue;
        auto x = *n;
        const auto o = ed.detectada (c) != nullptr ? ed.origen (c) : std::nullopt;
        x.id = ! o ? libre : o->pista == destino ? o->id : Edicion::deOtra * (o->pista + 1) + o->id;
        if (usadas.contains (x.id)) x.id = libre;
        if (x.id == libre) ++libre;
        usadas.insert (x.id);
        s.notas.push_back ({ c.pista, *n, {} });
        if (quedan != nullptr) quedan->insert ({ destino, x.id });
        v.push_back ({ std::move (x), c.pista, detectada (c, *n) });
    }
    if (s.notas.empty()) return {};
    std::stable_sort (v.begin(), v.end(), [] (const Una& a, const Una& b) { return a.n.inicio < b.n.inicio; });
    // Las que ya estaban juntas, o que el motor oyó juntas, se quedan como estaban.
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t j = i + 1; j < v.size() && v[j].n.inicio < v[i].n.fin - Exportador::ligadura; ++j)
            if (v[i].de != v[j].de && (v[i].detectada < 0 || v[i].detectada != v[j].detectada) && juce::jmin (v[i].n.fin, v[j].n.fin) - v[j].n.inicio > Exportador::ligadura)
                v[i].sin = v[j].sin = true;
    int perdidas = 0;
    for (auto& x : v)
    {
        const auto antes = x.n;
        const bool pierde = x.sin && ! x.n.curva.empty();
        if (pierde) { x.n.curva.clear(); x.n.exacto = -1.0f; ++perdidas; }
        if (x.de != destino) s.notas.push_back ({ destino, {}, std::move (x.n) });
        else if (pierde) s.notas.push_back ({ destino, antes, std::move (x.n) });
    }
    if (sinCurva != nullptr) *sinCurva = perdidas;
    if (! nueva && r.pistas[(size_t) destino].separadas.isEmpty() && destino >= (int) ed.detectado()->pistas.size())   // una creada: se compara con lo que le han traído
        s.pistas.push_back (rasgos (r, destino, [&] (Rasgos& q) { for (const auto& c : e) if (existe (r, c.pista)) for (const auto& k : r.pistas[(size_t) c.pista].separadas) q.separadas.addIfNotAlreadyThere (k); }));
    return s;
}

Paso unir (const Edicion& ed, int pista, int destino, int* sinCurva)
{
    const auto& r = *ed.actual();
    if (! existe (r, pista) || ! existe (r, destino) || pista == destino || r.pistas[(size_t) pista].quitada || r.pistas[(size_t) destino].quitada
        || r.pistas[(size_t) pista].bateria != r.pistas[(size_t) destino].bateria) return {};
    Eleccion todas;
    const auto& p = r.pistas[(size_t) pista];
    for (const auto& n : p.notas) todas.insert ({ pista, n.id });
    auto s = pasar (ed, todas, destino, sinCurva);
    s.pistas.clear();
    s.pistas.push_back (rasgos (r, pista, [] (Rasgos& q) { q.quitada = true; q.pedal.clear(); }));
    s.pistas.push_back (rasgos (r, destino, [&] (Rasgos& q)
    {
        for (const auto& k : p.separadas) q.separadas.addIfNotAlreadyThere (k);
        // Los dos pedales, sin que uno suelte lo que el otro pisa.
        q.pedal.insert (q.pedal.end(), p.pedal.begin(), p.pedal.end());
        std::sort (q.pedal.begin(), q.pedal.end());
        Pedal juntos;
        for (const auto& x : q.pedal) if (juntos.empty() || x.first > juntos.back().second) juntos.push_back (x); else juntos.back().second = juce::jmax (juntos.back().second, x.second);
        q.pedal = std::move (juntos);
    }));
    return s;
}

Paso volver (const Edicion& ed, int pista)
{
    const auto &r = *ed.actual(), &d = *ed.detectado();
    if (! existe (d, pista)) return {};
    Paso s;
    std::map<int, Rasgos> quedan { { pista, d.pistas[(size_t) pista].rasgos() } };
    std::set<int> hay;
    for (const auto& n : r.pistas[(size_t) pista].notas)
    {
        const auto o = ed.detectada ({ pista, n.id }) != nullptr ? ed.origen ({ pista, n.id }) : std::nullopt;
        if (o && o->pista == pista)
        {
            hay.insert (n.id);
            if (const auto& era = d.pistas[(size_t) pista].notas[(size_t) n.id]; era != n) s.notas.push_back ({ pista, n, era });
            continue;
        }
        s.notas.push_back ({ pista, n, {} });
        if (! o) continue;                                   // añadida a mano
        auto x = n;
        x.id = o->id;
        s.notas.push_back ({ o->pista, {}, std::move (x) });
        if (r.pistas[(size_t) o->pista].quitada) { auto q = r.pistas[(size_t) o->pista].rasgos(); q.quitada = false; q.pedal = d.pistas[(size_t) o->pista].pedal; quedan[o->pista] = q; }
    }
    for (int i = 0; i < (int) r.pistas.size(); ++i)          // las suyas que están en otra
        if (i != pista)
            for (const auto& n : r.pistas[(size_t) i].notas)
                if (n.id >= Edicion::deOtra && n.id / Edicion::deOtra - 1 == pista) s.notas.push_back ({ i, n, {} });
    for (const auto& n : d.pistas[(size_t) pista].notas) if (! hay.contains (n.id)) s.notas.push_back ({ pista, {}, n });
    for (const auto& [i, q] : quedan) if (auto era = r.pistas[(size_t) i].rasgos(); ! (era == q)) s.pistas.push_back ({ i, std::move (era), q });
    return s;
}
}
