#include "Processor.h"
#include "Editor.h"
#include <thread>

static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
static juce::String texto (const std::set<int>& s) { juce::StringArray a; for (int i : s) a.add (juce::String (i)); return a.joinIntoString (" "); }
static std::set<int> numeros (const juce::var& v) { std::set<int> s; for (const auto& x : juce::StringArray::fromTokens (v.toString(), " ", {})) if (x.isNotEmpty()) s.insert (x.getIntValue()); return s; }

//==============================================================================
std::shared_ptr<const Resultado> Resultado::leer (const juce::File& f)
{
    const auto v = juce::JSON::parse (f);
    if (! v.isObject() || ! v["pistas"].isArray())
        return nullptr;
    auto r = std::make_shared<Resultado>();
    // Junto al resultado, si está ahí: la carpeta se puede mover o venir de otro ordenador.
    auto archivo = [&] (const char* k)
    {
        const auto s = v[k].toString();
        if (const auto n = s.substring (juce::jmax (s.lastIndexOfChar ('\\'), s.lastIndexOfChar ('/')) + 1); n.isNotEmpty())
            if (const auto a = f.getSiblingFile (n); a.existsAsFile()) return a;
        return juce::File::isAbsolutePath (s) ? juce::File (s) : juce::File();
    };
    r->fiel = archivo ("fiel");
    r->cuantizado = archivo ("cuantizado");
    r->escucha = archivo ("escucha");
    r->duracion = v["duracion"];
    auto numeros = [] (const juce::var& lista, bool crecientes)
    {
        std::vector<double> d;
        if (const auto* a = lista.getArray())
            for (const auto& x : *a)
                if (const double t = x; ! crecientes || d.empty() || t > d.back()) d.push_back (t);
        return d;
    };
    auto leerRejilla = [&] (const juce::var& g, const char* origen, const char* estable)
    {
        Rejilla q;
        q.pulsos = numeros (g["pulsos"], true);
        q.compas = juce::jlimit (1, 32, (int) g["compas"]);
        q.desfase = juce::jmax (0, (int) g["desfase"]);
        q.origen = g[origen].toString();
        q.estable = g[estable];
        const double periodo = g.hasProperty ("periodo") ? (double) g["periodo"] : 60.0 / juce::jmax (1.0, (double) g["bpm"]);
        q.periodo = periodo > 0.01 && periodo < 10.0 ? periodo : 0.5;
        return q;
    };
    if (const auto& t = v["ritmo"]; t.isObject())
    {
        r->conRitmo = true;
        r->ritmo = { numeros (t["pulsos"], true), numeros (t["fuertes"], true), (double) t["paso"], (bool) t["claro"] };
        r->rejilla = leerRejilla (t["auto"], "origen", "estable");
    }
    else
    {
        r->rejilla = leerRejilla (v, "tempo_origen", "tempo_estable");
        if (! (bool) v["tempo_detectado"]) r->rejilla.origen = "ninguno";
        else if (r->rejilla.origen.isEmpty()) r->rejilla.origen = "detectado";   // la 0.1 no decía de dónde salía
    }
    r->equipo = v["equipo"].toString();
    if (const auto* o = v["separadas"].getDynamicObject())
        for (const auto& s : o->getProperties())
            if (const auto a = f.getSiblingFile (s.value["archivo"].toString()); a.existsAsFile())
                r->separadas[s.name.toString()] = { a, juce::jlimit (1.0f, 1000.0f, (float) s.value["ganancia"]) };
    for (const auto& p : *v["pistas"].getArray())
    {
        PistaVista q;
        q.nombre = p["nombre"].toString();
        q.bateria = p["bateria"];
        q.programa = p["programa"];
        q.instrumento = q.nombre;
        q.modelo = p["modelo"].toString();
        if (const auto de = p["de"].toString(); r->separadas.contains (de)) q.separadas.add (de);
        if (const auto* a = p["notas"].getArray())
            for (const auto& n : *a)
                if (n.size() == 4)
                    q.notas.push_back ({ (double) n[0], (double) n[1], (int) n[2], (int) n[3], -1.0f, {}, (int) q.notas.size() });
        // Lo siguiente falta en los resultados anteriores a la versión 0.2: se leen igual, sin ello.
        if (const auto* a = p["exactos"].getArray(); a != nullptr && (size_t) a->size() == q.notas.size())
            for (int i = 0; i < a->size(); ++i)
                if (! (*a)[i].isVoid())
                    q.notas[(size_t) i].exacto = (float) (*a)[i];
        if (const auto* o = p["curvas"].getDynamicObject())
            for (const auto& c : o->getProperties())
            {
                const auto i = (size_t) c.name.toString().getIntValue();
                const auto* a = c.value.getArray();
                if (a == nullptr || i >= q.notas.size()) continue;
                for (const auto& x : *a)
                    if (x.size() == 2)
                        q.notas[i].curva.push_back ({ (double) x[0], (double) x[1] });
            }
        if (const auto* a = p["pedal"].getArray())
            for (const auto& x : *a)
                if (x.size() == 2)
                    q.pedal.emplace_back ((double) x[0], (double) x[1]);
        r->pistas.push_back (std::move (q));
    }
    return r;
}

