#include "Picos.h"

std::unique_ptr<juce::AudioFormatReader> abrirAudio (const juce::File& f)
{
    auto e = f.existsAsFile() ? f.createInputStream() : nullptr;
    if (e == nullptr) return {};
    if (f.hasFileExtension ("flac")) return std::unique_ptr<juce::AudioFormatReader> (juce::FlacAudioFormat().createReaderFor (e.release(), true));
    return std::unique_ptr<juce::AudioFormatReader> (juce::WavAudioFormat().createReaderFor (e.release(), true));
}

void Picos::abrir (const juce::File& f)
{
    stopThread();
    archivo = f;
    empezado = false;
    datos.reset();
    lector = abrirAudio (f);
    cerca.setSize (0, 0);
    if (lector == nullptr || lector->lengthInSamples <= 0 || lector->sampleRate <= 0) { lector.reset(); return; }
    datos = std::make_shared<Datos>();
    datos->total = lector->lengthInSamples;
    datos->sr = lector->sampleRate;
}

void Picos::empezar()
{
    if (empezado || datos == nullptr) return;
    empezado = true;
    startThread();                                 // con prioridad baja y el PC cargado pasa segundos sin turno, y cerrar tiene que esperarlo
}

void Picos::run()
{
    const auto d = datos;
    const auto l = abrirAudio (archivo);
    if (l == nullptr) return;
    for (auto& canal : d->nivel)
    {
        juce::int64 b = base;
        for (auto& n : canal) { n.resize ((size_t) ((d->total + b - 1) / b)); b *= salto; }
    }
    constexpr int bloque = 65536;                  // múltiplo de base y de las primeras escalas
    juce::AudioBuffer<float> a (2, bloque);
    const bool dos = l->numChannels > 1;
    float maximo = 0.0f;
    bool iguales = true;
    for (juce::int64 p = 0; p < d->total; p += bloque)
    {
        if (threadShouldExit()) return;
        const int n = (int) juce::jmin ((juce::int64) bloque, d->total - p);
        if (! l->read (&a, 0, n, p, true, dos)) return;
        for (int c = 0; c < 2; ++c)
        {
            const float* x = a.getReadPointer (dos ? c : 0);
            auto& uno = d->nivel[c][0];
            for (int i = 0; i < n; i += base)
            {
                const int m = juce::jmin (base, n - i);
                float bajo = x[i], alto = x[i], suma = 0.0f;
                for (int k = i; k < i + m; ++k) { bajo = juce::jmin (bajo, x[k]); alto = juce::jmax (alto, x[k]); suma += x[k] * x[k]; }
                maximo = juce::jmax (maximo, alto, -bajo);
                uno[(size_t) ((p + i) / base)] = { (juce::int16) juce::jlimit (-32768.0f, 32767.0f, std::floor (bajo * 32768.0f)),
                                                   (juce::int16) juce::jlimit (-32768.0f, 32767.0f, std::ceil (alto * 32768.0f)),
                                                   (juce::uint16) juce::jlimit (0.0f, 65535.0f, std::sqrt (suma / (float) m) * 32768.0f) };
            }
            // Cada escala sale de la anterior; un trozo se calcula cuando ya está entero.
            juce::int64 b = base;
            for (int v = 1; v < niveles; ++v)
            {
                b *= salto;
                const auto& de = d->nivel[c][v - 1];
                for (juce::int64 k = p / b; k * b < p + n && ((k + 1) * b <= p + n || p + n == d->total); ++k)
                {
                    Punto q = de[(size_t) (k * salto)];
                    double suma = 0.0; int cuantos = 0;
                    for (auto j = (size_t) (k * salto); j < juce::jmin (de.size(), (size_t) ((k + 1) * salto)); ++j, ++cuantos)
                    {
                        q.bajo = juce::jmin (q.bajo, de[j].bajo); q.alto = juce::jmax (q.alto, de[j].alto);
                        suma += (double) de[j].energia * de[j].energia;
                    }
                    q.energia = (juce::uint16) std::sqrt (suma / cuantos);
                    d->nivel[c][v][(size_t) k] = q;
                }
            }
        }
        if (dos && iguales) iguales = std::memcmp (a.getReadPointer (0), a.getReadPointer (1), sizeof (float) * (size_t) n) == 0;
        d->iguales = iguales;
        d->maximo = maximo;
        d->hechas.store (p + n, std::memory_order_release);
    }
}

