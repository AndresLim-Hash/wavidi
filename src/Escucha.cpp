#include "Escucha.h"
#include "Picos.h"

//==============================================================================
juce::int64 Bucle::estrenar (juce::int64 r, juce::int64 a, juce::int64 b)
{
    const auto e = (epoca.load() + 1) % epocas;
    auto& q = regiones[(size_t) (e % guardadas)];
    q.a = a; q.b = b;
    epoca = e;
    return (e << bits) + r;
}

juce::int64 Bucle::real (juce::int64 v) const
{
    const auto& q = regionDe (v);
    const auto a = q.a.load(), b = q.b.load(), p = v & ((juce::int64 (1) << bits) - 1);
    return b > a && p >= b ? a + (p - a) % (b - a) : p;
}

juce::int64 Bucle::getTotalLength() const
{
    const auto e = epoca.load();
    const auto& q = regiones[(size_t) (e % guardadas)];
    return (e << bits) + (q.b.load() > q.a.load() ? (juce::int64 (1) << bits) - 1 : largo());
}

void Bucle::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    auto v = siguiente.load();
    const auto& q = regionDe (v);
    const bool repite = q.b.load() > q.a.load();
    for (int hecho = 0; hecho < info.numSamples;)
    {
        const auto r = real (v);
        const auto hasta = repite && r < q.b.load() ? juce::jmin (q.b.load(), largo()) : largo();
        const int n = (int) juce::jlimit ((juce::int64) 0, (juce::int64) (info.numSamples - hecho), hasta - r);
        if (n == 0) { info.buffer->clear (info.startSample + hecho, info.numSamples - hecho); v += info.numSamples - hecho; break; }
        lector->read (info.buffer, info.startSample + hecho, n, r, true, true);
        componer (*info.buffer, info.startSample + hecho, n, r);
        hecho += n; v += n;
    }
    siguiente = v;
}

void Bucle::sustituir (std::shared_ptr<const Sonidos> nuevos, std::shared_ptr<const Sintesis> escrito)
{
    const juce::SpinLock::ScopedLockType l (cerrojo);
    std::swap (sonidos, nuevos);
    if (escrito != nullptr) std::swap (delArchivo, escrito);
}

void Bucle::componer (juce::AudioBuffer<float>& b, int donde, int n, juce::int64 real)
{
    std::shared_ptr<const Sonidos> q;
    std::shared_ptr<const Sintesis> original;
    {
        const juce::SpinLock::ScopedLockType l (cerrojo);
        q = sonidos; original = delArchivo;
    }
    if (q == nullptr || b.getNumChannels() < 3) return;
    if (! q->fuentes.empty())
    {
        if (! q->restar) for (int c = 0; c < 2; ++c) b.clear (c, donde, n);
        if (aparte.getNumSamples() < n) aparte.setSize (2, n);
        for (const auto& f : q->fuentes)
        {
            const int hay = (int) juce::jlimit ((juce::int64) 0, (juce::int64) n, f.lector->lengthInSamples - real);
            if (hay == 0) continue;
            aparte.clear();
            f.lector->read (&aparte, 0, hay, real, true, true);
            for (int c = 0; c < 2; ++c) b.addFrom (c, donde, aparte, c, 0, hay, q->restar ? -f.ganancia : f.ganancia);
        }
    }
    const auto& s = q->midi;
    if (s == nullptr) return;
    if (volumen < 0.0f)
    {
        // El motor baja el conjunto si se pasa de nivel. Se mide cuánto, comparando lo escrito con lo mismo sin bajar.
        volumen = 1.0f;
        constexpr int trozo = 2048;
        juce::AudioBuffer<float> escrito (3, trozo), limpio (1, trozo);
        double x = 0, y = 0;
        if (original != nullptr)
            for (const auto p : original->muestreo (32))
            {
                if (p + trozo > largo()) continue;
                lector->read (&escrito, 0, trozo, p, true, true);
                limpio.clear();
                original->sumar (limpio.getWritePointer (0), p, trozo);
                for (int i = 0; i < trozo; ++i) { x += juce::square ((double) escrito.getSample (2, i)); y += juce::square ((double) limpio.getSample (0, i)); }
            }
        if (x > 0 && y > 0) volumen = juce::jmin (1.0f, (float) std::sqrt (x / y));
    }
    b.clear (2, donde, n);
    auto* y = b.getWritePointer (2, donde);
    s->sumar (y, real, n);
    for (int i = 0; i < n; ++i) y[i] = juce::jlimit (-1.0f, 1.0f, y[i] * volumen);
}