//==============================================================================
juce::File Conversion::raiz()
{
    // AUDIOTOMIDI_HOME es el nombre anterior de la variable.
    for (const char* n : { "WAVIDI_HOME", "AUDIOTOMIDI_HOME" })
        if (const auto env = juce::SystemStats::getEnvironmentVariable (n, {}); juce::File::isAbsolutePath (env))
            return juce::File (env);
   #if JUCE_WINDOWS
    // La que apuntó el instalador. Si alguien la ha borrado, vale la carpeta de desarrollo.
    for (const char* n : { "HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE" })
        if (const auto c = juce::WindowsRegistry::getValue (juce::String (n) + "\\Software\\Blackpanda\\WAVIDI\\Motor"); juce::File::isAbsolutePath (c) && hayMotor (juce::File (c)))
            return juce::File (c);
   #elif JUCE_MAC
    // La que deja «Preparar WAVIDI», sin pedir contraseña.
    if (const auto c = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Application Support/Blackpanda/WAVIDI"); hayMotor (c) || ! hayMotor (juce::File (u8 (ATM_RAIZ))))
        return c;
   #endif
    return juce::File (u8 (ATM_RAIZ));
}

juce::File Conversion::python (const juce::File& c)
{
   #if JUCE_WINDOWS
    return c.getChildFile ("motor/venv/Scripts/python.exe");
   #else
    return c.getChildFile ("motor/python/bin/python3");
   #endif
}

bool Conversion::hayMotor (const juce::File& c)
{
    return python (c).existsAsFile() && c.getChildFile ("motor/convertir.py").existsAsFile();
}

juce::File Conversion::tiempos()
{
    // No va con el motor: instalado en Archivos de programa, ahí no se puede escribir.
   #if JUCE_WINDOWS
    const auto casa = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
   #else
    const auto casa = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Application Support");
   #endif
    return casa.getChildFile ("Blackpanda/WAVIDI/tiempos.json");
}

void Conversion::ponerError (const juce::String& s)
{
    const juce::ScopedLock l (cerrojo);
    fallo = s;
}

void Conversion::empezar (const juce::File& audio, const juce::String& modo, double bpmProyecto, double tempoManual, int bend)
{
    cancelar();
    {
        const juce::ScopedLock l (cerrojo);
        fallo = {}; nota = {}; tabla.clear();
        mensaje = u8 ("Arrancando el motor");
    }
    valor = 0.0; faltan = -1.0;
    empezo = juce::Time::getMillisecondCounterHiRes();
    const auto r = raiz();
    const auto guion = r.getChildFile ("motor/convertir.py");
    if (! hayMotor (r))
       #if JUCE_MAC
        return ponerError (u8 ("Falta preparar el motor. Abre «Preparar WAVIDI», en Aplicaciones, Blackpanda, WAVIDI."));
       #else
        return ponerError (u8 ("No encuentro el motor de WAVIDI en ") + r.getFullPathName() + u8 (". Si está en un disco externo, conéctalo. Si no, vuelve a pasar el instalador."));
       #endif

    // Cada conversión tiene su propia carpeta: no pisa las anteriores ni escribe junto a los audios del usuario,
    // y el proyecto del DAW puede reabrirla.
    const auto nombre = juce::File::createLegalFileName (audio.getFileNameWithoutExtension()).substring (0, 60).trim();
    carpeta = Sesiones::carpeta().getNonexistentChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S ") + nombre, {}, true);
    if (! carpeta.createDirectory().wasOk())
        return ponerError (u8 ("No se puede escribir en ") + Sesiones::carpeta().getFullPathName());
    json = carpeta.getChildFile ("resultado.json");

    orden = { python (r).getFullPathName(), guion.getFullPathName(), audio.getFullPathName(),
              "--salida", carpeta.getFullPathName(), "--modo", modo, "--bend", juce::String (bend),
              "--json", json.getFullPathName(), "--escucha", carpeta.getChildFile ("escucha.wav").getFullPathName(),
              "--detalle", "--separadas", carpeta.getChildFile ("separadas").getFullPathName(),
              "--tiempos", tiempos().getFullPathName() };
    if (bpmProyecto > 0)
        orden.addArray ({ "--bpm", juce::String (bpmProyecto, 6) });
    if (tempoManual > 0)
        orden.addArray ({ "--tempo", juce::String (tempoManual, 6) });
    startThread();
}

void Conversion::cancelar()
{
    // run() comprueba la señal entre lecturas y mata el proceso.
    stopThread (15000);
}

void Conversion::entender (const juce::var& v)
{
    const auto tipo = v["tipo"].toString();
    if (tipo == "progreso")
    {
        valor = (double) v["valor"];
        mensaje = v["texto"].toString();
        faltan = v.hasProperty ("quedan") && ! v["quedan"].isVoid() ? (double) v["quedan"] : -1.0;
    }
    else if (tipo == "aviso") nota = v["texto"].toString();
    else if (tipo == "error") fallo = v["texto"].toString();
    else if (tipo == "plan")
    {
        std::vector<Fila> nueva;
        if (const auto* a = v["pasos"].getArray())
            for (const auto& p : *a)
            {
                Fila f;
                for (const auto& q : tabla) if (q.id == p["id"].toString()) f = q;   // lo ya hecho se conserva
                f.id = p["id"].toString(); f.nombre = p["nombre"].toString(); f.modelo = p["modelo"].toString();
                nueva.push_back (std::move (f));
            }
        tabla = std::move (nueva);
    }
    else if (tipo == "paso")
        for (auto& f : tabla)
            if (f.id == v["id"].toString())
            {
                f.estado = v["estado"].toString() == "hecho" ? Fila::hecha : Fila::ahora;
                if (f.estado == Fila::ahora) { desdePaso = juce::Time::getMillisecondCounterHiRes(); break; }
                f.segundos = v["segundos"];
                f.encontrados = v["encontrados"];
                f.bpm = v["bpm"];
                if (const auto* a = v["pistas"].getArray())
                    for (const auto& p : *a) f.pistas.emplace_back (p["nombre"].toString(), (int) p["notas"]);
                break;
            }
}

std::vector<Conversion::Fila> Conversion::filas() const
{
    const juce::ScopedLock l (cerrojo);
    auto t = tabla;
    for (auto& f : t) if (f.estado == Fila::ahora) f.segundos = (juce::Time::getMillisecondCounterHiRes() - desdePaso) * 0.001;
    return t;
}

juce::File Conversion::diario()
{
   #if JUCE_MAC
    // La carpeta temporal de Python. La de JUCE en Mac es otra.
    if (const auto t = juce::SystemStats::getEnvironmentVariable ("TMPDIR", {}); juce::File::isAbsolutePath (t)) return juce::File (t).getChildFile ("AudioToMidi.log");
   #endif
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AudioToMidi.log");
}

/** El motor acaba de cerrarse y Windows aún puede tener cogido lo que estaba escribiendo: se insiste hasta que lo suelta. */
static void quitarCarpeta (const juce::File& carpeta)
{
    for (int i = 0; ! carpeta.deleteRecursively() && i < 100; ++i) juce::Thread::sleep (30);
}

void Conversion::run()
{
    juce::ChildProcess proceso;
    if (! proceso.start (orden, juce::ChildProcess::wantStdOut))
        return ponerError (u8 ("No se pudo arrancar el motor."));

    // Un segundo hilo espera la señal de cancelar: la lectura del proceso es bloqueante.
    std::atomic<bool> leido { false };
    std::thread vigia ([&] { while (! leido && ! threadShouldExit()) juce::Thread::sleep (30); if (! leido) proceso.kill(); });

    bool bien = false;
    juce::MemoryOutputStream linea;
    char c = 0;
    while (proceso.readProcessOutput (&c, 1) == 1)
    {
        if (c != '\n') { linea.writeByte (c); continue; }
        const auto v = juce::JSON::parse (linea.toUTF8());
        linea.reset();
        const auto tipo = v["tipo"].toString();
        const juce::ScopedLock l (cerrojo);
        entender (v);
        bien = bien || tipo == "resultado";
    }
    leido = true;
    vigia.join();

    if (threadShouldExit())
    {
        quitarCarpeta (carpeta);   // recién creada por empezar() para esta conversión
        return;
    }
    if (bien)
    {
        valor = 1.0;
        juce::MessageManager::callAsync ([w = juce::WeakReference<Conversion> (this), f = json]
                                         { if (w != nullptr && w->alTerminar) w->alTerminar (f); });
    }
    else if (quitarCarpeta (carpeta); error().isEmpty())
       #if JUCE_WINDOWS
        ponerError (u8 ("El motor se ha cerrado sin terminar. Detalles en %TEMP%\\AudioToMidi.log"));
       #else
        ponerError (u8 ("El motor se ha cerrado sin terminar. Detalles en $TMPDIR/AudioToMidi.log"));
       #endif
}

//==============================================================================
Procesador::Procesador()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo())),
      mensajero ({ [this] (const juce::String& n) { return live != nullptr ? live->createTrack (n.toStdString()) : 0; },
                   [this] (const juce::String& n, const Live::Envio& e) { return live != nullptr ? live->createClip (n.toStdString(), e.pulsos, e.notas) : 0; },
                   [this] { return live != nullptr ? live->info().answer : masterlink::Answer(); },
                   [this] (int tonica, int mascara) { return live != nullptr ? live->setKey (tonica, mascara) : 0; } })
{
    escucha.igualar (true);
    conversion.alTerminar = [this] (juce::File f)
    {
        // Si el proyecto había perdido la conversión de este mismo audio, vuelve con sus correcciones; Deshacer las quita.
        const auto antes = audioResultado == ultimoAudio && perdida.getProperty ("modo", "auto").toString() == modo ? perdida : juce::ValueTree();
        const bool corregida = faltaCorregida();
        tempoUsado = tempoLanzado; audioResultado = ultimoAudio;
        if (origenLanzado) origenLanzado->escribir (f.getParentDirectory());
        if (cargarResultado (f) && corregida)
        {
            const auto de = ajustes(); const int n = notas.apuntados();
            const auto fuera = antes.isValid() ? recuperarCambios (antes) : std::nullopt;
            if (fuera) anotar ("correcciones del proyecto", de, n);
            if (! fuera) conversion.avisar (u8 ("Las correcciones del proyecto eran de otra conversión y aquí no encajan"));
            else if (fuera->size() == 1) conversion.avisar ("Vuelven las correcciones, menos las de " + (*fuera)[0].substring (0, 24) + ": ha salido distinta");
            else if (fuera->size() > 1) conversion.avisar ("Vuelven las correcciones, menos las de " + juce::String (fuera->size()) + " pistas que no encajan");
        }
        ponerRegion (antes);
        apuntar(); guardado();
        porGuardar();
    };
}