const float* Picos::muestras (int canal, juce::int64 desde, int n)
{
    if (lector == nullptr || desde < 0 || n <= 0 || desde + n > lector->lengthInSamples) return nullptr;
    if (cerca.getNumSamples() == 0 || desde < cercaDesde || desde + n > cercaDesde + cerca.getNumSamples())
    {
        // Se lee de más a los dos lados, para que desplazarse no vuelva al disco cada vez.
        const auto margen = (juce::int64) juce::jmax (32768, n / 2);
        const auto a = juce::jmax ((juce::int64) 0, desde - margen), b = juce::jmin (lector->lengthInSamples, desde + n + margen);
        cerca.setSize (2, (int) (b - a), false, false, true);
        cercaDesde = a;
        const bool dos = lector->numChannels > 1;
        if (! lector->read (&cerca, 0, (int) (b - a), a, true, dos)) { cerca.setSize (0, 0); return nullptr; }
        if (! dos) cerca.copyFrom (1, 0, cerca, 0, 0, (int) (b - a));
    }
    return cerca.getReadPointer (juce::jlimit (0, 1, canal), (int) (desde - cercaDesde));
}

void Picos::columnas (int canal, double desde, double paso, std::vector<Columna>& cs)
{
    for (auto& c : cs) c = {};
    if (datos == nullptr || paso <= 0 || cs.empty()) return;
    const auto n = datos->total;
    // Las muestras de la columna i: las que caen en [desde + i·paso, desde + (i+1)·paso).
    auto borde = [&] (size_t i) { return juce::jlimit ((juce::int64) 0, n, (juce::int64) std::ceil (desde + (double) i * paso - 1e-6)); };
    const int c0 = canal < 0 ? 0 : canal, c1 = canal < 0 ? 1 : canal;

    if (paso < base)
    {
        const auto a = borde (0), b = borde (cs.size());
        for (int c = c0; c <= c1; ++c)
        {
            const float* x = muestras (c, a, (int) (b - a));
            if (x == nullptr) return;
            for (size_t i = 0; i < cs.size(); ++i)
            {
                const auto p = borde (i), q = borde (i + 1);
                if (q <= p) continue;
                float bajo = x[p - a], alto = bajo, suma = 0.0f;
                for (auto k = p - a; k < q - a; ++k) { bajo = juce::jmin (bajo, x[k]); alto = juce::jmax (alto, x[k]); suma += x[k] * x[k]; }
                const float e = std::sqrt (suma / (float) (q - p));
                cs[i] = cs[i].hay ? Columna { juce::jmin (cs[i].bajo, bajo), juce::jmax (cs[i].alto, alto), juce::jmax (cs[i].energia, e), true } : Columna { bajo, alto, e, true };
            }
        }
        return;
    }

    const auto hechas = datos->hechas.load (std::memory_order_acquire);
    int v = 0; juce::int64 b = base;
    while (v + 1 < niveles && (double) (b * salto * 4) <= paso) { ++v; b *= salto; }   // al menos cuatro trozos por columna: los bordes caen en su sitio
    const auto listos = hechas >= n ? (n + b - 1) / b : hechas / b;
    for (int c = c0; c <= c1; ++c)
    {
        const auto& t = datos->nivel[c][v];
        for (size_t i = 0; i < cs.size(); ++i)
        {
            const auto p = borde (i), q = borde (i + 1);
            if (q <= p) continue;
            const auto k0 = p / b, k1 = juce::jmin (listos, (q - 1) / b + 1);   // los trozos que la tocan: ningún pico se queda sin dibujar
            if (k0 >= k1) continue;
            int bajo = 32767, alto = -32768; double suma = 0.0;
            for (auto k = k0; k < k1; ++k)
            {
                const auto& o = t[(size_t) k];
                bajo = juce::jmin (bajo, (int) o.bajo); alto = juce::jmax (alto, (int) o.alto); suma += (double) o.energia * o.energia;
            }
            const Columna nueva { (float) bajo / 32768.0f, (float) alto / 32768.0f, (float) (std::sqrt (suma / (double) (k1 - k0)) / 32768.0), true };
            cs[i] = cs[i].hay ? Columna { juce::jmin (cs[i].bajo, nueva.bajo), juce::jmax (cs[i].alto, nueva.alto), juce::jmax (cs[i].energia, nueva.energia), true } : nueva;
        }
    }
}