//==============================================================================
void SinCortes::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    // Lo que va a sonar en este bloque: una época, o nada.
    auto ahora = suena.load() ? Bucle::epocaDe (bufer.getNextReadPosition()) : (juce::int64) -1;
    if (ahora >= 0 && ahora != epoca)
    {
        auto mas = info;
        mas.numSamples += delante;
        if (! bufer.waitForNextAudioBlockReady (mas, 0)) ahora = -1;   // aún no se ha leído
    }
    if (ahora >= 0)
    {
        bufer.getNextAudioBlock (info);
        if (Bucle::epocaDe (bufer.getNextReadPosition()) != ahora) ahora = -1;   // la ventana ha saltado en este instante: en el próximo
    }
    if (ahora < 0) info.clearActiveBufferRegion();
    const bool corte = ahora != epoca;
    epoca = ahora;
    for (int c = 0; c < juce::jmin (3, info.buffer->getNumChannels()); ++c)
    {
        if (corte) fundido[c].corte();
        fundido[c].pasar (info.buffer->getWritePointer (c, info.startSample), info.numSamples, baja);
    }
}

//==============================================================================
double Igualador::energia (const float* const* canales, int cuantos, int n, double sr)
{
    // Los dos filtros de la norma, para cualquier frecuencia: realce de agudos y corte de graves.
    juce::IIRCoefficients alto, bajo;
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 1681.974450955533 / sr), q = 0.7071752369554196, v = std::pow (10.0, 3.999843853973347 / 20.0), w = std::pow (v, 0.4996667741545416), a = 1.0 + k / q + k * k;
        alto = juce::IIRCoefficients ((v + w * k / q + k * k) / a, 2.0 * (k * k - v) / a, (v - w * k / q + k * k) / a, 1.0, 2.0 * (k * k - 1.0) / a, (1.0 - k / q + k * k) / a);
    }
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 38.13547087602444 / sr), q = 0.5003270373238773, a = 1.0 + k / q + k * k;
        bajo = juce::IIRCoefficients (1.0, -2.0, 1.0, 1.0, 2.0 * (k * k - 1.0) / a, (1.0 - k / q + k * k) / a);
    }
    double suma = 0.0;
    for (int c = 0; c < cuantos; ++c)
    {
        juce::IIRFilter f, g;
        f.setCoefficients (alto); g.setCoefficients (bajo);
        for (int i = 0; i < n; ++i) suma += juce::square ((double) g.processSingleSampleRaw (f.processSingleSampleRaw (canales[c][i])));
    }
    return suma / juce::jmax (1, n);
}