Procesador::~Procesador()
{
    conversion.cancelar();
}

bool Procesador::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto s = b.getMainOutputChannelSet();
    return (s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == s;
}

void Procesador::prepareToPlay (double sr, int bloque)
{
    temporal.setSize (3, juce::jmax (1, bloque));
    gOrig.reset (sr, 0.01); gMidi.reset (sr, 0.01);
    escucha.preparar (sr, bloque);
}

void Procesador::releaseResources() { escucha.soltar(); }

void Procesador::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        audio.clear (c, 0, audio.getNumSamples());

    double bpm = 0.0, pulso = -1.0;
    if (auto* p = getPlayHead())
        if (const auto pos = p->getPosition())
        {
            bpm = pos->getBpm().orFallback (0.0);
            pulso = pos->getPpqPosition().orFallback (-1.0);
        }
    bpmProyecto = bpm; pulsoProyecto = pulso;

    // El audio de la pista pasa intacto; la escucha se suma encima solo mientras suena.
    const float m = mezcla.load();             // las dos partes suman 1: juntas nunca pasan de 0 dB
    const auto g = escucha.ganancias();
    gOrig.setTargetValue ((1.0f - m) * g.original); gMidi.setTargetValue (m * g.midi);
    const int canales = getTotalNumOutputChannels();
    for (int i = 0; i < audio.getNumSamples();)
    {
        const int n = juce::jmin (audio.getNumSamples() - i, temporal.getNumSamples());
        if (n <= 0)
            break;
        if (! escucha.bloque (temporal, n))
        {
            // Callada, los mandos no necesitan rampa: al empezar ya están en su sitio.
            gOrig.setCurrentAndTargetValue (gOrig.getTargetValue()); gMidi.setCurrentAndTargetValue (gMidi.getTargetValue());
            escucha.sumarPrueba (audio, i, n);
            i += n;
            continue;
        }
        auto *l = temporal.getWritePointer (0), *r = temporal.getWritePointer (1);
        const auto* s = temporal.getReadPointer (2);
        for (int k = 0; k < n; ++k)
        {
            const float o = gOrig.getNextValue(), x = gMidi.getNextValue() * s[k];
            l[k] = o * l[k] + x; r[k] = o * r[k] + x;
        }
        for (int c = 0; c < 2; ++c) nivel[c].store (juce::jmax (nivel[c].load (std::memory_order_relaxed), temporal.getMagnitude (c, 0, n)), std::memory_order_relaxed);
        for (int c = 0; c < juce::jmin (2, canales); ++c)
        {
            if (canales == 1) { audio.addFrom (0, i, temporal, 0, 0, n, 0.5f); audio.addFrom (0, i, temporal, 1, 0, n, 0.5f); }
            else audio.addFrom (c, i, temporal, c, 0, n);
        }
        escucha.sumarPrueba (audio, i, n);
        i += n;
    }
}

