// Prueba la edición: que lo que se ve, los datos y el MIDI sean siempre lo mismo, y que deshacer y guardar no pierdan nada.
//   AtmTests edicion carpeta datos resultado.json...
#include "Comun.h"
#include <array>
#include <random>

namespace
{
juce::MemoryBlock bytes (const juce::MidiFile& f) { juce::MemoryOutputStream m; f.writeTo (m, 1); return m.getMemoryBlock(); }
bool iguales (const Resultado& a, const Resultado& b)
{
    if (a.pistas.size() != b.pistas.size()) return false;
    for (size_t i = 0; i < a.pistas.size(); ++i) if (a.pistas[i].notas != b.pistas[i].notas) return false;
    return true;
}
juce::MemoryBlock estadoCon (const juce::File& json)
{
    juce::ValueTree t ("AudioToMidi");
    t.setProperty ("resultado", json.getFullPathName(), nullptr); t.setProperty ("audio", json.getSiblingFile ("escucha.wav").getFullPathName(), nullptr);
    juce::MemoryOutputStream m; t.writeToStream (m);
    return m.getMemoryBlock();
}

/** El MIDI fiel leído de vuelta tiene que contener exactamente las notas que hay en los datos. Vacío = coincide.
    Los tiempos se comparan en ticks. Donde el motor dejó dos del mismo tono pisándose, el MIDI corta la primera, como siempre. */
juce::String contraMidi (const Procesador& p)
{
    const auto r = p.resultado();
    const auto f = p.midi (false);
    const double bpm = p.rejilla().bpm();
    auto tick = [&] (double s) { return std::nearbyint (s * bpm / 60.0 * 960.0); };
    // Un audio que se pasa por muy poco de un compás exacto es un bucle de ese largo: lo que asoma se corta ahí.
    const double compas = p.rejilla().compas * 960.0, tope = juce::jmax (1.0, std::ceil ((tick (r->duracion) - 96) / compas)) * compas;
    int cual = 1;
    for (const auto& pista : r->pistas)
    {
        if (pista.notas.empty()) continue;
        if (cual >= f.getNumTracks()) return "falta una pista";
        std::multimap<std::pair<double, int>, std::pair<double, int>> hay;   // principio y tono -> final y fuerza
        std::map<int, std::pair<double, int>> abiertas;
        for (const auto* e : *f.getTrack (cual++))
        {
            const auto& m = e->message;
            if (m.isNoteOn()) abiertas[m.getNoteNumber()] = { m.getTimeStamp(), m.getVelocity() };
            else if (m.isNoteOff())
                if (const auto a = abiertas.find (m.getNoteNumber()); a != abiertas.end()) { hay.emplace (std::pair (a->second.first, a->first), std::pair (m.getTimeStamp(), a->second.second)); abiertas.erase (a); }
        }
        if (! abiertas.empty()) return pista.nombre + ": una nota se queda sonando";
        std::map<int, std::vector<const NotaVista*>> porTono;
        for (const auto& n : pista.notas) porTono[n.tono].push_back (&n);
        size_t esperadas = 0;
        const int cualPista = (int) (&pista - r->pistas.data());
        // En lo que el motor dejó así, el MIDI corta hasta 30 ms al llegar a una nota con curva. En lo corregido, ya está cortado en los datos.
        auto puedeLigar = [&] (const NotaVista* n)
        {
            const auto s = std::find_if (pista.notas.begin(), pista.notas.end(), [&] (const auto& x) { return x.inicio > n->inicio; });
            return s != pista.notas.end() && ! s->curva.empty() && ! p.edicion().cambiada ({ cualPista, n->id }) && ! p.edicion().cambiada ({ cualPista, s->id });
        };
        for (auto& [tono, v] : porTono)
            for (size_t i = 0; i < v.size(); ++i)
            {
                const double siguiente = i + 1 < v.size() ? v[i + 1]->inicio : 1.0e9, fin = juce::jmin (v[i]->fin, siguiente);
                if (fin <= v[i]->inicio) continue;
                ++esperadas;
                const auto h = hay.find ({ tick (v[i]->inicio), tono });
                if (h == hay.end()) return pista.nombre + ": falta la nota de " + juce::String (v[i]->inicio, 4);
                if (h->second.second != v[i]->vel) return pista.nombre + ": otra fuerza en " + juce::String (v[i]->inicio, 4);
                // El final puede adelantarse hasta 30 ms al ligar dos notas con curva, y el último llega al final del compás.
                const double z = juce::jmax (tick (v[i]->inicio) + 1.0, tick (fin)), d = h->second.first - (z > tope && z <= tope + 480 && tick (v[i]->inicio) < tope ? tope : z), liga = puedeLigar (v[i]) ? tick (0.031) : 0.0;
                if (d > (i + 1 == v.size() ? compas : 0.0) || d < -liga) return pista.nombre + ": otro final en " + juce::String (v[i]->inicio, 4) + ", " + juce::String (d) + " ticks";
                hay.erase (h);
            }
        if (! hay.empty()) return pista.nombre + ": el MIDI tiene " + juce::String ((int) hay.size()) + " notas de mas";
        juce::ignoreUnused (esperadas);
    }
    return cual == f.getNumTracks() ? juce::String() : juce::String ("sobra una pista");
}

/** Reglas que debe cumplir cualquier resultado corregido. */
juce::String reglas (const Edicion& e)
{
    const auto r = e.actual();
    for (int i = 0; i < (int) r->pistas.size(); ++i)
    {
        const auto& notas = r->pistas[(size_t) i].notas;
        std::set<int> ids;
        std::map<int, const NotaVista*> ultima;
        for (size_t k = 0; k < notas.size(); ++k)
        {
            const auto& n = notas[k];
            if (! ids.insert (n.id).second) return "dos notas con la misma identidad";
            if (n.id >= e.siguienteId (i) && n.id < Edicion::deOtra) return "identidad fuera de sitio";
            if (n.tono < 0 || n.tono > 127 || n.vel < 1 || n.vel > 127 || n.inicio < 0 || n.fin <= n.inicio) return "nota imposible";
            if (k > 0 && notas[k - 1].inicio > n.inicio) return "notas desordenadas";
            const auto* o = e.detectada ({ i, n.id });
            auto era = o != nullptr ? *o : NotaVista {}; era.id = n.id;   // pasar de pista cambia la identidad, no la nota
            if ((o == nullptr || era != n) != e.cambiada ({ i, n.id })) return "marca de cambiada equivocada";
            if (e.cambiada ({ i, n.id }))
            {
                for (const auto& q : n.curva) if ((q.t < n.inicio - 1e-6 || q.t > n.fin + 1e-6) && (o == nullptr || o->fin - o->inicio != n.fin - n.inicio) ) { if (o == nullptr || o->curva.size() != n.curva.size()) return "curva fuera de la nota"; }
                if (! std::is_sorted (n.curva.begin(), n.curva.end(), [] (const auto& a, const auto& b) { return a.t < b.t; })) return "curva desordenada";
            }
            if (const auto u = ultima.find (n.tono); u != ultima.end() && u->second->fin > n.inicio && (e.cambiada ({ i, n.id }) && e.cambiada ({ i, u->second->id })))
                if (e.detectada ({ i, n.id }) == nullptr || e.detectada ({ i, u->second->id }) == nullptr) return "dos notas del mismo tono se pisan";
            ultima[n.tono] = &n;
        }
    }
    return {};
}

Cambios alAzar (juce::Random& z, const Procesador& p, juce::String& que)
{
    const auto r = p.resultado();
    const auto& e = p.edicion();
    const int pista = z.nextInt ((int) r->pistas.size());
    const auto& notas = r->pistas[(size_t) pista].notas;
    std::vector<AfinacionPista> a;
    for (const auto& q : r->pistas) a.push_back (AfinacionPista::analizar (q));
    Eleccion s;
    if (! notas.empty()) for (int k = 1 + z.nextInt (z.nextInt (8) == 0 ? 40 : 4); --k >= 0;) s.insert ({ pista, notas[(size_t) z.nextInt ((int) notas.size())].id });
    if (z.nextInt (12) == 0) for (int i = 0; i < (int) r->pistas.size(); ++i) for (const auto& n : r->pistas[(size_t) i].notas) if (z.nextInt (4) == 0) s.insert ({ i, n.id });
    auto entre = [&] (double x) { return (z.nextDouble() * 2.0 - 1.0) * x; };
    switch (que = {}; z.nextInt (13))
    {
        case 0: que = "mover"; return Editar::mover (*r, s, entre (z.nextInt (5) == 0 ? 100.0 : 0.6), z.nextInt (7) - 3, z.nextBool());
        case 1: que = "tono"; return Editar::mover (*r, s, 0.0, z.nextInt (z.nextInt (6) == 0 ? 200 : 5) - 2);
        case 2: que = "principio"; return Editar::alargar (*r, s, entre (0.5), 0.0);
        case 3: que = "final"; return Editar::alargar (*r, s, 0.0, entre (z.nextInt (6) == 0 ? 50.0 : 0.8));
        case 4: que = "borrar"; return Editar::borrar (*r, s);
        case 5: case 6:
        {
            que = "anadir";
            const double t = z.nextDouble() * (r->duracion - 0.05);
            return { { pista, {}, NotaVista { t, t + 0.03 + z.nextDouble() * 0.7, 30 + z.nextInt (60), 1 + z.nextInt (127), -1.0f, {}, e.siguienteId (pista) } } };
        }
        case 7: que = "fuerza"; return Editar::fuerza (*r, s, z.nextInt (81) - 40);
        case 8: que = "afinar"; return z.nextBool() ? Editar::afinar (*r, s, entre (1.0)) : Editar::centrar (*r, s, a);
        case 9: que = "expresion"; return z.nextInt (4) == 0 ? Editar::sinCurva (*r, s) : Editar::expresion (*r, s, a, z.nextDouble() * 2.0);
        case 10: que = "encajar"; return Editar::encajar (*r, s, a);
        case 11:
        {
            que = "dibujar";
            if (s.empty() || r->pistas[(size_t) pista].bateria) return {};
            const auto* n = Editar::buscar (*r, *s.begin());
            if (n == nullptr) return {};
            std::vector<PuntoCurva> t;
            for (double x = n->inicio + z.nextDouble() * 0.1; x < n->fin; x += 0.002 + z.nextDouble() * 0.05) t.push_back ({ x, entre (3.0) });
            return Editar::dibujar (*r, *s.begin(), t);
        }
        default: que = z.nextBool() ? "ajustar" : "restaurar";
            return que == "ajustar" ? Editar::ajustar (*r, s, p.rejilla(), { Exportador::divisiones[z.nextInt (7)], 1.0 }) : Editar::restaurar (e, s);
    }
}

int datos (const juce::StringArray& jsons)
{
    for (const auto& ruta : jsons)
    {
        const juce::File json (ruta);
        std::cout << "-- " << json.getParentDirectory().getFileName() << std::endl;
        Procesador p;
        const auto inicial = estadoCon (json);
        p.setStateInformation (inicial.getData(), (int) inicial.getSize());
        if (p.resultado() == nullptr) { ok (false, "se abre"); continue; }
        if (! p.puedeEditar()) { ok (true, "resultado viejo: no se deja editar"); continue; }
        const auto fiel = bytes (p.midi (false)), cuant = bytes (p.midi (true));
        ok (contraMidi (p).isEmpty(), "sin tocar nada, el MIDI y los datos coinciden " + contraMidi (p));

        // Cambios al azar, y tras cada uno se comprueba todo. Se guardan algunas fotos para deshacer hasta ellas.
        juce::Random z (juce::String (json.getParentDirectory().getFileName()).hashCode());
        std::map<juce::String, int> cuenta;
        std::vector<std::shared_ptr<const Resultado>> fotos { p.resultado() };
        juce::String mal;
        double peor = 0, suma = 0;
        const auto t0 = juce::Time::getMillisecondCounter();
        int hechos = 0;
        for (; hechos < 400 && mal.isEmpty() && juce::Time::getMillisecondCounter() - t0 < 12000; )
        {
            juce::String que;
            const auto c = alAzar (z, p, que);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            const bool cambia = p.editar (c);
            const double ms = juce::Time::getMillisecondCounterHiRes() - t1;
            peor = juce::jmax (peor, ms); suma += ms;
            if (! cambia) continue;
            ++hechos; ++cuenta[que];
            fotos.push_back (p.resultado());
            mal = reglas (p.edicion());
            if (mal.isEmpty()) mal = contraMidi (p);
            if (mal.isNotEmpty()) mal = que + " (" + juce::String (hechos) + "): " + mal;
            if (z.nextInt (10) == 0)   // deshacer y rehacer unos cuantos, por el camino
            {
                const int k = 1 + z.nextInt (juce::jmin (6, hechos));
                for (int i = 0; i < k; ++i) p.deshacer();
                if (! iguales (*p.resultado(), *fotos[fotos.size() - 1 - (size_t) k])) mal = "deshacer no vuelve a lo mismo";
                for (int i = 0; i < k; ++i) p.rehacer();
                if (! iguales (*p.resultado(), *fotos.back())) mal = "rehacer no vuelve a lo mismo";
            }
        }
        juce::String detalle;
        for (const auto& [q, n] : cuenta) detalle << " " << q << " " << n;
        std::cout << "   " << hechos << " cambios:" << detalle << "; " << juce::String (suma / juce::jmax (1, hechos), 2) << " ms de media, el peor " << juce::String (peor, 1) << " ms; " << p.edicion().cuantas() << " notas distintas" << std::endl;
        ok (mal.isEmpty() && hechos > 100, "tras cada cambio coinciden datos y MIDI " + mal);

        // Guardar y abrir.
        const auto final = p.resultado();
        p.cuantizarCon ({ 6, 0.4 });
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        {
            Procesador q;
            q.setStateInformation (estado.getData(), (int) estado.getSize());
            ok (iguales (*q.resultado(), *final) && q.porDeshacer().isEmpty(), "al reabrir el proyecto estan las mismas notas");
            ok (bytes (q.midi (false)) == bytes (p.midi (false)) && bytes (q.midi (true)) == bytes (p.midi (true)) && q.cuantizacion() == p.cuantizacion(), "y salen los mismos MIDI, byte a byte");
            std::cout << "   el proyecto ocupa " << estado.getSize() / 1024 << " KB" << std::endl;
            // El DAW devuelve un estado anterior del mismo resultado.
            q.setStateInformation (inicial.getData(), (int) inicial.getSize());
            ok (iguales (*q.resultado(), *q.detectado()) && q.porDeshacer().isNotEmpty(), "si el DAW devuelve un estado sin correcciones, se ve lo detectado");
            q.deshacer();
            ok (iguales (*q.resultado(), *final), "y deshacer las recupera");
            // Datos dañados: se abre igual, sin correcciones a medias.
            auto t = juce::ValueTree::readFromData (estado.getData(), estado.getSize());
            const auto bueno = *t["correcciones"].getBinaryData();
            bool aguanta = true; int raros = 0;
            for (int k = 0; k < (bueno.getSize() > 200000 ? 12 : 60); ++k)
            {
                auto b = bueno;
                if (k % 3 == 0) b.setSize ((size_t) z.nextInt ((int) b.getSize()));
                else for (int j = 0; j < 1 + k / 10; ++j) b[z.nextInt ((int) b.getSize())] = (char) z.nextInt (256);
                t.setProperty ("correcciones", b, nullptr);
                juce::MemoryOutputStream m; t.writeToStream (m);
                Procesador x;
                x.setStateInformation (m.getData(), (int) m.getDataSize());
                aguanta = aguanta && x.resultado() != nullptr && reglas (x.edicion()).isEmpty();
                raros += x.resultado() != nullptr && ! iguales (*x.resultado(), *x.detectado());
            }
            ok (aguanta, "un guardado danado no rompe nada");
        }
        // Deshacerlo todo.
        p.cuantizarCon ({});
        while (p.deshacer()) {}
        ok (p.resultado() == p.detectado() && p.edicion().cuantas() == 0, "deshacerlo todo devuelve exactamente lo detectado");
        ok (bytes (p.midi (false)) == fiel && bytes (p.midi (true)) == cuant, "y los MIDI del principio, byte a byte");
        while (p.rehacer()) {}
        ok (iguales (*p.resultado(), *final), "rehacerlo todo devuelve exactamente lo ultimo");
        p.restaurarTodo();
        ok (p.resultado() == p.detectado() && p.deshacer() && iguales (*p.resultado(), *final), "volver al original tambien se puede deshacer");
    }

    // Casos concretos, con números que se pueden comprobar a mano.
    {
        auto r = std::make_shared<Resultado>();
        r->duracion = 10;
        for (int i = 0; i <= 20; ++i) r->rejilla.pulsos.push_back (i * 0.5);
        r->rejilla.origen = "manual";
        PistaVista v { "Voz", false, {}, 0, {} };
        v.notas = { { 1.0, 2.0, 60, 100, 60.7f, {}, 0 }, { 2.02, 3.0, 62, 90, 62.0f, {}, 1 }, { 4.0, 5.0, 60, 80, 60.0f, {}, 2 } };
        for (int i = 0; i < 200; ++i) v.notas[0].curva.push_back ({ 1.0 + i * 0.005, 0.7 + 0.3 * std::sin (i * 0.005 * 2 * juce::MathConstants<double>::pi * 5.5) });
        r->pistas = { v };
        auto nuevo = [&] { Edicion e; e.nuevo (r); return e; };
        auto n = [] (const Edicion& e, int id) { const auto* x = Editar::buscar (*e.actual(), { 0, id }); return x != nullptr ? *x : NotaVista { -1, -1, -1, 0 }; };
        const std::vector<AfinacionPista> a { AfinacionPista::analizar (v) };
        auto e = nuevo();
        e.aplicar (Editar::mover (*e.actual(), { { 0, 0 } }, 0.25, 3));
        ok (n (e, 0).inicio == 1.25 && n (e, 0).fin == 2.25 && n (e, 0).tono == 63 && std::abs (n (e, 0).curva[0].t - 1.25) < 1e-9 && n (e, 0).curva[0].semitonos == 0.7, "mover lleva la curva consigo");
        e = nuevo();
        e.aplicar (Editar::mover (*e.actual(), { { 0, 0 } }, 1.5, 2));   // cae de 2,5 a 3,5 sobre la nota 1, que va de 2,02 a 3 y es del mismo tono
        ok (n (e, 1).fin == 2.5 && n (e, 0).inicio == 2.5, "si pisa a otra del mismo tono, la primera acaba donde empieza la segunda");
        e.deshacer();
        ok (e.actual() == e.detectado(), "y deshacer arregla las dos");
        e.aplicar (Editar::mover (*e.actual(), { { 0, 2 } }, -3.0, 0));
        ok (n (e, 0).tono == -1 && n (e, 2).inicio == 1.0 && e.cuantas() == 2, "si empiezan a la vez, se queda la que se ha movido");
        e = nuevo();
        e.aplicar (Editar::encajar (*e.actual(), { { 0, 0 } }, a));
        ok (n (e, 0).tono == 61 && std::abs (n (e, 0).curva[0].semitonos + 0.3) < 1e-9, "encajar escribe el semitono que suena sin mover la afinacion");
        e = nuevo();
        e.aplicar (Editar::centrar (*e.actual(), { { 0, 0 }, { 0, 1 } }, a));
        ok (std::abs (AfinacionPista::analizar (e.actual()->pistas[0]).centro[0]) < 0.02f && e.cuantas() == 1, "centrar deja la nota afinada");
        e = nuevo();
        e.aplicar (Editar::expresion (*e.actual(), { { 0, 0 } }, a, 0.0));
        { const auto& c = n (e, 0).curva; bool recta = ! c.empty(); for (const auto& q : c) recta = recta && std::abs (q.semitonos - a[0].centro[0]) < 1e-6; ok (recta, "expresion a cero deja la curva recta en su centro"); }
        e = nuevo();
        e.aplicar (Editar::expresion (*e.actual(), { { 0, 0 } }, a, 2.0));
        { const auto b = AfinacionPista::analizar (e.actual()->pistas[0]); float v0 = 0, v1 = 0; for (const auto& g : a[0].gestos) if (g.tipo == Gesto::vibrato) v0 = g.valor; for (const auto& g : b.gestos) if (g.tipo == Gesto::vibrato) v1 = g.valor;
          ok (v0 > 0.2f && std::abs (v1 / v0 - 2.0f) < 0.05f, "expresion al doble dobla el vibrato: de " + juce::String (v0, 2) + " a " + juce::String (v1, 2)); }
        e = nuevo();
        e.aplicar (Editar::alargar (*e.actual(), { { 0, 0 } }, 0.5, 0.0));
        ok (n (e, 0).inicio == 1.5 && n (e, 0).curva.front().t >= 1.5 - 1e-9 && n (e, 0).curva.size() == 100, "acortar por delante recorta la curva");
        e.aplicar (Editar::alargar (*e.actual(), { { 0, 0 } }, 9.0, 0.0));
        ok (std::abs (n (e, 0).fin - n (e, 0).inicio - Edicion::minima) < 1e-9, "una nota no se puede dejar sin duracion");
        e = nuevo();
        e.aplicar (Editar::ajustar (*e.actual(), { { 0, 1 } }, r->rejilla, { 4, 1.0 }));
        ok (std::abs (n (e, 1).inicio - 2.0) < 1e-9 && std::abs (n (e, 1).fin - 2.98) < 1e-9, "ajustar a la rejilla mueve el principio y respeta la duracion");
        e = nuevo();
        e.aplicar (Editar::dibujar (*e.actual(), { 0, 1 }, { { 2.2, 0.0 }, { 2.6, 2.0 } }));
        ok (std::abs (Editar::enCurva (n (e, 1), 2.4) - 1.0) < 0.01 && Editar::enCurva (n (e, 1), 2.1) == 0.0 && std::abs (Editar::enCurva (n (e, 1), 2.6) - 2.0) < 1e-9 && Editar::enCurva (n (e, 1), 2.8) == 0.0, "dibujar cambia solo el trozo dibujado");
        e = nuevo();
        ok (! e.aplicar (Editar::mover (*e.actual(), { { 0, 0 } }, 0.0, 0)) && e.apuntados() == 0, "soltar una nota donde estaba no cuenta como cambio");
        e.aplicar (Editar::mover (*e.actual(), { { 0, 0 } }, 0.1, 0)); e.aplicar (Editar::mover (*e.actual(), { { 0, 0 } }, -0.1, 0));
        ok (e.cuantas() == 0 && e.actual() == e.detectado(), "llevarla y traerla la deja como estaba");
        e.aplicar ({ { 0, {}, NotaVista { 0.5, 1.5, 60, 100, -1.0f, {}, e.siguienteId (0) } } });
        ok (n (e, 3).fin == 1.0 && n (e, 0).inicio == 1.0 && e.deshacer() && e.actual() == e.detectado(), "una nota anadida que pisa a otra se corta, y al deshacer desaparece");
        e.aplicar (Editar::mover (*e.actual(), { { 0, 2 } }, 5.5, 0));
        ok (n (e, 2).inicio == 9.5 && n (e, 2).fin == 10.0, "nada pasa del final del audio");
        e.deshacer();
        e.aplicar (Editar::mover (*e.actual(), { { 0, 0 }, { 0, 1 }, { 0, 2 } }, -5.0, 100));
        ok (n (e, 0).inicio == 0.0 && std::abs (n (e, 2).inicio - 3.0) < 1e-9 && n (e, 1).tono == 127 && n (e, 0).tono == 125, "varias a la vez conservan sus distancias al llegar al tope");
        ok (Editar::dudosas (*r, 0, 0.99, 85) == Eleccion { { 0, 1 }, { 0, 2 } }, "las dudosas son las cortas y las flojas");

        // Cuantización: división y fuerza.
        const auto q = Exportador::cuantizar (r->pistas, r->rejilla, { 1, 1.0 })[0].notas;
        ok (q[1].inicio == 4.0 && q[1].fin == 6.0, "con division de negra, cada nota cae en un pulso");
        const auto m = Exportador::cuantizar (r->pistas, r->rejilla, { 1, 0.5 })[0].notas;
        ok (std::abs (m[1].inicio - 4.02) < 1e-9, "al 50 % se queda a medio camino");
        const auto s = Exportador::cuantizar (r->pistas, r->rejilla, { 1, 0.0 })[0].notas;
        ok (std::abs (s[1].inicio - 4.04) < 1e-9 && std::abs (s[1].fin - 6.0) < 1e-9, "al 0 % no se mueve");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

//==============================================================================
/** Ratón y teclado simulados sobre la vista de notas. */
struct Mano
{
    Rollo& r;
    juce::Point<float> abajo;
    juce::MouseEvent evento (juce::Point<float> p, juce::ModifierKeys m, int clics, bool arrastrado) const
    {
        const auto t = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), p, m, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                 juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &r, &r, t, abajo, t, clics, arrastrado };
    }
    static constexpr int izq = juce::ModifierKeys::leftButtonModifier, mayus = juce::ModifierKeys::shiftModifier, ctrl = juce::ModifierKeys::commandModifier, alt = juce::ModifierKeys::altModifier, medio = juce::ModifierKeys::middleButtonModifier;
    void pulsar (juce::Point<float> p, int m = izq, int clics = 1) { abajo = p; r.mouseDown (evento (p, m, clics, false)); }
    void llevar (juce::Point<float> p, int m = izq) { r.mouseDrag (evento (p, m, 1, true)); }
    void soltar (juce::Point<float> p, int m = izq, int clics = 1, bool arrastrado = true) { r.mouseUp (evento (p, m, clics, arrastrado)); }
    void clic (juce::Point<float> p, int m = izq) { pulsar (p, m); soltar (p, m, 1, false); }
    void doble (juce::Point<float> p, int m = izq) { clic (p, m); pulsar (p, m, 2); soltar (p, m, 2, false); }
    void arrastrar (juce::Point<float> a, juce::Point<float> b, int m = izq) { pulsar (a, m); for (int i = 1; i <= 5; ++i) llevar (a + (b - a) * ((float) i / 5.0f), m); soltar (b, m); }
    void tecla (int k, int m = 0) { r.keyPressed (juce::KeyPress (k, juce::ModifierKeys (m), 0)); }
};

int ventana (const juce::File& salida, const juce::StringArray& jsons)
{
    auto espera = [] (int ms) { esperar ([] { return false; }, ms); };
    for (const auto& ruta : jsons)
    {
        const juce::File json (ruta);
        const auto nombre = json.getParentDirectory().getFileName();
        std::cout << "-- " << nombre << std::endl;
        Procesador p;
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        const auto inicial = estadoCon (json);
        p.setStateInformation (inicial.getData(), (int) inicial.getSize());
        if (p.resultado() == nullptr) { ok (false, "se abre"); continue; }
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
        auto& e = dynamic_cast<Editor&> (*base);
        e.setSize (1200, 780);
        auto& rollo = e.vistas().rollo; auto& barra = e.vistas().barra; auto& l = e.tramo();
        Mano m { rollo, {} };
        auto foto = [&] (const juce::String& n) { espera (40); captura (e, salida.getChildFile (nombre + "_" + n + ".png")); };
        espera (60);

        // La pista con la que se prueba: la que más notas con curva tiene; si no, la que más notas.
        int pista = 0; size_t mejor = 0;
        for (int i = 0; i < (int) p.resultado()->pistas.size(); ++i)
        {
            const auto& q = p.resultado()->pistas[(size_t) i];
            size_t c = 0; for (const auto& n : q.notas) c += n.curva.empty() ? 1 : 1000;
            if (! q.bateria && c > mejor) { mejor = c; pista = i; }
        }
        e.verNotas (true, pista);
        auto notas = [&] () -> const std::vector<NotaVista>& { return p.resultado()->pistas[(size_t) pista].notas; };
        auto nota = [&] (int id) { const auto* n = Editar::buscar (*p.resultado(), { pista, id }); return n != nullptr ? *n : NotaVista { -1, -1, -1, 0 }; };
        auto centro = [&] (const NotaVista& n) { return rollo.caja (n).getCentre(); };
        // Una nota larga con sitio alrededor.
        int id = 0; double largo = 0;
        for (size_t i = 1; i + 1 < notas().size(); ++i) { const auto& n = notas()[i]; if (n.fin - n.inicio > largo && n.fin - n.inicio < 3.0) { largo = n.fin - n.inicio; id = n.id; } }
        auto acercar = [&] { const auto n = nota (id); l.poner (juce::jmax (0.0, n.inicio - 1.5), 4.0); };
        acercar();

        // Apagado, nada cambia.
        const auto antes = p.resultado();
        m.arrastrar (centro (nota (id)), centro (nota (id)) + juce::Point<float> (120, 30));
        m.clic (centro (nota (id))); m.tecla (juce::KeyPress::deleteKey);
        ok (p.resultado() == antes && rollo.elegidas().empty() && ! rollo.tecla (juce::KeyPress (juce::KeyPress::deleteKey)), "con Editar apagado, arrastrar y borrar no tocan nada, y las teclas son del DAW");

        e.editar (true); acercar(); espera (30);
        ok (rollo.editando() && barra.isVisible() && l.ver == Ver::detectado, "EDITAR enciende la edicion y su barra");
        {
            bool bien = true;
            for (auto* c : barra.getChildren()) for (auto* d : barra.getChildren())
                if (c < d && c->isVisible() && d->isVisible() && c->getBounds().intersects (d->getBounds())) { bien = false; std::cout << "   se pisan " << c->getTitle() << " y " << d->getTitle() << std::endl; }
            ok (bien, "los botones de la barra no se pisan");
        }

        const auto original = nota (id);
        const float porSegundo = (rollo.x (l.inicio + 1.0) - rollo.x (l.inicio));
        m.clic (centro (original));
        ok (rollo.elegidas() == Eleccion { { pista, id } }, "un clic elige la nota");
        foto ("1_elegida");
        m.arrastrar (centro (original), centro (original) + juce::Point<float> (60.0f, 2.0f));
        ok (std::abs (nota (id).inicio - original.inicio - 60.0 / porSegundo) < 1e-3 && nota (id).tono == original.tono && std::abs ((nota (id).fin - nota (id).inicio) - (original.fin - original.inicio)) < 1e-6, "arrastrar a un lado la mueve en el tiempo y no cambia el tono");
        m.tecla ('Z', Mano::ctrl);
        ok (nota (id) == original && p.resultado() == p.detectado(), "Ctrl+Z la devuelve a su sitio");
        m.tecla ('Y', Mano::ctrl);
        ok (nota (id).inicio != original.inicio, "Ctrl+Y la vuelve a mover");
        m.tecla ('Z', Mano::ctrl);
        const float fila = rollo.altoFila();
        const auto a = centro (nota (id));
        m.arrastrar (a, a + juce::Point<float> (2.0f, -2.0f * fila));
        ok (nota (id).tono == original.tono + 2 && nota (id).inicio == original.inicio, "arrastrar hacia arriba cambia el semitono y no el tiempo");
        ok (original.curva.empty() || (nota (id).curva.size() == original.curva.size() && nota (id).curva[3].semitonos == original.curva[3].semitonos), "y la afinacion sube con ella");
        foto ("2_movida");
        m.tecla ('Z', Mano::ctrl);
        m.arrastrar (centro (nota (id)), centro (nota (id)) + juce::Point<float> (0.0f, -fila), Mano::izq | Mano::alt);
        ok (nota (id).tono == original.tono + 1 && (original.curva.empty() || std::abs (nota (id).curva[3].semitonos + 1.0 - original.curva[3].semitonos) < 1e-9), "con Alt cambia la nota escrita y la afinacion se queda donde sonaba");
        m.tecla ('Z', Mano::ctrl);
        if (p.rejilla().hayPulso())
        {
            m.arrastrar (centro (nota (id)), centro (nota (id)) + juce::Point<float> (47.0f, 0.0f), Mano::izq | Mano::ctrl);
            const double x = p.rejilla().pulso (nota (id).inicio) * 4;
            ok (std::abs (x - std::round (x)) < 1e-6 && nota (id).inicio != original.inicio, "con Ctrl encaja en la rejilla");
            m.tecla ('Z', Mano::ctrl);
        }
        // Bordes.
        auto c = rollo.caja (nota (id));
        m.arrastrar ({ c.getRight() - 1.0f, c.getCentreY() }, { c.getRight() - 41.0f, c.getCentreY() });
        ok (std::abs (nota (id).fin - (original.fin - 40.0 / porSegundo)) < 2e-3 && nota (id).inicio == original.inicio, "arrastrar el final la acorta");
        m.tecla ('Z', Mano::ctrl);
        m.arrastrar ({ c.getX() + 1.0f, c.getCentreY() }, { c.getX() + 31.0f, c.getCentreY() });
        ok (std::abs (nota (id).inicio - (original.inicio + 30.0 / porSegundo)) < 2e-3 && nota (id).fin == original.fin, "arrastrar el principio mueve solo el principio");
        m.tecla ('Z', Mano::ctrl);
        // Cancelar a medias.
        m.pulsar (centro (nota (id))); m.llevar (centro (nota (id)) + juce::Point<float> (80, 0)); m.tecla (juce::KeyPress::escapeKey); m.soltar (centro (original) + juce::Point<float> (80, 0));
        ok (nota (id) == original && p.porDeshacer().isEmpty() , "Esc a medio arrastrar lo cancela");
        // Varias.
        l.poner (0.0, juce::jmin (l.duracion, 12.0));
        m.clic ({ (float) rollo.margen() + 2.0f, 2.0f });
        m.arrastrar ({ (float) rollo.margen() + 1.0f, 1.0f }, { (float) rollo.getWidth() - 1.0f, (float) rollo.getHeight() - 2.0f });
        size_t visibles = 0; for (const auto& n : notas()) visibles += rollo.x (n.inicio) < (float) rollo.getWidth() - 1.0f;
        ok (rollo.elegidas().size() == visibles && visibles > 1, "el recuadro elige las " + juce::String ((int) visibles) + " que hay dentro");
        foto ("3_varias");
        const auto unaDentro = *std::next (rollo.elegidas().begin(), 1);
        const auto cual = nota (unaDentro.id);
        m.clic (centro (cual), Mano::izq | Mano::mayus);
        ok (rollo.elegidas().size() == visibles - 1 && ! rollo.elegidas().contains (unaDentro), "Mayus y clic quita una");
        m.clic (centro (cual), Mano::izq | Mano::mayus);
        ok (rollo.elegidas().size() == visibles, "y la vuelve a sumar");
        const auto dist = nota (unaDentro.id).inicio - notas()[0].inicio;
        m.arrastrar (centro (cual), centro (cual) + juce::Point<float> (50, 0));
        ok (std::abs (nota (unaDentro.id).inicio - notas()[0].inicio - dist) < 1e-9 && nota (unaDentro.id).inicio > cual.inicio && p.edicion().cuantas() >= (int) visibles - 1, "arrastrar una de las elegidas las mueve todas a la vez");
        m.tecla ('Z', Mano::ctrl);
        m.clic (centro (cual));
        ok (rollo.elegidas().size() == 1, "un clic sin arrastrar se queda solo con esa");
        // Teclas.
        const auto t0 = nota (unaDentro.id);
        m.tecla (juce::KeyPress::upKey); m.tecla (juce::KeyPress::upKey); m.tecla (juce::KeyPress::downKey);
        ok (nota (unaDentro.id).tono == t0.tono + 1, "flechas arriba y abajo, de semitono en semitono");
        m.tecla (juce::KeyPress::upKey, Mano::mayus);
        ok (nota (unaDentro.id).tono == t0.tono + 13 && rollo.yTono (t0.tono + 13) >= 0.0f, "Mayus y flecha, una octava, y se sigue viendo");
        m.tecla (juce::KeyPress::rightKey);
        ok (std::abs (nota (unaDentro.id).inicio - t0.inicio - 0.01) < 1e-9, "flecha derecha, 10 ms");
        for (int i = 0; i < 5; ++i) m.tecla ('Z', Mano::ctrl);
        ok (p.resultado() == p.detectado(), "cada pulsacion se deshace por separado");
        if (p.rejilla().hayPulso())
        {
            m.tecla (juce::KeyPress::rightKey, Mano::ctrl);
            const double x = p.rejilla().pulso (nota (unaDentro.id).inicio) * 4;
            ok (std::abs (x - std::round (x)) < 1e-6 && nota (unaDentro.id).inicio > t0.inicio, "Ctrl y flecha, a la siguiente linea de la rejilla");
            m.tecla ('Z', Mano::ctrl);
        }
        const auto cuantas = notas().size();
        m.tecla (juce::KeyPress::deleteKey);
        ok (notas().size() == cuantas - 1 && nota (unaDentro.id).tono == -1 && rollo.elegidas().empty(), "Supr la borra");
        foto ("4_borrada");
        m.tecla (juce::KeyPress::deleteKey);
        ok (notas().size() == cuantas - 1 && rollo.tecla (juce::KeyPress (juce::KeyPress::deleteKey)), "Supr sin nada elegido no hace nada, y tampoco se le pasa al DAW");
        m.tecla ('Z', Mano::ctrl);
        m.tecla ('A', Mano::ctrl);
        ok (rollo.elegidas().size() == cuantas, "Ctrl+A las elige todas");
        m.tecla (juce::KeyPress::escapeKey);
        ok (rollo.elegidas().empty(), "Esc las suelta");
        // Añadir: un hueco donde no haya nada.
        {
            juce::Point<float> hueco;
            for (float y = 6.0f; y < (float) rollo.getHeight() - 6.0f && hueco.isOrigin(); y += 3.0f)
                for (float x = (float) rollo.margen() + 20.0f; x < (float) rollo.getWidth() - 200.0f && hueco.isOrigin(); x += 17.0f)
                {
                    bool libre = true;
                    for (const auto& n : notas()) if (rollo.caja (n).expanded (12.0f, 30.0f).intersects (juce::Rectangle<float> (x, y, 150.0f, 1.0f))) libre = false;
                    if (libre) hueco = { x, y };
                }
            m.doble (hueco);
            ok (notas().size() == cuantas + 1 && rollo.elegidas().size() == 1, "doble clic en un hueco anade una nota y la elige");
            const auto nueva = nota (rollo.elegidas().begin()->id);
            ok (std::abs (rollo.x (nueva.inicio) - hueco.x) < 1.0f && std::abs (rollo.yTono (nueva.tono) - hueco.y) <= rollo.altoFila() * 0.51f, "donde se ha pulsado");
            m.tecla ('Z', Mano::ctrl);
            m.clic (hueco); m.pulsar (hueco, Mano::izq, 2); m.llevar (hueco + juce::Point<float> (100, 0)); foto ("5_nueva"); m.soltar (hueco + juce::Point<float> (100, 0), Mano::izq, 2);
            const auto larga = nota (rollo.elegidas().begin()->id);
            ok (std::abs (rollo.x (larga.fin) - rollo.x (larga.inicio) - 100.0f) < 1.5f, "sin soltar, se le da la duracion");
            m.tecla ('Z', Mano::ctrl);
            ok (p.resultado() == p.detectado(), "y se deshace");
            m.clic (hueco);
            ok (std::abs (l.cursor - (l.inicio + (hueco.x - rollo.margen()) / (rollo.getWidth() - rollo.margen()) * l.visible)) < 0.01, "un clic en un hueco sigue moviendo la escucha");
        }
        // Moverse por la vista.
        l.poner (1.0, 5.0);
        m.arrastrar ({ 500, 100 }, { 400, 100 }, Mano::medio);
        ok (l.inicio > 1.1 && p.resultado() == p.detectado(), "con el boton central se desplaza la vista");

        // Afinación.
        acercar();
        if (! original.curva.empty())
        {
            m.clic (centro (nota (id)));
            const double cents0 = barra.cents.dame();
            barra.cents.alMover (cents0 + 30); barra.cents.alSoltar (cents0 + 30);
            ok (std::abs (nota (id).curva[5].semitonos - original.curva[5].semitonos - 0.3) < 1e-9 && std::abs (barra.cents.dame() - cents0 - 30) <= 1.0, "Cents la afina lo que dice");
            m.tecla ('Z', Mano::ctrl);
            barra.cents.alDobleClic();
            ok (std::abs (barra.cents.dame()) <= 1.0, "doble clic en Cents la centra");
            m.tecla ('Z', Mano::ctrl);
            barra.expresion.alSoltar (0.0);
            double s0 = 1e9, s1 = -1e9; for (const auto& q : nota (id).curva) { s0 = juce::jmin (s0, q.semitonos); s1 = juce::jmax (s1, q.semitonos); }
            ok (s1 - s0 < 1e-9 && barra.expresion.dame() == 100.0, "Expresion al 0 % la deja recta");
            foto ("6_recta");
            m.tecla ('Z', Mano::ctrl);
            rollo.ponerUtil (Rollo::Util::curva);
            const auto n = nota (id);
            const double t1 = n.inicio + (n.fin - n.inicio) * 0.3, t2 = n.inicio + (n.fin - n.inicio) * 0.7;
            const juce::Point<float> de (rollo.x (t1), rollo.yTono (n.tono + 1.0)), hasta (rollo.x (t2), rollo.yTono (n.tono - 1.0));
            m.pulsar (de); for (int i = 1; i <= 8; ++i) m.llevar (de + (hasta - de) * ((float) i / 8.0f)); foto ("7_dibujando"); m.soltar (hasta);
            const auto d = nota (id);
            std::cout << "   dibujado: " << Editar::enCurva (d, t1) << " " << Editar::enCurva (d, (t1 + t2) / 2) << " " << Editar::enCurva (d, t2) << "; nota de " << n.fin - n.inicio << " s, " << (hasta.x - de.x) << " px" << std::endl;
            ok (std::abs (Editar::enCurva (d, t1) - 1.0) < 0.06 && std::abs (Editar::enCurva (d, (t1 + t2) / 2)) < 0.06 && std::abs (Editar::enCurva (d, t2) + 1.0) < 0.06, "la curva pasa por donde se ha dibujado");
            ok (std::abs (Editar::enCurva (d, n.inicio + 0.001) - Editar::enCurva (n, n.inicio + 0.001)) < 1e-6, "y fuera de lo dibujado no cambia");
            foto ("8_dibujada");
            m.tecla ('Z', Mano::ctrl);
            m.pulsar (de, Mano::izq | Mano::mayus); m.llevar ({ de.x + 20, de.y + 60 }, Mano::izq | Mano::mayus); m.llevar (hasta, Mano::izq | Mano::mayus); m.soltar (hasta, Mano::izq | Mano::mayus);
            const auto q = nota (id); double peor = 0;
            for (double t = t1 + 0.01; t < t2 - 0.01; t += 0.01) peor = juce::jmax (peor, std::abs (Editar::enCurva (q, t) - (1.0 - 2.0 * (t - t1) / (t2 - t1))));
            ok (peor < 0.06, "con Mayus sale una recta");
            m.tecla ('Z', Mano::ctrl);
            rollo.ponerUtil (Rollo::Util::notas);
        }
        ok (p.resultado() == p.detectado(), "todo deshecho, queda lo detectado");
        // Dudosas.
        barra.buscarDudosas (true);
        barra.cortas.poner (120); barra.cortas.alMover (120);
        { Eleccion x; for (const auto& n : notas()) if (n.fin - n.inicio < 0.12 || n.vel < 30) x.insert ({ pista, n.id }); ok (rollo.elegidas() == x, "Dudosas elige las " + juce::String ((int) x.size()) + " cortas o flojas"); }
        foto ("9_dudosas");
        barra.buscarDudosas (false);
        m.tecla (juce::KeyPress::escapeKey);

        // Lo que se ve en cada vista del MIDI son los datos corregidos.
        m.clic (centro (nota (id))); m.tecla (juce::KeyPress::upKey); m.arrastrar (centro (nota (id)), centro (nota (id)) + juce::Point<float> (33, 0));
        const auto movida = nota (id);
        e.editar (false); e.verMidi (Ver::fiel);
        { bool esta = false; for (const auto& n : rollo.leido()[0].notas) esta = esta || (n.tono == movida.tono && std::abs (n.inicio - movida.inicio) < 0.001); ok (esta && ! rollo.editando(), "«Dentro del MIDI fiel» ensena la nota donde se ha dejado"); }
        foto ("10_fiel");
        if (p.puedeCuantizar())
        {
            e.verMidi (Ver::cuantizado);
            auto dentro = [&] (int d) { double peor = 0; for (const auto& n : rollo.leido()[0].notas) { const double x = p.rejilla().pulso (n.inicio) * d; peor = juce::jmax (peor, std::abs (x - std::round (x))); } return peor; };
            for (int d : { 1, 2, 8, 3 }) { p.cuantizarCon ({ d, 1.0 }); rollo.exportado(); ok (dentro (d) < 0.02, "cuantizado a 1/" + juce::String (d) + " de pulso, todo cae en su sitio"); }
            p.cuantizarCon ({ 1, 1.0 }); rollo.exportado(); foto ("11_negras");
            p.cuantizarCon ({});
        }
        e.verNotas (false); foto ("12_pistas");
        // Batería.
        for (int i = 0; i < (int) p.resultado()->pistas.size(); ++i)
            if (p.resultado()->pistas[(size_t) i].bateria)
            {
                pista = i;
                e.verNotas (true, i); e.editar (true); l.poner (0.0, 4.0); espera (30);
                const auto g = notas()[2];
                m.clic (centro (g));
                ok (rollo.elegidas() == Eleccion { { i, g.id } }, "bateria: un clic elige el golpe");
                const bool haciaArriba = rollo.caja (g).getY() > 40.0f;
                m.tecla (haciaArriba ? juce::KeyPress::upKey : juce::KeyPress::downKey);
                ok (nota (g.id).tono != g.tono && nota (g.id).inicio == g.inicio && nota (g.id).curva.empty(), "bateria: arriba y abajo cambian de pieza: de " + nombreGolpe (g.tono) + " a " + nombreGolpe (nota (g.id).tono));
                foto ("13_bateria");
                barra.cents.alMover (10); barra.cents.alSoltar (10);
                ok (nota (g.id).curva.empty() && ! barra.cents.isEnabled(), "bateria: no se le puede poner afinacion");
                e.editar (false);
                break;
            }
        // Todas las pistas a la vez.
        if (p.resultado()->pistas.size() > 1)
        {
            e.verNotas (true, -1); e.editar (true); l.poner (0.0, 6.0); espera (30);
            const auto total = p.resultado();
            m.doble ({ (float) rollo.margen() + 3.0f, 3.0f });
            ok (p.resultado() == total && barra.estado().contains ("Elige una sola pista"), "con todas a la vista, anadir pide elegir una");
            m.tecla ('A', Mano::ctrl); foto ("14_todas");
            // Velocidad con todas elegidas, que es el peor caso.
            const auto donde = rollo.caja (Editar::buscar (*p.resultado(), *rollo.elegidas().begin())[0]).getCentre();
            double arrastre = 0;
            m.pulsar (donde);
            for (int k = 1; k <= 12; ++k)
            {
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                m.llevar (donde + juce::Point<float> (5.0f * (float) k, 0)); rollo.createComponentSnapshot (rollo.getLocalBounds());
                arrastre = juce::jmax (arrastre, juce::Time::getMillisecondCounterHiRes() - t1);
            }
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            m.soltar (donde + juce::Point<float> (60, 0)); rollo.createComponentSnapshot (rollo.getLocalBounds());
            std::cout << "   " << rollo.elegidas().size() << " notas a la vez: arrastrar, " << juce::String (arrastre, 1) << " ms como mucho; soltar, " << juce::String (juce::Time::getMillisecondCounterHiRes() - t1, 1) << " ms" << std::endl;
        }
        // Velocidad moviendo una sola.
        {
            pista = 0; e.verNotas (true, 0); e.editar (true); l.poner (0.0, juce::jmin (l.duracion, 20.0));
            const auto n = notas()[notas().size() / 3]; l.poner (n.inicio - 5.0, 20.0);
            const auto donde = centro (n);
            double arrastre = 0;
            m.pulsar (donde);
            for (int k = 1; k <= 12; ++k)
            {
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                m.llevar (donde + juce::Point<float> (5.0f * (float) k, 0)); rollo.createComponentSnapshot (rollo.getLocalBounds());
                arrastre = juce::jmax (arrastre, juce::Time::getMillisecondCounterHiRes() - t1);
            }
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            m.soltar (donde + juce::Point<float> (60, 0));
            const double soltar = juce::Time::getMillisecondCounterHiRes() - t1;
            std::cout << "   una nota: arrastrar, " << juce::String (arrastre, 1) << " ms como mucho; soltar, " << juce::String (soltar, 1) << " ms" << std::endl;
            ok (arrastre < 16.0 && soltar < 50.0, "arrastrar cabe en un fotograma y soltar no se nota");
        }
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** Avisos, menú, botones, controles del cuantizado, y cientos de gestos al azar. */
int resto (const juce::File& salida, const juce::StringArray& jsons)
{
    auto espera = [] (int ms) { esperar ([] { return false; }, ms); };
    std::function<juce::Component* (juce::Component&, const juce::String&)> buscar = [&] (juce::Component& c, const juce::String& titulo) -> juce::Component*
    {
        for (auto* h : c.getChildren())
        {
            if (h->getTitle() == titulo) return h;
            if (auto* b = dynamic_cast<juce::TextButton*> (h); b != nullptr && b->getButtonText() == titulo) return h;
            if (auto* x = buscar (*h, titulo)) return x;
        }
        return nullptr;
    };
    for (const auto& ruta : jsons)
    {
        const juce::File json (ruta);
        const auto nombre = json.getParentDirectory().getFileName();
        std::cout << "-- " << nombre << std::endl;
        Procesador p;
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        const auto inicial = estadoCon (json);
        p.setStateInformation (inicial.getData(), (int) inicial.getSize());
        if (p.resultado() == nullptr) { ok (false, "se abre"); continue; }
        std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
        auto& e = dynamic_cast<Editor&> (*base);
        e.setSize (1200, 780); espera (60);
        auto& rollo = e.vistas().rollo; auto& barra = e.vistas().barra; auto& l = e.tramo();
        Mano m { rollo, {} };
        auto foto = [&] (const juce::String& n) { espera (40); captura (e, salida.getChildFile (nombre + "_" + n + ".png")); };
        auto* pestana = dynamic_cast<juce::Button*> (buscar (e, "EDITAR"));
        if (! p.puedeEditar())
        {
            e.editar (true);
            ok (pestana != nullptr && ! pestana->isEnabled() && ! rollo.editando() && dynamic_cast<juce::SettableTooltipClient*> (pestana)->getTooltip().contains ("Convertir"), "una conversion antigua no se puede corregir, y dice que hacer");
            continue;
        }
        pestana->onClick();
        ok (rollo.editando() && pestana->getToggleState(), "el boton EDITAR entra en la edicion");
        const auto original = p.detectado();
        int pista = 0; while (p.resultado()->pistas[(size_t) pista].notas.empty() || p.resultado()->pistas[(size_t) pista].bateria) if (++pista >= (int) p.resultado()->pistas.size()) { pista = -1; break; }
        if (pista >= 0)
        {
            e.verNotas (true, pista); e.editar (true);
            auto notas = [&] () -> const std::vector<NotaVista>& { return p.resultado()->pistas[(size_t) pista].notas; };
            // Curvas solo donde una nota suena sola.
            Cual sola { -1, 0 }, junta { -1, 0 };
            for (const auto& n : notas()) (Editar::admiteCurva (*p.resultado(), { pista, n.id }) ? sola : junta) = { pista, n.id };
            rollo.ponerUtil (Rollo::Util::curva);
            auto dibujar = [&] (Cual c, double semitonos)
            {
                const auto n = *Editar::buscar (*p.resultado(), c);
                l.poner (juce::jmax (0.0, n.inicio - 0.5), juce::jmax (1.0, n.fin - n.inicio + 1.0));
                const float y = rollo.yTono (n.tono), dy = rollo.altoFila() * (float) semitonos;
                m.arrastrar ({ rollo.x (n.inicio + (n.fin - n.inicio) * 0.2), y - dy }, { rollo.x (n.inicio + (n.fin - n.inicio) * 0.8), y - dy });
            };
            if (junta.pista >= 0)
            {
                dibujar (junta, 0.4);
                // El trazo va a la nota más cercana al ratón: si esa suena con otras, no hay cambio y se explica.
                ok (p.resultado() == original && barra.estado().contains ("varias notas a la vez"), "no se dibuja donde suenan varias notas a la vez, y dice por que");
                rollo.ponerUtil (Rollo::Util::notas);
                rollo.elegir ({ junta });
                ok (! barra.cents.isEnabled(), "Cents tampoco se ofrece ahi");
                foto ("1_acorde");
                rollo.ponerUtil (Rollo::Util::curva);
            }
            if (sola.pista >= 0)
            {
                p.bend = 2;
                const auto antes = e.avisoBend();
                dibujar (sola, 4.0);
                ok (p.resultado() != original && e.avisoBend().contains (juce::String::fromUTF8 ("±12 s")) && e.avisoBend() != antes, "si la curva no cabe en el pitch bend, el panel avisa: " + e.avisoBend());
                foto ("2_no_cabe");
                m.tecla ('Z', Mano::ctrl);
                ok (e.avisoBend() == antes, "y al deshacer, se quita");
            }
            rollo.ponerUtil (Rollo::Util::notas);
            // El menú, línea a línea.
            const Cual una { pista, notas()[notas().size() / 2].id };
            rollo.elegir ({ una });
            auto nota = [&] { return *Editar::buscar (*p.resultado(), una); };
            const auto n0 = nota();
            barra.orden (4); ok (nota().tono == n0.tono + 12, "menu: subir una octava");
            barra.orden (5); barra.orden (5); ok (nota().tono == n0.tono - 12, "menu: bajar una octava");
            barra.orden (8); ok (nota() == n0, "menu: volver a lo detectado");   // las que se recortaron al cruzarse con ella siguen cambiadas
            barra.orden (3); ok (nota().curva.empty() && nota().inicio == n0.inicio, "menu: tono fijo");
            barra.orden (9); ok (p.edicion().cuantas() == 0 && nota() == n0, "menu: quitar todos los cambios");
            m.tecla ('Z', Mano::ctrl); ok (nota().curva.empty(), "y hasta eso se puede deshacer");
            barra.orden (9);
            // Alt sobre una nota y «escribir el semitono que suena»: el camino de ida y el de vuelta.
            if (! n0.curva.empty() && std::abs (l.afinacion[(size_t) pista].centro[notas().size() / 2]) < 0.4)
            {
                m.tecla (juce::KeyPress::upKey, Mano::alt);
                ok (nota().tono == n0.tono + 1, "Alt y flecha cambian solo la nota escrita");
                barra.orden (1); ok (nota().tono == n0.tono && std::abs (nota().curva[2].semitonos - n0.curva[2].semitonos) < 1e-6, "menu: escribir el semitono que suena la devuelve");
                barra.orden (2); ok (std::abs (barra.cents.dame()) <= 1, "menu: centrar la afinacion");
                barra.orden (9);
            }
            // Botones.
            rollo.elegir ({ una });
            if (p.rejilla().hayPulso())
            {
                barra.rejilla.onClick();
                bool cae = false; for (int d : { 1, 2, 3, 4, 6, 8 }) { const double x = p.rejilla().pulso (nota().inicio) * d; cae = cae || std::abs (x - std::round (x)) < 1e-6; }
                ok (cae, "A la rejilla la deja en su sitio");
                barra.deshacer.onClick(); ok (nota() == n0, "boton Deshacer"); barra.rehacer.onClick(); barra.deshacer.onClick();
            }
            barra.fuerza.alMover (33); barra.fuerza.alSoltar (33);
            ok (nota().vel == 33 && barra.fuerza.dame() == 33, "Fuerza");
            barra.deshacer.onClick();
            barra.borrar.onClick(); ok (Editar::buscar (*p.resultado(), una) == nullptr, "boton Borrar"); barra.deshacer.onClick();
            // Sin ninguna nota: todo sigue en pie.
            m.tecla ('A', Mano::ctrl); m.tecla (juce::KeyPress::deleteKey);
            ok (notas().empty(), "se pueden borrar todas las de una pista");
            foto ("3_vacia"); e.verNotas (false); foto ("4_vacia_pistas"); e.verMidi (Ver::fiel); e.verNotas (true, pista); foto ("5_vacia_fiel");
            for (bool c : { false, true }) p.midi (c, pista);
            e.editar (true); m.tecla ('Z', Mano::ctrl); ok (p.ver == 0 && notas().empty(), "Ctrl+Z deshace primero lo ultimo, que es lo que se veia");
            m.tecla ('Z', Mano::ctrl); ok (p.resultado() == p.detectado(), "y despues vuelven");
        }
        // Controles del cuantizado.
        auto* division = dynamic_cast<juce::ComboBox*> (buscar (e, "Rejilla del MIDI cuantizado"));
        auto* ajuste = dynamic_cast<Mando*> (buscar (e, "Ajuste"));
        ok (division != nullptr && ajuste != nullptr && division->isEnabled() == (p.puedeCuantizar() && p.rejilla().completa()), "los controles del cuantizado estan");
        if (division->isEnabled())
        {
            auto datos = [&] { juce::MemoryOutputStream o; p.midi (true, -1).writeTo (o, 1); return o.getMemoryBlock(); };
            const auto normal = datos();
            division->setSelectedId (2, juce::sendNotificationSync); ok (p.cuantizacion().division == 1 && datos() != normal, "Negras cambia el MIDI cuantizado");
            ajuste->alEmpezar(); ajuste->alMover (70); ajuste->alMover (50); ajuste->alSoltar (50); ok (std::abs (p.cuantizacion().fuerza - 0.5) < 1e-9, "Ajuste al 50 %");
            foto ("6_ajuste");
            juce::MemoryBlock b; p.getStateInformation (b); Procesador q; q.setPlayConfigDetails (2, 2, 48000, 512); q.setStateInformation (b.getData(), (int) b.getSize());
            ok (q.cuantizacion() == p.cuantizacion(), "y se guarda con el proyecto");
            ajuste->alDobleClic(); division->setSelectedId (1, juce::sendNotificationSync);
            ok (datos() == normal, "en automatica y al 100 % vuelve a ser el de siempre");
        }
        // El DAW devuelve un estado anterior de la misma conversión con la ventana abierta (su propio deshacer).
        {
            juce::MemoryBlock antes; p.getStateInformation (antes);
            const auto notasAntes = p.resultado();
            p.bend = p.bend == 24 ? 2 : 24; p.mezcla = 0.9f; p.cuantizarCon ({ 2, 0.3 }); m.tecla ('A', Mano::ctrl); m.tecla (juce::KeyPress::rightKey); p.escucha.marcar ({ 1.0, 2.0 });
            espera (60);
            const auto movidas = p.resultado();
            p.setStateInformation (antes.getData(), (int) antes.getSize()); espera (80);
            ok (p.resultado()->pistas.size() == notasAntes->pistas.size() && p.edicion().cuantas() == 0 && ! e.regionVisible() && (! ajuste->isEnabled() || ajuste->dame() == juce::roundToInt (p.cuantizacion().fuerza * 100)) && rollo.editando(), "si el DAW deshace por su cuenta, la ventana se pone al dia y sigue en Editar");
            m.tecla ('Z', Mano::ctrl);
            ok (p.edicion().cuantas() > 0 && std::equal (p.resultado()->pistas.begin(), p.resultado()->pistas.end(), movidas->pistas.begin(), [] (const auto& x, const auto& y) { return x.notas == y.notas; }), "y hasta eso se puede deshacer aqui");
            barra.orden (9);
        }
        // Convertir con notas corregidas pregunta antes.
        {
            m.tecla ('A', Mano::ctrl); m.tecla (juce::KeyPress::rightKey);
            auto* convertir = dynamic_cast<juce::Button*> (buscar (e, "Convertir"));
            if (convertir != nullptr && p.ultimoAudio.existsAsFile())
            {
                const auto r = p.resultado();
                convertir->onClick(); espera (80);
                auto* d = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                ok (d != nullptr && ! p.conversion.activa() && d->getName().contains ("sin guardar"), "Convertir avisa de que hay notas corregidas y no empieza");
                if (d != nullptr) { captura (*d, salida.getChildFile (nombre + "_7_pregunta.png")); d->exitModalState (0); }
                espera (80);
                ok (! p.conversion.activa() && p.resultado() == r, "Cancelar lo deja todo igual");
            }
            else std::cout << "   (el audio original ya no esta: no se prueba la pregunta al convertir)" << std::endl;
            barra.orden (9);
        }
        // Las teclas, por el mismo camino que en el DAW: ventana de verdad (fuera de la pantalla) y mensajes a ella.
        {
            e.setTopLeftPosition (-4000, -4000);
            e.addToDesktop (juce::ComponentPeer::windowIsTemporary); e.setVisible (true); espera (60);
            auto* v = e.getPeer();
            auto tecla = [&] (int k, int mods = 0) { return v->handleKeyPress (juce::KeyPress (k, juce::ModifierKeys (mods), 0)); };
            int q = 0; while (p.resultado()->pistas[(size_t) q].notas.empty()) ++q;
            e.verNotas (true, q); e.editar (true); espera (30);
            const auto cuantas = p.resultado()->pistas[(size_t) q].notas.size();
            rollo.elegir ({ { q, p.resultado()->pistas[(size_t) q].notas[0].id } });
            const bool borra = tecla (juce::KeyPress::deleteKey) && p.resultado()->pistas[(size_t) q].notas.size() == cuantas - 1;
            const bool vuelve = tecla ('Z', Mano::ctrl) && p.resultado()->pistas[(size_t) q].notas.size() == cuantas;
            ok (borra && vuelve, "Supr y Ctrl+Z llegan a las notas desde la ventana");
            ok (! tecla (juce::KeyPress::spaceKey) && ! tecla ('S', Mano::ctrl) && ! tecla ('R'), "la barra espaciadora, Ctrl+S y las demas siguen siendo del DAW");
            e.editar (false); espera (30);
            ok (! tecla (juce::KeyPress::deleteKey) && ! tecla (juce::KeyPress::spaceKey) && ! tecla ('S', Mano::ctrl) && p.resultado()->pistas[(size_t) q].notas.size() == cuantas, "fuera de Editar, tambien Supr");
            ok (tecla ('Y', Mano::ctrl) && p.resultado()->pistas[(size_t) q].notas.size() == cuantas - 1 && tecla ('Z', Mano::ctrl) && p.resultado()->pistas[(size_t) q].notas.size() == cuantas, "y Ctrl+Z y Ctrl+Y siguen llegando a WAVIDI");
            for (auto* c : barra.getChildren()) if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && (b->getWantsKeyboardFocus() || b->getMouseClickGrabsKeyboardFocus())) ok (false, "un boton de la barra se queda con las teclas: " + b->getButtonText());
            e.removeFromDesktop(); e.editar (true);
        }
        // Un mono con el raton y el teclado. Los datos y el MIDI tienen que coincidir siempre, y todo tiene que poder deshacerse.
        std::mt19937 azar (11);
        auto dado = [&] (int n) { return (int) (azar() % (unsigned) n); };
        const int gestos = p.resultado()->pistas.size() > 1 && original->duracion > 60 ? 250 : 700;
        int hechos = 0; bool bien = true;
        for (int i = 0; i < gestos && bien; ++i)
        {
            if (dado (25) == 0) { e.verNotas (true, dado ((int) p.resultado()->pistas.size() + 1) - 1); e.editar (true); }
            if (dado (12) == 0) l.poner (dado (1000) * 0.001 * l.duracion, 0.05 + dado (1000) * 0.02);
            if (dado (10) == 0) rollo.ponerUtil (dado (2) ? Rollo::Util::notas : Rollo::Util::curva);
            auto punto = [&] { return juce::Point<float> ((float) (dado (rollo.getWidth() + 80) - 40), (float) (dado (rollo.getHeight() + 40) - 20)); };
            auto sobre = [&]
            {
                const int q = l.pista >= 0 ? l.pista : dado ((int) p.resultado()->pistas.size());
                const auto& v = p.resultado()->pistas[(size_t) q].notas;
                if (v.empty()) return punto();
                const auto c = rollo.caja (v[(size_t) dado ((int) v.size())]);
                return juce::Point<float> (c.getX() + (float) dado (101) * 0.01f * c.getWidth(), c.getCentreY());
            };
            const int mods = Mano::izq | (dado (4) == 0 ? Mano::mayus : 0) | (dado (5) == 0 ? Mano::ctrl : 0) | (dado (6) == 0 ? Mano::alt : 0);
            const auto antes = p.resultado();
            const int gesto = dado (9);
            switch (gesto)
            {
                case 0: case 1: { const auto a = sobre(); m.arrastrar (a, a + juce::Point<float> ((float) (dado (300) - 150), (float) (dado (120) - 60)), mods); break; }
                case 2: m.arrastrar (punto(), punto(), mods); break;
                case 3: m.clic (sobre(), mods); break;
                case 4: m.doble (punto(), Mano::izq); break;
                case 5: { const int k[] { juce::KeyPress::upKey, juce::KeyPress::downKey, juce::KeyPress::leftKey, juce::KeyPress::rightKey, juce::KeyPress::deleteKey, juce::KeyPress::escapeKey }; m.tecla (k[dado (6)], mods & ~Mano::izq); break; }
                case 6: m.tecla (dado (3) ? 'Z' : 'Y', Mano::ctrl); break;
                case 7: if (dado (3) == 0) barra.orden (1 + dado (8)); break;
                case 8: { const auto a = sobre(); m.pulsar (a, mods); m.llevar (a + juce::Point<float> (20, 5), mods); if (dado (2)) m.tecla (dado (2) ? 'Z' : juce::KeyPress::deleteKey, Mano::ctrl); m.soltar (a + juce::Point<float> (20, 5), mods); break; }
            }
            hechos += p.resultado() != antes;
            if (i % 20 == 0) rollo.createComponentSnapshot (rollo.getLocalBounds());
            // Orden, notas dentro del audio y sin solaparse en la misma tecla.
            for (const auto& q : p.resultado()->pistas)
            {
                std::map<int, double> acaba;
                double ultima = 0;
                for (const auto& n : q.notas)
                {
                    if (n.inicio < ultima - 1e-9 || n.fin <= n.inicio || n.fin > original->duracion + 0.05 + 1e-6 || n.tono < 0 || n.tono > 127 || n.vel < 1 || n.vel > 127) { bien = false; std::cout << "   nota " << n.id << ": " << juce::String (n.inicio, 6) << "-" << juce::String (n.fin, 6) << " tono " << n.tono << " fuerza " << n.vel << "; la anterior empieza en " << juce::String (ultima, 6) << ", el audio dura " << juce::String (original->duracion, 6) << std::endl; }
                    for (const auto& k : n.curva) if (! std::isfinite (k.semitonos) || k.t < n.inicio - 1e-6 || k.t > n.fin + 1e-6) { bien = false; std::cout << "   nota " << n.id << " " << juce::String (n.inicio, 6) << "-" << juce::String (n.fin, 6) << ": punto en " << juce::String (k.t, 6) << " con " << k.semitonos << std::endl; }
                    ultima = n.inicio;
                }
            }
            for (const auto& c : rollo.elegidas()) if (Editar::buscar (*p.resultado(), c) == nullptr) { bien = false; std::cout << "   elegida una que no existe: " << c.id << std::endl; }
            if (! bien) std::cout << "   se rompe en el gesto " << i << " (" << gesto << ", mods " << mods << ")" << std::endl;
        }
        ok (bien && hechos > gestos / 8, juce::String (gestos) + " gestos al azar, " + juce::String (hechos) + " con cambios: los datos aguantan");
        foto ("8_mono");
        // Lo que se lee del MIDI escrito son las notas de los datos.
        int distintas = 0;
        for (int i = 0; i < (int) p.resultado()->pistas.size(); ++i)
        {
            const auto& q = p.resultado()->pistas[(size_t) i];
            if (q.notas.empty()) continue;
            const auto f = p.midi (false, i);
            juce::MidiMessageSequence todo; for (int t = 0; t < f.getNumTracks(); ++t) todo.addSequence (*f.getTrack (t), 0.0);
            int notasMidi = 0; for (const auto* x : todo) notasMidi += x->message.isNoteOn();
            distintas += notasMidi != (int) q.notas.size();
        }
        ok (distintas == 0, "y el MIDI lleva las mismas notas que se ven");
        for (int i = 0; i < 2000 && p.porDeshacer().isNotEmpty(); ++i) p.deshacer();
        ok (p.edicion().cuantas() == 0 || p.porDeshacer().isEmpty(), "deshaciendo todo");
        bool igual = p.edicion().cuantas() == 0;
        std::cout << "   tras deshacer quedan " << p.edicion().cuantas() << " cambios" << std::endl;
        ok (igual, "se vuelve a lo detectado");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}

/** La síntesis frente a la que escribió el motor, y lo que sale por los altavoces al corregir. */
int escucha (const juce::StringArray& jsons)
{
    for (const auto& ruta : jsons)
    {
        const juce::File json (ruta);
        std::cout << "-- " << json.getParentDirectory().getFileName() << std::endl;
        const auto r = Resultado::leer (json);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> l (r != nullptr && r->escucha.existsAsFile() ? wav.createReaderFor (r->escucha.createInputStream().release(), true) : nullptr);
        if (l == nullptr) { std::cout << "   sin audio de comprobacion: no se mide" << std::endl; continue; }
        const int total = (int) juce::jmin (l->lengthInSamples, (juce::int64) (90.0 * l->sampleRate));
        juce::AudioBuffer<float> motor (3, total), mio (1, total);
        l->read (&motor, 0, total, 0, true, true);
        const Sintesis s (*r, l->sampleRate);
        mio.clear();
        // A trozos de tamaños raros: el resultado no puede depender de cómo se pida.
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        std::mt19937 azar (5);
        for (int i = 0; i < total;) { const int n = juce::jmin (total - i, 1 + (int) (azar() % 3000)); s.sumar (mio.getWritePointer (0, i), i, n); i += n; }
        const double coste = (juce::Time::getMillisecondCounterHiRes() - t0) / (total / l->sampleRate * 1000.0);
        bool bateria = false; for (const auto& p : r->pistas) bateria = bateria || (p.bateria && ! p.notas.empty());
        double xx = 0, yy = 0, xy = 0;
        for (int i = 0; i < total; ++i) { const double x = motor.getSample (2, i), y = mio.getSample (0, i); xx += x * x; yy += y * y; xy += x * y; }
        const double g = xy / yy, resto = xx - 2 * g * xy + g * g * yy, limpio = 10 * std::log10 (xx / juce::jmax (1e-12, resto));
        std::cout << "   ganancia " << juce::String (g, 4) << ", por energia " << juce::String (std::sqrt (xx / yy), 4) << ", se separa " << juce::String (-limpio, 1) << " dB; cuesta el " << juce::String (coste * 100, 2) << " % de un nucleo" << (bateria ? " (con bateria: su ruido es otro)" : "") << std::endl;
        ok (bateria ? limpio > 3.0 : limpio > 35.0, "la sintesis es la misma que la del motor");
        ok (coste < 0.2, "sobra velocidad para sintetizar mientras suena");

        // Por los altavoces. El mando de mezcla, al tope del MIDI.
        Procesador p;
        const double sr = l->sampleRate;
        p.setPlayConfigDetails (2, 2, sr, 512); p.prepareToPlay (sr, 512);
        const auto inicial = estadoCon (json);
        p.setStateInformation (inicial.getData(), (int) inicial.getSize());
        p.mezcla = 1.0f;
        auto graba = [&] (double desde, int bloques)
        {
            p.escucha.irA (desde);
            esperar ([] { return false; }, juce::SystemStats::getEnvironmentVariable ("ESPERA", "1000").getIntValue());   // la primera correccion mide el volumen de todas las notas, y con el ordenador ocupado tarda
            p.escucha.tocar();
            juce::AudioBuffer<float> todo (2, bloques * 512), b (2, 512);
            juce::MidiBuffer midi;
            double toca = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < bloques; ++i) { b.clear(); p.processBlock (b, midi); for (int c = 0; c < 2; ++c) todo.copyFrom (c, i * 512, b, c, 0, 512); toca += 512000.0 / sr; if (const double falta = toca - juce::Time::getMillisecondCounterHiRes(); falta > 1.0) juce::Thread::sleep ((int) falta); }   // al paso de un DAW
            p.escucha.parar(); b.clear(); p.processBlock (b, midi);
            return todo;
        };
        // El conversor de frecuencia no se vacía al saltar (sería un chasquido): desde la segunda vez, todo sale 3 muestras más tarde. Ni una más.
        constexpr int holgura = 4;
        auto parecido = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int desde)
        {
            double mejor = -1000.0;
            for (int k = -holgura; k <= holgura; ++k)
            {
                double x = 0, d = 0;
                for (int i = desde; i < a.getNumSamples() - holgura; ++i) { x += juce::square ((double) a.getSample (0, i)); d += juce::square ((double) a.getSample (0, i) - b.getSample (0, i + k)); }
                mejor = juce::jmax (mejor, 10 * std::log10 (juce::jmax (1e-12, x) / juce::jmax (1e-12, d)));
            }
            return mejor;
        };
        // Una nota que suene sola se vería mejor, pero vale cualquiera: se compara todo el tramo.
        int pista = 0; while (r->pistas[(size_t) pista].notas.empty()) ++pista;
        const auto nota = r->pistas[(size_t) pista].notas[r->pistas[(size_t) pista].notas.size() / 2];
        const double donde = juce::jmax (0.0, nota.inicio - 0.2);
        const auto antes = graba (donde, 100);
        double energia = 0; for (int i = 0; i < antes.getNumSamples(); ++i) energia += juce::square ((double) antes.getSample (0, i));
        ok (energia > 0.01, "suena el MIDI del archivo");
        // Un cambio que no se oye (en otra punta) deja lo demás igual: mismo timbre y mismo volumen.
        const auto& ultima = r->pistas[(size_t) pista].notas.front();
        const auto lejos = Editar::fuerza (*p.resultado(), { { pista, ultima.id } }, ultima.vel > 64 ? -5 : 5);
        const bool separadas = nota.inicio - ultima.fin > 1.0;
        p.editar (lejos);
        const auto igual = graba (donde, 100);
        const double db = parecido (antes, igual, 2048);
        if (separadas) { std::cout << "   lo no tocado se separa " << juce::String (-db, 1) << " dB" << std::endl; ok (bateria ? db > 3.0 : db > 30.0, "tras corregir otra nota, este trozo suena igual que antes"); }
        // Y borrar la nota se oye, sin tocar la reproducción.
        p.deshacer();
        p.editar (Editar::borrar (*p.resultado(), { { pista, nota.id } }));
        const auto sin = graba (donde, 100);
        juce::AudioBuffer<float> esperado (1, sin.getNumSamples()); esperado.clear();
        Sintesis (*p.resultado(), sr).sumar (esperado.getWritePointer (0), std::llround (donde * sr), esperado.getNumSamples());
        // Sin los primeros 6 ms, que son el fundido de entrada.
        const int entrada = 256;
        double sinE = 0; for (int i = entrada; i < sin.getNumSamples(); ++i) sinE += juce::square ((double) sin.getSample (0, i));
        double espE = 0, cruz = 0;
        for (int k = 0; k <= holgura; ++k)
        {
            double e = 0, c = 0; for (int i = entrada; i < sin.getNumSamples(); ++i) { e += juce::square ((double) esperado.getSample (0, i - k)); c += (double) esperado.getSample (0, i - k) * sin.getSample (0, i); }
            if (c >= cruz) { cruz = c; espE = e; }
        }
        ok (parecido (antes, sin, 2048) < 40.0, "al borrar una nota, deja de sonar igual");
        ok (sinE < 1e-9 ? espE < 1e-9 : cruz / std::sqrt (sinE * espE) > 0.999, "y suena exactamente lo que dicen los datos");
        p.deshacer();
        const auto vuelta = graba (donde, 100);
        ok (parecido (antes, vuelta, 2048) > 80.0, "al deshacer, vuelve el sonido del archivo");
        // Corregir mientras suena no corta la reproducción ni la mueve de sitio.
        p.escucha.irA (donde); esperar ([] { return false; }, 100); p.escucha.tocar();
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer midi;
        for (int i = 0; i < 10; ++i) { b.clear(); p.processBlock (b, midi); juce::Thread::sleep (8); }
        const double p0 = p.escucha.posicion();
        p.editar (Editar::borrar (*p.resultado(), { { pista, nota.id } }));
        ok (p.escucha.sonando() && std::abs (p.escucha.posicion() - p0) < 0.05, "corregir mientras suena no la para ni la mueve");
        int mudos = 0; for (int i = 0; i < 40; ++i) { b.clear(); p.processBlock (b, midi); if (b.getMagnitude (0, 512) < 1e-6f) ++mudos; juce::Thread::sleep (8); }
        std::cout << "   silencio tras el cambio: " << juce::String (mudos * 512 / sr * 1000, 0) << " ms como mucho" << std::endl;
        p.escucha.parar();
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
}

namespace
{
bool identicos (const Resultado& a, const Resultado& b)
{
    if (! iguales (a, b)) return false;
    for (size_t i = 0; i < a.pistas.size(); ++i) if (! (a.pistas[i].rasgos() == b.pistas[i].rasgos())) return false;
    return true;
}

/** Lo que se puede hacer con las pistas, al azar y mezclado con cambios en las notas. */
Paso pistaAlAzar (juce::Random& z, const Procesador& p, juce::String& que)
{
    const auto r = p.resultado();
    const int n = (int) r->pistas.size(), a = z.nextInt (n), b = z.nextInt (n);
    const auto& i = MenuPistas::instrumentos()[(size_t) z.nextInt ((int) MenuPistas::instrumentos().size())];
    switch (z.nextInt (9))
    {
        case 0: que = "nombre"; return Editar::renombrar (*r, a, juce::String::fromUTF8 ("Pista ñ ") + juce::String (z.nextInt (100)));
        case 1: que = "instrumento"; return MenuPistas::paso (p, a, MenuPistas::instrumento + z.nextInt ((int) MenuPistas::instrumentos().size()));
        case 2: que = "unir"; return z.nextInt (4) == 0 ? MenuPistas::paso (p, a, MenuPistas::unir + b) : Paso {};
        case 3: que = "crear"; return n < 14 ? (z.nextInt (4) == 0 ? MenuPistas::paso (p, -1, MenuPistas::anadirBateria) : Editar::crear (*r, Theme::u8 (i.nombre), i.programa, false)) : Paso {};
        case 4: que = "quitar"; return z.nextInt (3) == 0 ? MenuPistas::paso (p, a, MenuPistas::quitar) : Paso {};
        case 5: que = "volver"; return MenuPistas::paso (p, a, MenuPistas::volver);
        default:
        {
            Eleccion s;
            const auto& notas = r->pistas[(size_t) a].notas;
            if (! notas.empty()) for (int k = 1 + z.nextInt (60); --k >= 0;) s.insert ({ a, notas[(size_t) z.nextInt ((int) notas.size())].id });
            if (z.nextInt (4) == 0 && n < 14) { que = "a una nueva"; return MenuPistas::pasar (p, s, r->pistas[(size_t) a].bateria ? (int) MenuPistas::anadirBateria : MenuPistas::anadir + z.nextInt (20)); }
            que = "pasar"; return MenuPistas::pasar (p, s, MenuPistas::unir + b);
        }
    }
}

/** Las parejas que suenan a la vez en una misma pista con pitch bend de por medio. Pasar notas o unir pistas no puede crear ninguna:
    la curva de una movería a la otra. Solo valen las que ya estaban juntas, o que el motor oyó juntas. */
using Pareja = std::array<double, 4>;
std::set<Pareja> conCurvaDeOtra (const Resultado& r)
{
    std::set<Pareja> s;
    for (const auto& p : r.pistas)
        for (size_t a = 0; a < p.notas.size(); ++a)
            for (size_t b = a + 1; b < p.notas.size() && p.notas[b].inicio < p.notas[a].fin - Exportador::ligadura; ++b)
                if (const auto &x = p.notas[a], &y = p.notas[b]; (! x.curva.empty() || ! y.curva.empty()) && juce::jmin (x.fin, y.fin) - y.inicio > Exportador::ligadura)
                {
                    const std::pair<double, double> u { x.inicio, x.tono }, v { y.inicio, y.tono };
                    const auto &k = juce::jmin (u, v), &l = juce::jmax (u, v);
                    s.insert ({ k.first, k.second, l.first, l.second });
                }
    return s;
}

int pistas (const juce::StringArray& jsons)
{
    for (const auto& ruta : jsons)
    {
        const juce::File json (ruta);
        std::cout << "== " << json.getParentDirectory().getFileName() << std::endl;
        Procesador p;
        p.prepareToPlay (44100, 512);
        const auto inicial = estadoCon (json);
        p.setStateInformation (inicial.getData(), (int) inicial.getSize());
        if (p.resultado() == nullptr || ! p.puedeEditar()) { ok (false, "se abre"); continue; }
        const auto fiel = bytes (p.midi (false));
        juce::Random z (juce::String (json.getParentDirectory().getFileName()).hashCode() + 1);
        const auto delMotor = conCurvaDeOtra (*p.detectado());
        std::map<juce::String, int> cuenta;
        std::vector<std::shared_ptr<const Resultado>> fotos { p.resultado() };
        juce::String mal;
        int hechos = 0; double peor = 0;
        const auto t0 = juce::Time::getMillisecondCounter();
        while (hechos < 450 && mal.isEmpty() && juce::Time::getMillisecondCounter() - t0 < 25000)
        {
            juce::String que;
            const bool dePista = z.nextInt (3) != 0;
            const auto s = dePista ? pistaAlAzar (z, p, que) : Paso { alAzar (z, p, que), {} };
            auto juntas = conCurvaDeOtra (*p.resultado());
            juntas.insert (delMotor.begin(), delMotor.end());
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            if (! p.editar (s)) continue;
            peor = juce::jmax (peor, juce::Time::getMillisecondCounterHiRes() - t1);
            ++hechos; ++cuenta[que];
            fotos.push_back (p.resultado());
            mal = reglas (p.edicion());
            if (mal.isEmpty()) mal = contraMidi (p);
            if (que == "pasar" || que == "unir" || que == "a una nueva")
                for (const auto& x : conCurvaDeOtra (*p.resultado())) if (mal.isEmpty() && ! juntas.contains (x)) mal = "una curva mueve a otra nota en " + juce::String (x[2], 3);
            if (mal.isEmpty())
            {
                // En el MIDI van, por orden y con su nombre, las que se ven y tienen notas.
                const auto r = p.resultado(); const auto f = p.midi (false); int t = 1;
                for (const auto& q : r->pistas)
                {
                    if (q.quitada && ! q.notas.empty()) mal = "una quitada conserva notas";
                    if (q.notas.empty()) continue;
                    juce::String n; int programa = -1;
                    for (const auto* e : *f.getTrack (t++)) { if (e->message.isTrackNameEvent()) n = e->message.getTextFromTextMetaEvent(); if (e->message.isProgramChange()) programa = e->message.getProgramChangeNumber(); }
                    if (n != q.nombre || (! q.bateria && programa != q.programa)) mal = "en el MIDI, " + q.nombre + " va como " + n + " con el programa " + juce::String (programa);
                }
                if (r->visibles() < 1) mal = "se ha quedado sin pistas";
            }
            if (mal.isNotEmpty()) mal = que + " (" + juce::String (hechos) + "): " + mal;
            if (z.nextInt (8) == 0)
            {
                const int k = 1 + z.nextInt (juce::jmin (8, hechos));
                for (int i = 0; i < k; ++i) p.deshacer();
                if (! identicos (*p.resultado(), *fotos[fotos.size() - 1 - (size_t) k])) mal = que + ": deshacer no vuelve a lo mismo";
                for (int i = 0; i < k; ++i) p.rehacer();
                if (! identicos (*p.resultado(), *fotos.back())) mal = que + ": rehacer no vuelve a lo mismo";
            }
            if (z.nextInt (25) == 0)
            {
                juce::MemoryBlock e; p.getStateInformation (e);
                Procesador q; q.setStateInformation (e.getData(), (int) e.getSize());
                if (q.resultado() == nullptr || ! identicos (*q.resultado(), *p.resultado()) || bytes (q.midi (false)) != bytes (p.midi (false)) || q.edicion().cuantas() != p.edicion().cuantas()) mal = que + ": al reabrir no es lo mismo";
            }
        }
        juce::String detalle;
        for (const auto& [q, n] : cuenta) detalle << " " << q << " " << n;
        std::cout << "   " << hechos << " cambios:" << detalle << "; el peor " << juce::String (peor, 1) << " ms; " << p.resultado()->pistas.size() << " pistas, " << p.resultado()->visibles() << " a la vista" << std::endl;
        ok (mal.isEmpty() && hechos > 80, "tras cada cambio de pistas o de notas coinciden datos y MIDI, y guardar y deshacer no pierden nada " + mal);
        const auto final = p.resultado();
        while (p.deshacer()) {}
        ok (p.resultado() == p.detectado() && bytes (p.midi (false)) == fiel, "deshacerlo todo devuelve exactamente lo detectado");
        while (p.rehacer()) {}
        ok (identicos (*p.resultado(), *final), "y rehacerlo, lo ultimo");
        p.restaurarTodo();
        ok (p.resultado() == p.detectado() && p.deshacer() && identicos (*p.resultado(), *final), "quitar todos los cambios quita tambien los de pistas, y se puede deshacer");

        // Guardado dañado: nunca pistas a medias.
        juce::MemoryBlock estado; p.getStateInformation (estado);
        auto t = juce::ValueTree::readFromData (estado.getData(), estado.getSize());
        bool aguanta = true;
        for (int k = 0; k < 40; ++k)
        {
            auto roto = t.createCopy();
            auto hijo = roto.getChildWithName ("PISTAS");
            if (! hijo.isValid()) { aguanta = false; break; }
            for (int j = 0; j < 1 + k / 8; ++j)
            {
                auto h = hijo.getNumChildren() > 0 && z.nextInt (3) != 0 ? hijo.getChild (z.nextInt (hijo.getNumChildren())) : hijo;
                if (h.getNumProperties() == 0) continue;
                const auto nombre = h.getPropertyName (z.nextInt (h.getNumProperties()));
                switch (z.nextInt (4)) { case 0: h.removeProperty (nombre, nullptr); break; case 1: h.setProperty (nombre, z.nextInt(), nullptr); break; case 2: h.setProperty (nombre, "basura", nullptr); break;
                                         default: if (h != hijo) hijo.removeChild (h, nullptr); }
            }
            juce::MemoryOutputStream m; roto.writeToStream (m);
            Procesador x; x.setStateInformation (m.getData(), (int) m.getDataSize());
            aguanta = aguanta && x.resultado() != nullptr && x.resultado()->visibles() > 0 && reglas (x.edicion()).isEmpty() && x.midi (false).getNumTracks() > 0;
        }
        ok (aguanta, "un guardado danado no rompe nada");
    }
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
}

int pruebaEdicion (const juce::File& salida, const juce::String& parte, const juce::StringArray& jsons)
{
    salida.createDirectory();
    if (parte == "pistas") return pistas (jsons);
    if (parte == "ventana") return ventana (salida, jsons);
    if (parte == "resto") return resto (salida, jsons);
    if (parte == "escucha") return escucha (jsons);
    return datos (jsons);
}