Igualador::Ganancias Igualador::calcular (const Receta& r, const std::function<bool()>& parar)
{
    auto l = abrirAudio (r.audio);
    if (l == nullptr || r.actual == nullptr || l->lengthInSamples <= 0) return {};
    const double sr = l->sampleRate;
    const auto total = l->lengthInSamples;
    Bucle b (std::move (l));
    b.sustituir (Escucha::preparar (*r.detectado, *r.actual, r.oidas, sr, [] (const juce::File& f) { return std::shared_ptr<juce::AudioFormatReader> (abrirAudio (f)); }),
                 std::make_shared<const Sintesis> (*r.detectado, sr));
    // Todo el audio, en trozos de 0,4 s. Cuentan aquellos en los que suenan los dos.
    const int trozo = (int) juce::jmin (total, (juce::int64) (0.4 * sr));
    juce::AudioBuffer<float> a (3, trozo);
    std::vector<std::pair<double, double>> e;
    float pico = 0.0f;
    b.setNextReadPosition (b.estrenar (0, 0, 0));
    for (juce::int64 va = 0; va + trozo <= total; va += trozo)
    {
        if (parar()) return {};
        b.getNextAudioBlock ({ &a, 0, trozo });
        // El MIDI sale por los dos altavoces, como el original.
        e.push_back ({ energia (a.getArrayOfReadPointers(), 2, trozo, sr), 2.0 * energia (a.getArrayOfReadPointers() + 2, 1, trozo, sr) });
        pico = juce::jmax (pico, a.getMagnitude (2, 0, trozo));
    }
    // Como en la norma, lo que queda 10 dB por debajo de la media no cuenta.
    double altos[2] {};
    for (int paso = 0; paso < 2; ++paso)
    {
        double s[2] {};
        int n = 0;
        for (const auto& [o, m] : e) if (o > 1.0e-7 && m > 1.0e-7 && o > 0.1 * altos[0] && m > 0.1 * altos[1]) { s[0] += o; s[1] += m; ++n; }
        if (n == 0) return {};
        altos[0] = s[0] / n; altos[1] = s[1] / n;
    }
    const double falta = std::sqrt (altos[0] / altos[1]);      // lo que habría que subir el MIDI
    const double sube = falta > 1.0 ? juce::jmin (falta, juce::jmax (1.0, 0.95 / (double) juce::jmax (0.01f, pico))) : falta;
    return { (float) juce::jlimit (0.02, 1.0, sube / falta), (float) juce::jlimit (0.02, 50.0, sube) };
}

void Igualador::medir (const Receta& r)
{
    {
        const juce::ScopedLock l (cerrojo);
        ++turno;                                               // lo que se estuviera midiendo ya no vale
        for (const auto& [q, g] : medidas)
            if (q.audio == r.audio && q.actual == r.actual && q.oidas == r.oidas) { original = g.original; midi = g.midi; pendiente = {}; pendientes = 0; return; }
        pendiente = r;
        pendientes = 1;
    }
    if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
    notify();
}

void Igualador::olvidar()
{
    const juce::ScopedLock l (cerrojo);
    ++turno;
    pendiente = {}; medidas.clear();
    pendientes = 0;
    original = midi = 1.0f;
}

void Igualador::run()
{
    while (! threadShouldExit())
    {
        Receta r;
        int mio;
        { const juce::ScopedLock l (cerrojo); r = pendiente; mio = turno; }
        if (r.actual == nullptr) { wait (-1); continue; }
        const auto g = calcular (r, [&] { return turno.load() != mio || threadShouldExit(); });
        const juce::ScopedLock l (cerrojo);
        if (turno.load() != mio) continue;
        original = g.original; midi = g.midi;
        medidas.emplace_back (std::move (r), g);
        if (medidas.size() > 8) medidas.erase (medidas.begin());
        pendiente = {}; pendientes = 0;
    }
}

//==============================================================================
juce::StringArray Escucha::separadas (const Resultado& r, const Oidas& o, bool& restar)
{
    juce::StringArray suenan, callan;
    bool todas = true;
    restar = false;
    for (int i = 0; i < (int) r.pistas.size(); ++i)
    {
        const auto& p = r.pistas[(size_t) i];
        if (p.quitada) continue;
        const bool si = o.seOye (i);
        todas = todas && si;
        for (const auto& k : p.separadas) if (r.separadas.contains (k)) (si ? suenan : callan).addIfNotAlreadyThere (k);
    }
    if (todas) return {};
    if (! o.solas.empty()) return suenan;
    // Con pistas mudas, al original se le quita lo suyo. Si un sonido lo comparten dos pistas y una se oye, se queda.
    restar = true;
    for (const auto& k : suenan) callan.removeString (k);
    return callan;
}