void Procesador::convertir (const juce::File& f, std::optional<Live::Origen> de)
{
    escucha.parar();
    // Repetir la conversión de un clip sigue siendo la de ese clip.
    origenLanzado = de ? de : f == audioResultado ? origenLive : f == ultimoAudio ? origenLanzado : std::nullopt;
    ultimoAudio = f;
    tempoLanzado = tempoManual;
    conversion.empezar (f, modo, origenLanzado && origenLanzado->bpm > 0 ? origenLanzado->bpm : bpmProyecto.load(), tempoManual, bend);
}

void Procesador::conectarLive() { if (live == nullptr) live = masterlink::Receiver::shared(); }
masterlink::Clip Procesador::clipLive() const { return live != nullptr ? live->info().clip : masterlink::Clip(); }
Live::Estado Procesador::estadoLive() const { return Live::estado (live != nullptr && live->alive(), clipLive()); }

void Procesador::enviarALive (bool cuantizado, int pista)
{
    mensajero.enviar (audioResultado.getFileNameWithoutExtension(), Live::envios (midi (cuantizado, pista), transporte()), seccionLive());
}

Escala Procesador::escalaLive() const
{
    if (! hayLive()) return {};
    const auto k = live->key();
    if (! k.received || ! k.scaleMode || ! juce::isPositiveAndBelow (k.root, 12)) return {};
    return { k.root, k.mask & 0xfff, juce::String::fromUTF8 (live->info().scaleName.c_str()) };
}

const Tonalidad& Procesador::tonalidad() const
{
    const auto r = notas.actual();
    if (r != suyaDe || suyaCon != transporte())
    {
        suyaDe = r; suyaCon = transporte();
        suya = r != nullptr ? Tonalidad::calcular (*r, suyaCon) : Tonalidad();
    }
    return suya;
}

void Procesador::tonalidadALive() { if (const auto& t = tonalidad().escala; t.hay()) mensajero.tonalidad (t.tonica, t.mascara, t.nombre()); }

juce::String Procesador::cancionLive() const { return hayLive() ? juce::String::fromUTF8 (live->info().songName.c_str()).trim() : juce::String(); }

juce::String Procesador::seccionLive() const
{
    if (! hayLive()) return {};
    const auto i = live->info();
    if (i.scene >= 0) return juce::String::fromUTF8 (i.sceneName.c_str()).trim();
    const double aqui = pulsoProyecto.load();
    const masterlink::Section* s = nullptr;
    for (const auto& l : i.locators) if (l.beat <= aqui + 1.0e-3 && (s == nullptr || l.beat >= s->beat)) s = &l;
    return s != nullptr ? juce::String::fromUTF8 (s->name.c_str()).trim() : juce::String();
}

bool Procesador::cargarResultado (const juce::File& f)
{
    auto r = Resultado::leer (f);
    if (r == nullptr) return false;
    guardado();                                              // lo que faltara de la anterior
    // Lo hecho con las notas, las pistas o la región de la anterior ya no se puede deshacer; el tempo o la mezcla, sí.
    for (auto* l : { &hechos, &deshechos })
    {
        for (auto& h : *l) { h.notas = false; h.despues.oidas = h.antes.oidas; h.despues.region = h.antes.region; h.despues.ver = h.antes.ver; }
        std::erase_if (*l, [] (const Hecho& h) { return h.antes == h.despues; });
    }
    ++cambios;
    oidas = {}; ver = 0; mirada = {};
    escucha.abrir (r->escucha);
    picos.abrir (r->escucha);
    ondas.clear();
    jsonActual = f;
    origenLive = Live::Origen::leer (f.getParentDirectory());
    notas.nuevo (std::move (r));
    publicar();
    const juce::SpinLock::ScopedLockType l (cerrojoEstado);
    perdida = {};
    return true;
}