std::shared_ptr<const Sonidos> Escucha::preparar (const Resultado& detectado, const Resultado& actual, const Oidas& o, double sr, const Lector& lector)
{
    bool todas = true;
    for (int i = 0; i < (int) actual.pistas.size(); ++i) todas = todas && (actual.pistas[(size_t) i].quitada || o.seOye (i));
    if (todas && &detectado == &actual) return {};
    auto s = std::make_shared<Sonidos>();
    for (const auto& k : separadas (actual, o, s->restar))
        if (const auto f = actual.separadas.find (k); f != actual.separadas.end())
            if (auto l = lector (f->second.archivo); l != nullptr && l->sampleRate == sr) s->fuentes.push_back ({ std::move (l), f->second.ganancia });
    s->midi = std::make_shared<const Sintesis> (actual, sr, [&] (int i) { return o.seOye (i); });
    return s;
}

void Escucha::poner (const std::shared_ptr<const Resultado>& detectado, const std::shared_ptr<const Resultado>& actual, const Oidas& o)
{
    if (! hay() || actual == nullptr || (detectado == original && actual == suenan && o == oidas)) return;
    const bool loEscrito = original == nullptr && detectado == actual && o == Oidas {};   // recién abierto: suena lo que hay en el archivo
    original = detectado; suenan = actual; oidas = o;
    if (igual) igualador.medir ({ archivo, original, suenan, oidas });
    if (loEscrito) return;
    const double sr = bucle->frecuencia();
    auto nuevos = preparar (*detectado, *actual, o, sr, [this] (const juce::File& f)
    {
        auto& l = lectores[f.getFullPathName()];
        if (l == nullptr) l = abrirAudio (f);
        return l;
    });
    const bool falta = nuevos != nullptr && ! medido;
    medido = medido || falta;
    bucle->sustituir (std::move (nuevos), falta ? std::make_shared<const Sintesis> (*detectado, sr) : nullptr);
    saltar (bucle->real (bufer->getNextReadPosition()));       // lo leído por adelantado es de lo de antes
}

void Escucha::igualar (bool si)
{
    if (si && ! igual && hay() && suenan != nullptr) igualador.medir ({ archivo, original, suenan, oidas });
    igual = si;
}

void Escucha::probar (const NotaVista& n, bool bateria)
{
    const double sr = srSalida.load();
    if (sr <= 0 || sonando()) return;
    Resultado r;
    PistaVista p;
    p.bateria = bateria;
    auto x = n;
    const double largo = juce::jlimit (0.12, 0.6, n.fin - n.inicio);
    x.inicio = 0.0; x.fin = largo; x.vel = juce::jmax (40, n.vel);
    x.curva.clear();
    for (const auto& q : n.curva) if (q.t >= n.inicio && q.t - n.inicio <= largo) x.curva.push_back ({ q.t - n.inicio, q.semitonos });
    p.notas.push_back (std::move (x));
    r.pistas.push_back (std::move (p));
    auto s = std::make_shared<const Sintesis> (r, sr);
    {
        const juce::SpinLock::ScopedLockType l (cerrojoPrueba);
        std::swap (prueba, s);                                 // la anterior se borra ya sin el cerrojo
        pruebaVa = 0;
        hayPrueba = true;
    }
}

void Escucha::sumarPrueba (juce::AudioBuffer<float>& b, int desde, int n)
{
    if (! hayPrueba && fundidoPrueba.ultimo == 0.0f) return;
    const juce::SpinLock::ScopedTryLockType l (cerrojoPrueba);
    constexpr int trozo = 256;
    float x[trozo];
    for (int hecho = 0; hecho < n;)
    {
        const int m = juce::jmin (trozo, n - hecho);
        std::fill (x, x + m, 0.0f);
        const bool viva = l.isLocked() && hayPrueba && prueba != nullptr;
        if (viva) prueba->sumar (x, pruebaVa, m);
        for (int i = 0; i < m; ++i) x[i] = juce::jlimit (-0.7f, 0.7f, x[i] * 1.6f);
        if (viva && pruebaVa == 0) fundidoPrueba.corte();      // si aún sonaba otra, se funden
        if (! viva && fundidoPrueba.queda == 0.0f) { if (fundidoPrueba.ultimo == 0.0f) return; fundidoPrueba.corte(); }
        fundidoPrueba.pasar (x, m, 0.989f);
        for (int c = 0; c < juce::jmin (2, b.getNumChannels()); ++c) b.addFrom (c, desde + hecho, x, m);
        hecho += m;
        if (viva) { pruebaVa += m; if (pruebaVa >= prueba->fin()) hayPrueba = false; }
    }
}