bool Procesador::ponerCambios (const juce::ValueTree& t, bool conPaso)
{
    const auto* c = t["correcciones"].getBinaryData();
    oidas = { numeros (t["solas"]), numeros (t["mudas"]) };
    const bool bien = notas.cargar (c != nullptr ? *c : juce::MemoryBlock(), t.getChildWithName ("PISTAS"), conPaso);
    if (! bien) oidas = {};
    publicar();
    return bien;
}

std::optional<juce::StringArray> Procesador::recuperarCambios (const juce::ValueTree& t)
{
    // Sin huellas, o si son las mismas, es lo de siempre: todo o nada.
    const auto huellas = t["huellas"].toString();
    if ((huellas.isEmpty() || huellas == Edicion::huellas (*detectado())) && ponerCambios (t, true)) return juce::StringArray();
    const auto* c = t["correcciones"].getBinaryData();
    const auto e = notas.cargarLoQueEncaje (c != nullptr ? *c : juce::MemoryBlock(), t.getChildWithName ("PISTAS"), huellas);
    if (! e) return {};
    const auto ahora = [&] (const char* k) { std::set<int> s; for (int i : numeros (t[k])) if (const auto x = e->pistas.find (i); x != e->pistas.end()) s.insert (x->second); return s; };
    oidas = { ahora ("solas"), ahora ("mudas") };
    publicar();
    return e->fuera;
}

juce::File Procesador::falta() const
{
    if (detectado() != nullptr || ! perdida.isValid()) return {};
    const auto s = perdida["resultado"].toString();
    return juce::File::isAbsolutePath (s) ? juce::File (s).getParentDirectory() : Sesiones::laDeAqui (s).getParentDirectory();
}

bool Procesador::abrir (const Sesion& s)
{
    escucha.parar();
    if (! cargarResultado (s.resultado())) return false;
    olvidarTodo();
    conversion.olvidar();
    ultimoAudio = audioResultado = s.audio;
    modo = s.modo;
    tempoManual = tempoValido (s.tempo); tempoUsado = s.tempoUsado;
    bend = s.bend == 12 || s.bend == 24 || s.bend == 48 ? s.bend : 2;
    cuant = { std::find (std::begin (Exportador::divisiones), std::end (Exportador::divisiones), s.division) != std::end (Exportador::divisiones) ? s.division : 0, juce::jlimit (0.0, 1.0, s.fuerza) };
    const auto t = Sesion::correcciones (s.carpeta);
    const auto* c = t["correcciones"].getBinaryData();
    if (t.isValid()) notas.cargar (c != nullptr ? *c : juce::MemoryBlock(), t.getChildWithName ("PISTAS"));
    publicar();
    porGuardar();
    return true;
}

bool Procesador::aSalvo()
{
    if (detectado() == nullptr || ! notas.hayCambios()) return true;
    guardado();
    // Las de un proyecto del DAW pueden ser otras que las de la carpeta: esas no se pisan sin avisar.
    const auto hay = Sesion::correcciones (carpetaActual());
    if (hay.isEquivalentTo (Sesion::correcciones (*detectado(), *resultado()))) return true;
    if (hay.getNumProperties() + hay.getNumChildren() > 0) return false;
    apuntar();
    return guardado() && carpetaActual().getChildFile ("correcciones.dat").existsAsFile();
}

void Procesador::apuntar()
{
    // Solo junto a las conversiones de WAVIDI: si el proyecto apunta a otro sitio, ahí no se escribe.
    if (detectado() == nullptr || carpetaActual().getParentDirectory() != Sesiones::carpeta()) return;
    Autoguardado::Nota n;
    n.sesion.carpeta = carpetaActual();
    n.sesion.audio = audioResultado; n.sesion.modo = modo;
    n.sesion.tempo = tempoManual; n.sesion.tempoUsado = tempoUsado; n.sesion.bend = bend; n.sesion.division = cuant.division; n.sesion.fuerza = cuant.fuerza;
    n.detectado = notas.detectado(); n.actual = notas.actual(); n.cambiadas = notas.cuantas();
    autoguardado.apuntar (std::move (n));
}

int Procesador::leerOndas()
{
    if (detectado() == nullptr || ! picos.completo()) return 0;
    int listas = 0;
    for (const auto& [k, s] : detectado()->separadas)
    {
        auto& p = ondas[k];
        if (p == nullptr) { p = std::make_unique<Picos>(); p->abrir (s.archivo); p->empezar(); break; }
        if (p->leyendo()) break;
        listas += p->completo();
    }
    return listas;
}

void Procesador::publicar()
{
    auto d = notas.detectado(), c = notas.actual();
    // Una pista que se quita o que deja de existir no puede seguir sola ni muda. En un proyecto dañado puede venir cualquier número.
    auto fuera = [&] (int i) { return c == nullptr || ! juce::isPositiveAndBelow (i, (int) c->pistas.size()) || c->pistas[(size_t) i].quitada; };
    std::erase_if (oidas.solas, fuera); std::erase_if (oidas.mudas, fuera);
    escucha.poner (d, c, oidas);
    const juce::SpinLock::ScopedLockType l (cerrojoEstado);
    std::swap (guardables[0], d); std::swap (guardables[1], c);   // los anteriores se borran ya sin el cerrojo
    oidasGuardadas = oidas;
}