//==============================================================================
void Escucha::abrir (const juce::File& wav)
{
    tocando = false;
    transporte.setSource (nullptr);
    sinCortes.reset();
    bufer.reset();
    bucle.reset();
    lectores.clear();
    igualador.olvidar();
    marcada = {};
    original = suenan = nullptr;
    oidas = {};
    medido = false;
    archivo = wav;
    auto l = abrirAudio (wav);
    if (l == nullptr || l->lengthInSamples <= 0 || l->sampleRate <= 0) return;
    const double sr = l->sampleRate;
    bucle = std::make_unique<Bucle> (std::move (l));
    bufer = std::make_unique<juce::BufferingAudioSource> (bucle.get(), hilo, false, 32768, 3);
    sinCortes = std::make_unique<SinCortes> (*bufer, tocando);
    transporte.setSource (sinCortes.get(), 0, nullptr, sr, 3);
    saltar (0);
}

void Escucha::saltar (juce::int64 r)
{
    const double sr = bucle->frecuencia();
    const auto a = std::llround (marcada.getStart() * sr), b = std::llround (marcada.getEnd() * sr);
    bufer->setNextReadPosition (bucle->estrenar (r, a, b));    // el conversor de frecuencia no se vacía: es lo que evita el chasquido
}

void Escucha::tocar()
{
    if (! hay() || sonando()) return;
    const double p = posicion();
    if (! marcada.isEmpty()) { if (! marcada.contains (p)) saltar (std::llround (marcada.getStart() * bucle->frecuencia())); }
    else if (p >= duracion() - 0.02) saltar (0);
    transporte.start();
    tocando = true;
}

void Escucha::irA (double s)
{
    if (! hay()) return;
    s = juce::jlimit (0.0, duracion(), s);
    if (! marcada.contains (s)) marcada = {};
    saltar (std::llround (s * bucle->frecuencia()));
}

void Escucha::marcar (juce::Range<double> r)
{
    if (! hay()) return;
    r = r.getIntersectionWith ({ 0.0, duracion() });
    if (r.getLength() < minima) r = {};
    if (r == marcada) return;
    const double sr = bucle->frecuencia();
    auto p = bucle->real (bufer->getNextReadPosition());
    marcada = r;
    if (! r.isEmpty() && (p < std::llround (r.getStart() * sr) || p >= std::llround (r.getEnd() * sr))) p = std::llround (r.getStart() * sr);
    saltar (p);
}

double Escucha::posicion() const
{
    if (! hay()) return 0.0;
    auto v = bufer->getNextReadPosition();
    const double sr = bucle->frecuencia(), salida = srSalida.load();
    if (sonando() && salida > 0)
    {
        // El búfer ya ha entregado el bloque entero: lo que suena ahora es el punto del bloque al que ha llegado el reloj.
        const auto desde = (juce::int64) ((double) marca.load() * sr / salida);
        const double ms = juce::Time::getMillisecondCounterHiRes() - marcaMs.load();
        if (Bucle::epocaDe (desde) == Bucle::epocaDe (v) && desde <= v)
            v = juce::jmin (v, desde + (juce::int64) (juce::jlimit (0.0, 1000.0, ms) * 0.001 * sr));
    }
    return (double) juce::jmin (bucle->real (v), bucle->largo()) / sr;
}

void Escucha::preparar (double sr, int n)
{
    srSalida = sr;
    transporte.prepareToPlay (n, sr);
}

bool Escucha::bloque (juce::AudioBuffer<float>& b, int n)
{
    const bool toca = tocando;
    if (! toca && ! sonaba) return false;
    marca = transporte.getNextReadPosition();
    marcaMs = juce::Time::getMillisecondCounterHiRes();
    transporte.getNextAudioBlock ({ &b, 0, n });               // con «tocando» en falso, SinCortes ya lo ha bajado a cero
    sonaba = transporte.isPlaying() && (toca || b.getMagnitude (0, n) > 1.0e-5f);
    return true;
}