//==============================================================================
Ajustes Procesador::ajustes() const
{
    Ajustes a;
    a.modo = modo; a.tempo = tempoManual; a.bend = bend; a.cuant = cuant;
    a.mezcla = mezcla.load(); a.igualar = escucha.igualando(); a.probar = probarNotas;
    a.seguir = seguir; a.ver = ver; a.cortas = cortas; a.flojas = flojas;
    a.oidas = oidas; a.region = escucha.region();
    return a;
}

void Procesador::poner (const Ajustes& de, const Ajustes& a)
{
    if (de.modo != a.modo) modo = a.modo;
    if (de.tempo != a.tempo) tempoManual = a.tempo;
    if (de.bend != a.bend) bend = a.bend;
    if (! (de.cuant == a.cuant)) cuant = a.cuant;
    if (de.mezcla != a.mezcla) mezcla = a.mezcla;
    if (de.igualar != a.igualar) escucha.igualar (a.igualar);
    if (de.probar != a.probar) probarNotas = a.probar;
    if (de.seguir != a.seguir) seguir = a.seguir;
    if (de.ver != a.ver) ver = a.ver;
    if (de.cortas != a.cortas) cortas = a.cortas;
    if (de.flojas != a.flojas) flojas = a.flojas;
    if (! (de.oidas == a.oidas)) oidas = a.oidas;
    if (de.region != a.region) escucha.marcar (a.region);
}

void Procesador::ponerRegion (const juce::ValueTree& t)
{
    const double a = t.getProperty ("regionDesde", 0.0), b = t.getProperty ("regionHasta", 0.0);
    if (std::isfinite (a) && std::isfinite (b) && b > a) escucha.marcar ({ a, b });
}

namespace
{
/** Lo que se guarda también junto a la conversión, para abrirla desde Recientes como se dejó. */
bool vaConElla (const Ajustes& a, const Ajustes& b) { return a.tempo != b.tempo || a.bend != b.bend || ! (a.cuant == b.cuant); }
}

bool Procesador::hacer (const juce::String& que, const std::function<void()>& cambio, int gesto)
{
    const auto antes = ajustes();
    const int n = notas.apuntados();
    const auto quienes = notas.actual();
    cambio();
    if (notas.actual() != quienes || ! (oidas == antes.oidas)) publicar();
    const int paso = cambios;
    if (! anotar (que, antes, n, gesto)) return false;
    if (notas.apuntados() != n || vaConElla (antes, ajustes())) apuntar();
    if (paso != cambios) porGuardar(); else porAvisar = true;   // de un arrastre se avisa al empezar y al soltar, no en cada punto del recorrido
    return true;
}

bool Procesador::anotar (const juce::String& que, const Ajustes& antes, int apuntados, int gesto)
{
    Hecho h { que, notas.apuntados() != apuntados, antes, ajustes(), gesto };
    if (! h.notas && h.antes == h.despues) return false;
    if (gesto != 0 && ! h.notas && deshechos.empty() && ! hechos.empty() && hechos.back().gesto == gesto)
    {
        auto& ultimo = hechos.back();
        ultimo.despues = std::move (h.despues);
        if (ultimo.antes == ultimo.despues) { hechos.pop_back(); ++cambios; }   // ha vuelto a donde estaba
        return true;
    }
    hechos.push_back (std::move (h));
    if (hechos.size() > 500) hechos.erase (hechos.begin());  // los mismos que guarda Edicion
    deshechos.clear();
    notas.olvidarRehacer();
    ++cambios;
    return true;
}

bool Procesador::mover (std::vector<Hecho>& de, std::vector<Hecho>& a, bool atras)
{
    if (de.empty()) return false;
    auto h = std::move (de.back());
    de.pop_back();
    if (h.notas) { if (atras) notas.deshacer(); else notas.rehacer(); }
    poner (atras ? h.despues : h.antes, atras ? h.antes : h.despues);
    if (h.notas || ! (h.antes.oidas == h.despues.oidas)) publicar();
    if (h.notas || vaConElla (h.antes, h.despues)) apuntar();
    porGuardar();
    h.gesto = 0;                                             // si se sigue arrastrando, es otro paso
    a.push_back (std::move (h));
    ++cambios;
    return true;
}

bool Procesador::editar (const Paso& s) { return hacer (s.pistas.empty() ? "notas" : "pistas", [&] { notas.aplicar (s); }); }
bool Procesador::restaurarTodo() { return hacer ("notas y pistas", [this] { notas.restaurarTodo(); }); }
void Procesador::cuantizarCon (const Exportador::Cuantizacion& c, int gesto) { hacer (c.division != cuant.division ? "rejilla" : "ajuste a la rejilla", [&] { cuant = c; }, gesto); }

const Rejilla& Procesador::rejilla() const
{
    const auto& d = notas.detectado();
    if (tempoManual <= 0 || ! d->conRitmo) return d->rejilla;
    if (aManoDe != d || aManoBpm != tempoManual)
    {
        aMano = Exportador::conTempo (d->ritmo, tempoManual, d->duracion);
        aManoDe = d; aManoBpm = tempoManual;
    }
    return aMano;
}

juce::MidiFile Procesador::midi (bool cuantizado, int pista) const
{
    const auto& actual = notas.actual();
    if (actual == nullptr || (cuantizado && ! puedeCuantizar()) || pista >= (int) actual->pistas.size()) return {};
    if (! cuantizado || rejilla().completa()) return Exportador::midi (*actual, rejilla(), { cuantizado, pista, bpmFiel(), bend, cuant });
    // Resultado de una versión que no guardaba los pulsos: vale el cuantizado que escribió el motor.
    juce::FileInputStream e (actual->cuantizado);
    juce::MidiFile todo;
    if (! e.openedOk() || ! todo.readFrom (e, false)) return {};
    if (pista < 0) return todo;
    int cual = 0;
    for (int i = 0; i < pista; ++i) cual += ! actual->pistas[(size_t) i].notas.empty();
    return Exportador::separar (todo, cual);
}

juce::File Procesador::archivoMidi (bool cuantizado, int pista)
{
    const auto& actual = notas.actual();
    if (actual == nullptr || (cuantizado && ! puedeCuantizar()) || pista >= (int) actual->pistas.size()) return {};
    if (cuantizado && pista < 0 && ! rejilla().completa()) return actual->cuantizado;
    const auto f = midi (cuantizado, pista);
    if (f.getNumTracks() == 0) return {};
    juce::MemoryOutputStream datos;
    if (! f.writeTo (datos, 1)) return {};
    // El DAW usa el nombre del archivo para el clip. Nunca se cambia uno que ya se haya llevado: podría seguir leyéndolo.
    // «Canción - Sección - audio - pista - fiel»: el mismo orden que usa BeatShuffler. Lo que no se sabe no se pone.
    auto limpio = [] (const juce::String& t, int largo) { return juce::File::createLegalFileName (t).substring (0, largo).trim(); };
    const auto cancion = limpio (cancionLive(), 30), seccion = limpio (seccionLive(), 24);
    const auto nombre = limpio (audioResultado.getFileNameWithoutExtension(), cancion.isEmpty() ? 60 : 40);
    const auto base = (cancion.isEmpty() || cancion.equalsIgnoreCase (nombre) ? juce::String() : cancion + " - ") + (seccion.isEmpty() ? juce::String() : seccion + " - ")
                      + (nombre.isEmpty() ? juce::String ("WAVIDI") : nombre)
                      + (pista >= 0 ? " - " + juce::File::createLegalFileName (actual->pistas[(size_t) pista].nombre) : juce::String())
                      + (cuantizado ? " - cuantizado" : " - fiel");
    for (const auto& dir : { jsonActual.getSiblingFile ("llevados"), juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("WAVIDI") })
        for (int n = 1; n < 1000; ++n)
        {
            const auto destino = dir.getChildFile (base + (n > 1 ? " (" + juce::String (n) + ")" : juce::String()) + ".mid");
            if (destino.existsAsFile())
            {
                juce::MemoryBlock ya;
                if (destino.loadFileAsData (ya) && ya == datos.getMemoryBlock()) return destino;
                continue;
            }
            if (dir.createDirectory().wasOk() && destino.replaceWithData (datos.getData(), datos.getDataSize())) return destino;
            break;   // no se puede escribir aquí
        }
    return {};
}

void Procesador::oir (const Oidas& o)
{
    if (detectado() != nullptr) hacer ("pistas que suenan", [&] { oidas = o; });
}

void Procesador::getStateInformation (juce::MemoryBlock& destino)
{
    juce::ValueTree t ("AudioToMidi");   // nombre anterior del plugin: se conserva para que los proyectos se abran en las dos versiones
    t.setProperty ("modo", modo, nullptr);
    t.setProperty ("audio", ultimoAudio.getFullPathName(), nullptr);
    t.setProperty ("resultado", jsonActual.getFullPathName(), nullptr);
    t.setProperty ("mezcla", mezcla.load(), nullptr);
    t.setProperty ("igualar", escucha.igualando(), nullptr);
    t.setProperty ("probar", probarNotas, nullptr);
    t.setProperty ("seguir", seguir, nullptr);
    t.setProperty ("verComo", ver, nullptr);
    t.setProperty ("cortas", cortas, nullptr);
    t.setProperty ("flojas", flojas, nullptr);
    t.setProperty ("tempo", tempoManual, nullptr);
    t.setProperty ("bend", bend, nullptr);
    t.setProperty ("tempoUsado", tempoUsado, nullptr);
    t.setProperty ("audioResultado", audioResultado.getFullPathName(), nullptr);
    t.setProperty ("ancho", anchoVentana, nullptr);
    if (const auto& v = mirada; v.vista >= 0)
    {
        t.setProperty ("vista", v.vista, nullptr); t.setProperty ("vistaPista", v.pista, nullptr);
        t.setProperty ("vistaDesde", v.inicio, nullptr); t.setProperty ("vistaTramo", v.visible, nullptr);
        t.setProperty ("vistaFilas", v.filas, nullptr); t.setProperty ("vistaArriba", v.arriba, nullptr);
        t.setProperty ("ondaGrande", v.ondaGrande, nullptr); t.setProperty ("ondaAltura", v.ondaAltura, nullptr);
    }
    if (const auto r = escucha.region(); ! r.isEmpty()) { t.setProperty ("regionDesde", r.getStart(), nullptr); t.setProperty ("regionHasta", r.getEnd(), nullptr); }
    t.setProperty ("division", cuant.division, nullptr);
    t.setProperty ("fuerzaRejilla", cuant.fuerza, nullptr);
    std::shared_ptr<const Resultado> d, c;
    juce::ValueTree p;
    { const juce::SpinLock::ScopedLockType l (cerrojoEstado); d = guardables[0]; c = guardables[1]; p = perdida; }
    if (d == nullptr && p.isValid())
    {
        for (const char* k : { "resultado", "audioResultado", "tempoUsado", "regionDesde", "regionHasta", "solas", "mudas", "verComo", "correcciones", "huellas" }) if (p.hasProperty (k)) t.setProperty (k, p[k], nullptr);
        if (const auto x = p.getChildWithName ("PISTAS"); x.isValid()) t.appendChild (x.createCopy(), nullptr);
    }
    if (const auto o = [this] { const juce::SpinLock::ScopedLockType l (cerrojoEstado); return oidasGuardadas; }(); ! (o == Oidas {})) { t.setProperty ("solas", texto (o.solas), nullptr); t.setProperty ("mudas", texto (o.mudas), nullptr); }
    if (d != nullptr && d != c)
    {
        t.setProperty ("huellas", Edicion::huellas (*d), nullptr);   // las versiones anteriores no lo miran
        if (const auto b = Edicion::guardar (*d, *c); ! b.isEmpty()) t.setProperty ("correcciones", b, nullptr);
        if (const auto x = Edicion::guardarPistas (*d, *c); x.isValid()) t.appendChild (x, nullptr);   // las versiones anteriores no lo miran
    }
    juce::MemoryOutputStream s (destino, false);
    t.writeToStream (s);
}

void Procesador::setStateInformation (const void* datos, int n)
{
    const auto t = juce::ValueTree::readFromData (datos, (size_t) juce::jmax (0, n));
    if (! t.hasType ("AudioToMidi"))
        return;
    auto aplicar = [this, t]
    {
        auto archivo = [&t] (const char* k) { const auto s = t[k].toString(); return juce::File::isAbsolutePath (s) ? juce::File (s) : juce::File(); };
        auto numero = [&t] (const char* k, double deFabrica, double bajo, double alto) { const double v = t.getProperty (k, deFabrica); return std::isfinite (v) ? juce::jlimit (bajo, alto, v) : deFabrica; };
        const auto antes = ajustes(); const int pasos = notas.apuntados();
        modo = t.getProperty ("modo", "auto").toString();
        const float cuanto = t.getProperty ("mezcla", 0.5f);
        mezcla = std::isfinite (cuanto) ? juce::jlimit (0.0f, 1.0f, cuanto) : 0.5f;   // un número roto aquí sería ruido en el DAW
        escucha.igualar (t.getProperty ("igualar", false));   // un proyecto de antes suena como sonaba
        probarNotas = t.getProperty ("probar", true);
        seguir = t.getProperty ("seguir", true);
        cortas = numero ("cortas", 60.0, 0.0, 500.0); flojas = numero ("flojas", 30.0, 0.0, 127.0);
        tempoManual = tempoValido (t.getProperty ("tempo", 0.0));
        bend = t.getProperty ("bend", 2);
        if (bend != 12 && bend != 24 && bend != 48) bend = 2;
        tempoUsado = t.getProperty ("tempoUsado", tempoManual);
        if (const int w = t.getProperty ("ancho", 0); w >= 600 && w <= 3600) anchoVentana = w;
        ultimoAudio = archivo ("audio");
        audioResultado = t.hasProperty ("audioResultado") ? archivo ("audioResultado") : ultimoAudio;
        const int division = t.getProperty ("division", 0);
        cuant.division = std::find (std::begin (Exportador::divisiones), std::end (Exportador::divisiones), division) != std::end (Exportador::divisiones) ? division : 0;
        const double fuerza = t.getProperty ("fuerzaRejilla", 1.0);
        cuant.fuerza = std::isfinite (fuerza) ? juce::jlimit (0.0, 1.0, fuerza) : 1.0;
        auto f = archivo ("resultado");
        if (! f.existsAsFile()) f = Sesiones::laDeAqui (t["resultado"].toString());
        // Sin ella no hay nada que enseñar, pero lo que traía el proyecto no se puede perder: al guardar se vuelve a escribir.
        auto apartar = [&] { const juce::SpinLock::ScopedLockType l (cerrojoEstado); perdida = detectado() == nullptr && t["resultado"].toString().isNotEmpty() ? t : juce::ValueTree(); };
        if (f.existsAsFile())
        {
            // Si el DAW devuelve un estado anterior de lo mismo (su propio deshacer), solo cambian las correcciones, y aquí también se puede deshacer.
            const bool mismo = f == jsonActual && detectado() != nullptr;
            if (! mismo && ! cargarResultado (f)) { apartar(); olvidarTodo(); ++cargas; return; }   // no se entiende: sus correcciones no son de lo que haya ahora
            ponerCambios (t, mismo);
            ver = juce::jlimit (0, 2, (int) t.getProperty ("verComo", 0));
            if (mismo && ! t.hasProperty ("regionHasta")) escucha.marcar ({});
            ponerRegion (t);
            if (mismo) { anotar (u8 ("lo que ha puesto el DAW"), antes, pasos); ++cargas; return; }
        }
        else apartar();
        olvidarTodo();
        mirada = { juce::jlimit (-1, 2, (int) t.getProperty ("vista", -1)), (int) t.getProperty ("vistaPista", -1), numero ("vistaDesde", 0.0, 0.0, 1.0e6), numero ("vistaTramo", 0.0, 0.0, 1.0e6),
                   (float) numero ("vistaFilas", 0.0, 0.0, 128.0), (float) numero ("vistaArriba", 0.0, 0.0, 128.0), (bool) t["ondaGrande"], (float) numero ("ondaAltura", 0.0, 0.0, 64.0) };
        ++cargas;
    };
    // Algunos hosts restauran el estado fuera del hilo de mensajes.
    if (juce::MessageManager::existsAndIsCurrentThread())
        aplicar();
    else
        juce::MessageManager::callAsync ([w = juce::WeakReference<Conversion> (&conversion), aplicar] { if (w != nullptr) aplicar(); });
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
