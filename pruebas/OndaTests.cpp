// Prueba que la onda es la del archivo, que el bucle es exacto, que el cursor está donde suena y que los gestos hacen lo que dicen.
#include "Comun.h"
#include <thread>

namespace
{
using juce::int64;
constexpr double sr = 44100.0;
void esperaMs (int ms) { esperar ([] { return false; }, ms); }

/** WAV de tres canales como el que escribe el motor; f(canal, muestra) en enteros de 16 bits. */
void escribir (const juce::File& f, int64 n, std::function<int (int, int64)> v, int canales = 3)
{
    f.deleteFile();
    juce::WavAudioFormat w;
    std::unique_ptr<juce::OutputStream> s = std::make_unique<juce::FileOutputStream> (f);
    const auto e = w.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (canales).withBitsPerSample (16));
    // En enteros: al pasar por coma flotante, JUCE escribe un paso de menos los valores altos.
    std::vector<std::vector<int>> b ((size_t) canales, std::vector<int> (8192));
    std::vector<const int*> filas; for (const auto& x : b) filas.push_back (x.data()); filas.push_back (nullptr);
    for (int64 i = 0; i < n; i += 8192)
    {
        const int m = (int) juce::jmin ((int64) 8192, n - i);
        for (int c = 0; c < canales; ++c) for (int k = 0; k < m; ++k) b[(size_t) c][(size_t) k] = v (c, i + k) * 65536;
        e->write (filas.data(), m);
    }
}

juce::File resultado (const juce::File& carpeta, const juce::File& wav, double dur, double bpm)
{
    juce::String p, notas;
    for (double t = 0; t < dur; t += 60.0 / bpm) p << (p.isEmpty() ? "" : ",") << juce::String (t, 6);
    for (int i = 0; i < juce::jmin (400, (int) (dur * 2)); ++i) notas << (i ? "," : "") << "[" << 0.5 * i << "," << 0.5 * i + 0.4 << "," << 60 + i % 12 << ",90]";
    const auto j = carpeta.getChildFile (wav.getFileNameWithoutExtension() + ".json");
    j.replaceWithText ("{\"duracion\":" + juce::String (dur, 6) + ",\"escucha\":" + juce::JSON::toString (wav.getFullPathName()) + ",\"ritmo\":{\"pulsos\":[" + p + "],\"fuertes\":[0],\"paso\":" + juce::String (60.0 / bpm, 6)
        + ",\"claro\":true,\"auto\":{\"pulsos\":[" + p + "],\"compas\":4,\"desfase\":0,\"origen\":\"detectado\",\"estable\":true,\"periodo\":" + juce::String (60.0 / bpm, 6)
        + "}},\"pistas\":[{\"nombre\":\"Piano\",\"bateria\":false,\"programa\":0,\"notas\":[" + notas + "]},{\"nombre\":\"Bajo\",\"bateria\":false,\"programa\":33,\"notas\":[" + notas + "]}]}");
    return j;
}

//==============================================================================
void pruebaPicos (const juce::File& salida)
{
    // Ruido con golpes sueltos de una sola muestra, distintos en cada lado: lo más difícil de no perder.
    juce::Random azar (7);
    const int64 n = (int64) (sr * 40) + 1234;
    std::vector<juce::int16> v[2];
    for (int c = 0; c < 2; ++c)
    {
        v[c].resize ((size_t) n);
        for (int64 i = 0; i < n; ++i) v[c][(size_t) i] = (juce::int16) ((azar.nextInt (2001) - 1000) * (1 + (i / 20000) % 5));
        for (int k = 0; k < 300; ++k) v[c][(size_t) azar.nextInt ((int) n)] = (juce::int16) (azar.nextBool() ? 32767 : -32768);
    }
    const auto f = salida.getChildFile ("picos.wav");
    escribir (f, n, [&] (int c, int64 i) { return c < 2 ? v[c][(size_t) i] : 0; });
    Picos p;
    p.abrir (f);
    ok (p.abierto() && p.total() == n && p.frecuencia() == sr && p.hecho() == 0.0f, "abrir un resultado no lee el audio: se espera a que haga falta");
    p.empezar();
    ok (esperar ([&] { return p.completo(); }, 20000) && ! p.iguales() && p.maximo() == 1.0f, "se lee entero, y sabe que es estereo");

    int64 columnas = 0, malas = 0, perdidas = 0;
    std::vector<Picos::Columna> cs;
    for (const double paso : { 1.0, 1.7, 9.3, 63.9, 64.0, 100.4, 256.0, 777.7, 1024.0, 5000.3, 40000.0, 300000.0 })
        for (int vez = 0; vez < 6; ++vez)
            for (int c = 0; c < 2; ++c)
            {
                cs.assign (900, {});
                const double desde = vez == 0 ? 0.0 : azar.nextDouble() * (double) n * 0.98;
                p.columnas (c, desde, paso, cs);
                const int64 B = paso < 64 ? 1 : paso < 256 ? 64 : (int64) std::pow (4.0, std::floor (std::log (paso / 256.0 + 1e-9) / std::log (4.0))) * 64;
                for (size_t i = 0; i < cs.size(); ++i)
                {
                    const auto a = (int64) std::ceil (desde + (double) i * paso - 1e-6), b = juce::jmin (n, (int64) std::ceil (desde + (double) (i + 1) * paso - 1e-6));
                    if (a >= b) { malas += cs[i].hay; continue; }
                    // Lo justo que debe contener, y lo más que puede: los trozos enteros que tocan la columna, siempre menores que ella.
                    int lo = 32767, hi = -32768, lo2, hi2;
                    for (auto k = a; k < b; ++k) { lo = juce::jmin (lo, (int) v[c][(size_t) k]); hi = juce::jmax (hi, (int) v[c][(size_t) k]); }
                    lo2 = lo; hi2 = hi;
                    for (auto k = a / B * B; k < juce::jmin (n, ((b - 1) / B + 1) * B); ++k) { lo2 = juce::jmin (lo2, (int) v[c][(size_t) k]); hi2 = juce::jmax (hi2, (int) v[c][(size_t) k]); }
                    const float x = cs[i].bajo * 32768.0f, y = cs[i].alto * 32768.0f;
                    ++columnas;
                    perdidas += ! cs[i].hay || x > (float) lo || y < (float) hi;
                    malas += x != (float) lo2 || y != (float) hi2;
                }
            }
    std::cout << "   " << columnas << " columnas; picos perdidos " << perdidas << "; distintas del archivo " << malas << std::endl;
    ok (perdidas == 0 && malas == 0, "cada columna lleva el minimo y el maximo reales de sus muestras, a cualquier escala");
    bool iguales = true;
    for (int k = 0; k < 200; ++k)
    {
        const int m = 1 + azar.nextInt (3000), c = azar.nextInt (2); const auto a = (int64) (azar.nextDouble() * (double) (n - m));
        const float* x = p.muestras (c, a, m);
        for (int i = 0; i < m && iguales; ++i) iguales = x != nullptr && x[i] * 32768.0f == (float) v[c][(size_t) (a + i)];
    }
    ok (iguales, "de cerca se ven las muestras exactas del archivo");
    ok (p.muestras (0, n - 10, 20) == nullptr && p.muestras (0, -1, 5) == nullptr, "fuera del audio no hay nada");

    Picos q;
    for (int k = 0; k < 20; ++k) { q.abrir (f); q.empezar(); juce::Thread::sleep (k % 4); }   // cambiar de audio a media lectura
    ok (esperar ([&] { return q.completo(); }, 20000), "cambiar de audio a media lectura no lo estropea");
    q.abrir (salida.getChildFile ("no existe.wav"));
    ok (! q.abierto() && q.iguales(), "sin archivo no hay onda");
    const auto mono = salida.getChildFile ("mono.wav");
    escribir (mono, 5000, [] (int, int64 i) { return (int) (i % 100) * 50; });
    q.abrir (mono); q.empezar();
    ok (esperar ([&] { return q.completo(); }, 5000) && q.iguales(), "un audio mono se reconoce");
    f.deleteFile(); mono.deleteFile();
}

//==============================================================================
std::unique_ptr<juce::AudioFormatReader> lector (const juce::File& f)
{
    return std::unique_ptr<juce::AudioFormatReader> (juce::WavAudioFormat().createReaderFor (f.createInputStream().release(), true));
}

void pruebaBucle (const juce::File& salida)
{
    // Cada muestra dice cuál es: L las unidades y R las decenas de millar. MIDI, el negativo de L.
    auto codigo = [] (int c, int64 i) { return c == 1 ? (int) (i / 20000) * 100 : ((int) (i % 20000) + 100) * (c == 2 ? -1 : 1); };
    auto leer = [] (float l, float r) { const int u = juce::roundToInt (l * 32768.0f); return u < 50 ? (int64) -1 : (int64) juce::roundToInt (r * 327.68f) * 20000 + u - 100; };
    const int64 n = (int64) (sr * 30);
    const auto f = salida.getChildFile ("codigo.wav");
    escribir (f, n, codigo);
    juce::Random azar (3);
    {
        Bucle b (lector (f));
        bool bien = true;
        juce::AudioBuffer<float> x (3, 5000);
        for (const auto& [a, z] : std::initializer_list<std::pair<int64, int64>> { { 1000, 1100 }, { 40000, 90001 }, { n - 500, n }, { 0, 88 } })
        {
            b.setNextReadPosition (b.estrenar (a + 7, a, z));
            int64 debe = a + 7;
            for (int k = 0; k < 60; ++k)
            {
                const int m = 1 + azar.nextInt (4999);
                b.getNextAudioBlock ({ &x, 0, m });
                for (int i = 0; i < m; ++i, debe = debe + 1 == z ? a : debe + 1)
                    bien = bien && leer (x.getSample (0, i), x.getSample (1, i)) == debe && x.getSample (2, i) == -x.getSample (0, i);
            }
        }
        ok (bien, "la region se repite muestra a muestra, sin una de mas ni de menos, y el MIDI con ella");
        b.setNextReadPosition (b.estrenar (n - 100, 0, 0));
        b.getNextAudioBlock ({ &x, 0, 300 });
        ok (leer (x.getSample (0, 99), x.getSample (1, 99)) == n - 1 && x.getMagnitude (0, 100, 200) == 0.0f && b.getNextReadPosition() > b.getTotalLength(), "sin region, al acabarse el audio hay silencio");
    }
    for (const double salidaSr : { 44100.0, 48000.0, 96000.0 })
    {
        Escucha e;
        e.preparar (salidaSr, 512);
        e.abrir (f);
        juce::AudioBuffer<float> x (3, 512);
        std::vector<int64> visto; double peor = 0; int64 fuera = 0;
        // Si hay que convertir la frecuencia, cada salto del código (al dar la vuelta o cada 20.000 muestras) deja unas pocas muestras
        // mezcladas, que no dicen nada. A 44,1 kHz no se perdona ninguna.
        const int resaca = salidaSr == sr ? 0 : 60; int espera = 0; float anterior = 0;
        // Tras un cambio hay un fundido de unos milisegundos, en el que el valor no dice nada. Lo que se busca ahí es audio que corra, muestra
        // tras muestra, por donde no toca; pasados 150 ms, no se perdona ni una.
        int64 previa = -1; int corre = 0; double primeraEn = -1, tardaMas = 0; juce::String donde;
        int medidas = 0; const auto enCostura = [] (int64 v) { return v % 20000 < 200 || v % 20000 > 19700; };
        // Como un DAW: un bloque cada vez que toca, y el cursor se consulta en un momento cualquiera entre dos.
        auto suena = [&] (double segundos, juce::Range<int64> esperado, bool medir)
        {
            visto.clear(); primeraEn = -1;
            corre = -8;                                        // las pocas muestras que el conversor de frecuencia lleva dentro
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k * 512 < segundos * salidaSr; ++k)
            {
                while (juce::Time::getMillisecondCounterHiRes() - t0 < k * 512e3 / salidaSr) juce::Thread::sleep (1);
                const auto tb = juce::Time::getMillisecondCounterHiRes();
                e.bloque (x, 512);
                for (int i = 0; i < 512; ++i)
                {
                    const float u = x.getSample (0, i) * 32768.0f;
                    if (std::abs (u - anterior) > 5.0f) espera = resaca;
                    anterior = u;
                    if (espera > 0) { --espera; continue; }
                    const auto s = leer (x.getSample (0, i), x.getSample (1, i));
                    corre = s == previa || s == previa + 1 ? corre + 1 : juce::jmin (corre + 1, 0); previa = s;
                    if (primeraEn < 0 && corre >= 100 && s > 0) primeraEn = (k * 512 + i) * 1000.0 / salidaSr;
                    const bool fundiendo = k * 512 < 0.15 * salidaSr;
                    const float decenas = x.getSample (1, i) * 327.68f;
                    if (fundiendo && (corre < 100 || std::abs (decenas - std::round (decenas)) > 0.01f || esperado.expanded (150).contains (s))) continue;
                    if (s >= 0 && std::abs (x.getSample (0, i)) > 150.0f / 32768.0f && std::abs (x.getSample (0, i)) < 19900.0f / 32768.0f) { visto.push_back (s); if (! esperado.contains (s)) { ++fuera; donde << s << "@" << k * 512 + i << (fundiendo ? "f " : " "); } }
                }
                if (! medir || k < 40) continue;
                juce::Thread::sleep (azar.nextInt (6));
                const double p = e.posicion() * sr, ahora = (juce::Time::getMillisecondCounterHiRes() - tb) * 0.001 * salidaSr;
                const int i = juce::jlimit (0, 511, (int) ahora);
                const auto s = leer (x.getSample (0, i), x.getSample (1, i));
                if (s < 0 || (s - esperado.getStart()) < 2000 || (esperado.getEnd() - s) < 2000 || enCostura (s) || enCostura ((int64) p)) continue;   // ahí el valor es una mezcla de dos, y puede leerse cualquier cosa
                if (const double d = std::abs (p - (double) s) / sr * 1000.0; d >= 3.0) std::cout << "   desvio " << d << " ms: suena " << s << ", cursor " << p << std::endl;
                peor = juce::jmax (peor, std::abs (p - (double) s) / sr * 1000.0); ++medidas;
            }
        };
        e.tocar();
        suena (1.2, { 0, (int64) (sr * 2) }, true);
        const bool orden = std::is_sorted (visto.begin(), visto.end());
        ok (orden && visto.size() > 20000 && fuera == 0, juce::String (salidaSr / 1000.0, 1) + " kHz: suena seguido desde el principio");
        // Cambios de región y de sitio sin parar: nunca se oye nada de lo que el búfer tuviera leído para lo anterior.
        for (int k = 0; k < 8; ++k)
        {
            const double a = 2.0 + azar.nextDouble() * 20.0, l = 0.12 + azar.nextDouble();
            e.marcar ({ a, a + l });
            fuera = 0;
            suena (0.3, { (int64) (a * sr) - 2, (int64) ((a + l) * sr) + 2 }, false);
            tardaMas = juce::jmax (tardaMas, primeraEn < 0 ? 1.0e9 : primeraEn);
            if (fuera > 0 || visto.size() < 4000) { ok (false, "tras cambiar de region solo suena la nueva: fuera " + juce::String (fuera) + ", muestras " + juce::String ((int) visto.size()) + ", de " + juce::String ((int64) (a * sr)) + " a " + juce::String ((int64) ((a + l) * sr)) + ": " + donde.substring (0, 300)); break; }
        }
        ok (fuera == 0, "   tras cambiar de region solo suena la nueva");
        ok (tardaMas < 100.0, "   y vuelve a oirse enseguida, tras el cambio y el fundido (como mucho " + juce::String (tardaMas, 0) + " ms)");
        e.marcar ({ 10.0, 10.5 });
        suena (2.2, { (int64) (10.0 * sr) - 2, (int64) (10.5 * sr) + 2 }, true);
        int vueltas = 0; for (size_t i = 1; i < visto.size(); ++i) vueltas += visto[i] < visto[i - 1] - 10000;
        ok (fuera == 0 && vueltas >= 3 && e.sonando(), "   la region de medio segundo da la vuelta y no se para (" + juce::String (vueltas) + " vueltas)");
        std::cout << "   el cursor, como mucho a " << juce::String (peor, 2) << " ms del sonido" << std::endl;
        ok (peor < 3.0 && medidas > 100, "   el cursor esta donde suena");
        e.irA (10.3); ok (! e.region().isEmpty() && std::abs (e.posicion() - 10.3) < 0.001, "   ir a un punto de dentro la conserva");
        e.irA (20.0); ok (e.region().isEmpty() && std::abs (e.posicion() - 20.0) < 0.001, "   ir a uno de fuera la quita");
        fuera = 0; suena (0.4, { (int64) (20.0 * sr) - 2, (int64) (21.0 * sr) }, false); ok (fuera == 0 && visto.size() > 5000, "   y sigue sonando desde alli");
        e.irA (29.9); suena (0.4, { 0, n }, false);
        ok (! e.sonando() && e.posicion() > 29.9, "   al llegar al final se para sola");
        e.tocar(); ok (e.sonando() && e.posicion() < 0.1, "   y al volver a tocar, empieza"); suena (0.1, { 0, n }, false);
        std::atomic<bool> seguir { true }; std::atomic<int> bloques { 0 };
        std::thread t ([&] { while (seguir) { e.bloque (x, 512); ++bloques; juce::Thread::sleep (1); } });
        auto pasan = [&] (int k) { const int b = bloques; esperar ([&] { return bloques >= b + k; }, 5000); };
        pasan (5);
        const auto antesDeParar = juce::Time::getMillisecondCounterHiRes(); e.parar(); const double tarda = juce::Time::getMillisecondCounterHiRes() - antesDeParar;
        pasan (3); const double quieto = e.posicion(); pasan (20);
        ok (tarda < 1.0, "   parar no hace esperar a la ventana (" + juce::String (tarda, 2) + " ms)");
        ok (! e.sonando() && e.posicion() == quieto, "   al parar, el cursor se queda quieto");
        for (int k = 0; k < 3000; ++k) { const double a = azar.nextDouble() * 25.0; if (k % 3) e.marcar ({ a, a + azar.nextDouble() * 3 }); else e.irA (a); if (k % 50 == 0) e.tocar(); }   // más épocas de las que hay
        e.marcar ({ 5.0, 5.4 }); e.irA (5.1);
        ok (e.region() == juce::Range<double> (5.0, 5.4) && std::abs (e.posicion() - 5.1) < 0.45, "   tres mil cambios seguidos no la confunden");
        e.abrir (f); ok (e.region().isEmpty() && e.posicion() == 0.0, "   otro audio empieza de cero, sin region");
        seguir = false; t.join();
        {   // Al parar baja a cero sin chasquido y luego calla. Y si el DAW no pide audio, parar y cambiar de archivo tampoco esperan.
            e.irA (3.0); e.tocar(); e.bloque (x, 512); juce::Thread::sleep (60); e.bloque (x, 512); const float antes = std::abs (x.getSample (0, 511));
            e.parar(); const bool baja = e.bloque (x, 512); const float primero = std::abs (x.getSample (0, 0)), ultimo = x.getMagnitude (0, 500, 12); float salto = 0;
            for (int i = 1; i < 512; ++i) salto = juce::jmax (salto, std::abs (x.getSample (0, i) - x.getSample (0, i - 1)));
            for (int i = 0; i < 9; ++i) e.bloque (x, 512);
            ok (antes > 0.0f && baja && std::abs (primero - antes) < 0.01f && salto < 0.012f && ultimo < 0.1f && ! e.bloque (x, 512), "   al parar baja a cero sin chasquido y despues calla");
            double pasa = 1e9;   // el mejor de cinco: así un tirón del ordenador no cuenta, y una espera de verdad sale siempre
            for (int k = 0; k < 5; ++k)
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes(); e.tocar(); e.parar(); e.tocar(); e.abrir (f);
                pasa = juce::jmin (pasa, juce::Time::getMillisecondCounterHiRes() - t0);
            }
            ok (pasa < 60.0, "   sin audio en marcha tampoco espera (" + juce::String (pasa, 1) + " ms)");
        }
        e.abrir ({}); e.tocar(); e.irA (3); e.marcar ({ 1, 2 });
        ok (! e.hay() && ! e.sonando() && e.posicion() == 0.0, "   sin audio no hace nada");
    }
    f.deleteFile();
}

//==============================================================================
struct Raton
{
    juce::Component& c;
    juce::MouseInputSource fuente = juce::Desktop::getInstance().getMainMouseSource();
    juce::Point<float> abajo;
    juce::MouseEvent en (juce::Point<float> p, bool arrastrado, int clics = 1, int mods = 0) const
    {
        const auto t = juce::Time::getCurrentTime();
        return { fuente, p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0, 0, 0, 0, &c, &c, t, abajo, t, clics, arrastrado };
    }
    void clic (juce::Point<float> p, int clics = 1) { abajo = p; c.mouseDown (en (p, false, clics)); c.mouseUp (en (p, false, clics)); if (clics == 2) c.mouseDoubleClick (en (p, false, 2)); }
    void arrastrar (juce::Point<float> a, juce::Point<float> b, int mods = 0)
    {
        abajo = a; c.mouseDown (en (a, false, 1, mods));
        for (int i = 1; i <= 5; ++i) c.mouseDrag (en (a + (b - a) * ((float) i / 5.0f), true, 1, mods));
        c.mouseUp (en (b, true, 1, mods));
    }
};

void pruebaVentana (const juce::File& salida)
{
    // Golpes de 50 ms: a los 2 s solo en L, a los 4 s solo en R, a los 6 s en los dos. Debajo, un tono flojo.
    const double dur = 60.0;
    const auto f = salida.getChildFile ("golpes.wav");
    escribir (f, (int64) (sr * dur), [] (int c, int64 i)
    {
        const double t = (double) i / sr; const auto golpe = [&] (double d) { return t >= d && t < d + 0.05; };
        if (c < 2 && ((c == 0 && golpe (2.0)) || (c == 1 && golpe (4.0)) || golpe (6.0))) return (i / 40) % 2 ? 29000 : -29000;
        return (int) (600.0 * std::sin (t * 1500.0)) + (c == 1 ? 1 : 0);
    });
    const auto j = resultado (salida, f, dur, 120.0);
    Procesador p;
    p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    p.cargarResultado (j);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& e = dynamic_cast<Editor&> (*base);
    e.setSize (1200, 780);
    ok (esperar ([&] { return p.picos.completo(); }, 10000), "la onda se lee al abrir la ventana");
    esperaMs (150);
    auto& esc = e.vistas(); auto& o = esc.onda; auto& l = e.tramo();
    ok (o.canales() == 2 && o.getHeight() == 112 && esc.pistas.getY() == o.getBottom(), "estereo: dos carriles, encima de las pistas");

    // Lo que se ve en los píxeles, a la resolución de una pantalla 4K al 300 %.
    l.poner (0.0, 8.0); esperaMs (60);
    constexpr float esc3 = 3.0f;
    const auto im = o.createComponentSnapshot (o.getLocalBounds(), true, esc3);
    auto alto = [&] (int canal, double t)   // hasta dónde llega la onda en esa columna, de 0 a 1
    {
        const auto z = o.carril (canal); const int x = juce::roundToInt (o.x (t) * esc3); float lejos = 0;
        for (int y = (int) (z.getY() * esc3); y < (int) (z.getBottom() * esc3); ++y)
            if (const auto c = im.getPixelAt (x, y); c.getBlue() > 110 && c.getBlue() > c.getRed() + 60) lejos = juce::jmax (lejos, std::abs ((float) y / esc3 - z.getCentreY()) / (z.getHeight() * 0.5f));
        return lejos;
    };
    const float lleno = juce::jmin (1.0f, 29000.0f / 32768.0f * o.ganancia());
    ok (alto (0, 2.025) > lleno - 0.05f && alto (1, 2.025) < 0.1f && alto (1, 4.025) > lleno - 0.05f && alto (0, 4.025) < 0.1f && alto (0, 6.025) > lleno - 0.05f && alto (1, 6.025) > lleno - 0.05f,
        "un golpe solo en un lado se ve solo en su carril, con su altura");
    const double px = 8.0 / (o.getWidth() - o.margen()) / esc3;
    auto primero = [&] (int canal, double d) { for (double t = d - 0.1; t < d + 0.1; t += px * 0.5) if (alto (canal, t) > 0.6f) return std::abs (t - d); return 9.0; };
    const double error = juce::jmax (primero (0, 2.0), primero (1, 4.0), primero (0, 6.0));
    std::cout << "   el golpe se dibuja a " << juce::String (error * 1000.0, 2) << " ms de su sitio; un pixel son " << juce::String (px * 1000.0, 2) << " ms" << std::endl;
    ok (error <= px * 1.5, "y en su sitio");
    captura (e, salida.getChildFile ("onda_1.png"));

    // Gestos sobre la onda.
    Raton r { o };
    auto en = [&] (double t, float y = 60.0f) { return juce::Point<float> (o.x (t), y); };
    auto cerca = [&] (double a, double b) { return std::abs (a - b) < 0.02; };
    r.arrastrar (en (3.0), en (5.0));
    ok (cerca (p.escucha.region().getStart(), 3.0) && cerca (p.escucha.region().getEnd(), 5.0) && e.regionVisible() && cerca (p.escucha.posicion(), 3.0) && cerca (l.cursor, 3.0), "arrastrar marca la region y pone el cursor en su principio");
    captura (e, salida.getChildFile ("onda_2_region.png"));
    r.arrastrar (en (5.0), en (6.1));  ok (cerca (l.region.getEnd(), 6.1) && cerca (l.region.getStart(), 3.0), "el borde derecho se ajusta");
    r.arrastrar (en (3.0), en (2.2));  ok (cerca (l.region.getStart(), 2.2) && cerca (p.escucha.region().getStart(), 2.2), "y el izquierdo");
    r.arrastrar (en (6.1), en (1.2));  ok (cerca (l.region.getStart(), 1.2) && cerca (l.region.getEnd(), 2.2), "un borde puede pasar al otro lado");
    r.arrastrar (en (4.0, 8.0), en (5.0, 8.0)); ok (cerca (l.region.getStart(), 4.0), "tambien se marca sobre los compases");
    r.arrastrar (en (1.1), en (2.9), juce::ModifierKeys::commandModifier); ok (l.region == juce::Range<double> (1.0, 3.0), "con Ctrl encaja en los pulsos");
    r.clic (en (2.0)); ok (! p.escucha.region().isEmpty() && cerca (p.escucha.posicion(), 2.0), "pulsar dentro mueve el cursor y la conserva");
    r.clic (en (2.0), 2); ok (l.inicio < 1.0 && l.inicio + l.visible > 3.0 && l.visible < 2.3, "dos clics la ponen a pantalla completa");
    l.poner (0, 8); r.clic (en (7.0)); ok (p.escucha.region().isEmpty() && l.region.isEmpty() && ! e.regionVisible() && cerca (p.escucha.posicion(), 7.0), "pulsar fuera la quita");
    {
        Raton q { esc.pistas };
        const double antes = l.inicio; l.poner (10, 8);
        q.arrastrar ({ 800, 100 }, { 700, 100 }); ok (l.inicio > 10.5 && l.region.isEmpty(), "arrastrar en las notas sigue siendo desplazarse");
        l.poner (antes, 8);
    }
    r.clic ({ 60, 60 }); esperaMs (40); ok (o.ampliada() && o.getHeight() == 320, "pulsar en su nombre la amplia");
    r.arrastrar (en (1.9), en (4.2)); esperaMs (40); captura (e, salida.getChildFile ("onda_3_grande.png"));
    juce::MouseWheelDetails w {}; w.deltaY = 0.5f;
    const float g0 = o.ganancia(); o.mouseWheelMove (r.en ({ 60, 60 }, false), w); ok (o.ganancia() > g0 * 1.5f && l.visible == 8.0, "la rueda sobre el nombre cambia la altura, no el zoom");
    w.deltaY = -9.0f; o.mouseWheelMove (r.en ({ 60, 60 }, false), w); l.altura = 0;
    {
        juce::MouseWheelDetails u {}; u.deltaY = 0.5f; const float g = o.ganancia(); const double v = l.visible;
        const juce::Point<float> aqui ((float) o.margen() + 200.0f, 60.0f); const auto ya = juce::Time::getCurrentTime();
        const juce::MouseEvent con (juce::Desktop::getInstance().getMainMouseSource(), aqui, juce::ModifierKeys::altModifier, 0, 0, 0, 0, 0, &o, &o, ya, aqui, ya, 1, false);
        o.mouseWheelMove (con, u); ok (o.ganancia() > g * 1.5f && l.visible == v, "Alt + rueda sobre la onda cambia la altura, no el zoom"); l.altura = 0;
    }
    l.poner (1.998, 0.0); esperaMs (40); ok (l.visible == Linea::cerca, "de cerca, 5 ms"); captura (e, salida.getChildFile ("onda_4_muestras.png"));
    l.poner (1.99, 0.05); esperaMs (40); captura (e, salida.getChildFile ("onda_5_50ms.png"));
    r.clic ({ 60, 60 }); l.poner (1.0, 4.0);
    e.verNotas (true, -1); esperaMs (40); ok (o.margen() == esc.rollo.margen() && o.getHeight() == 96 && esc.rollo.getY() == o.getBottom(), "en Notas la onda se alinea con el teclado"); captura (e, salida.getChildFile ("onda_6_notas.png"));
    e.verNotas (false);

    // La región se guarda con el proyecto, y un proyecto sin ella se abre igual.
    p.escucha.marcar ({ 12.25, 14.5 });
    juce::MemoryBlock con, sin; p.getStateInformation (con); p.escucha.marcar ({}); p.getStateInformation (sin);
    {
        Procesador q; q.setStateInformation (con.getData(), (int) con.getSize());
        ok (q.escucha.region() == juce::Range<double> (12.25, 14.5) && ! q.picos.completo(), "la region se guarda con el proyecto; la onda no se lee hasta abrir la ventana");
        std::unique_ptr<juce::AudioProcessorEditor> b (q.createEditor()); auto& d = dynamic_cast<Editor&> (*b);
        ok (d.regionVisible() && d.tramo().region == q.escucha.region(), "y al abrir la ventana se ve");
        q.setStateInformation (sin.getData(), (int) sin.getSize()); esperaMs (100);
        ok (q.escucha.region().isEmpty() && ! d.regionVisible(), "un proyecto sin region la deja vacia");
    }

    // Cerrar la ventana mientras suena no para ni bloquea; al volver, el cursor sigue.
    l.poner (0, 8); p.escucha.irA (0); p.escucha.tocar();
    std::atomic<bool> seguir { true };
    std::thread t ([&] { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; while (seguir) { p.processBlock (b, m); juce::Thread::sleep (10); } });
    esperaMs (400); base.reset(); juce::Thread::sleep (300); base.reset (p.createEditor()); base->setSize (1200, 780); esperaMs (200);
    ok (p.escucha.sonando() && p.escucha.posicion() > 0.5 && std::abs (dynamic_cast<Editor&> (*base).tramo().cursor - p.escucha.posicion()) < 0.1, "cerrar y abrir la ventana no corta la escucha");
    {
        std::function<juce::Button* (juce::Component&)> busca = [&] (juce::Component& c) -> juce::Button*
        {
            if (auto* x = dynamic_cast<juce::Button*> (&c); x != nullptr && x->getTitle() == "Parar") return x;
            for (auto* h : c.getChildren()) if (auto* x = busca (*h)) return x;
            return nullptr;
        };
        auto* boton = busca (*base); ok (boton != nullptr, "hay boton de parar");
        const auto a = juce::Time::getMillisecondCounterHiRes(); if (boton != nullptr) boton->onClick(); const double tarda = juce::Time::getMillisecondCounterHiRes() - a;
        ok (! p.escucha.sonando() && tarda < 5.0, "el boton de parar responde al momento (" + juce::String (tarda, 2) + " ms)");
    }
    seguir = false; t.join();

    // Los dos a la vez, a todo volumen y en fase, no saturan.
    {
        const auto fuerte = salida.getChildFile ("fuerte.wav"); escribir (fuerte, (int64) sr, [] (int, int64 i) { return (i / 50) % 2 ? 32700 : -32700; });
        Procesador q; q.setPlayConfigDetails (2, 2, sr, 512); q.prepareToPlay (sr, 512); q.cargarResultado (resultado (salida, fuerte, 1.0, 120.0));
        float pico = 0; juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
        for (const float mz : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            q.mezcla = mz; q.escucha.irA (0); q.escucha.tocar(); juce::Thread::sleep (60); float este = 0;
            for (int k = 0; k < 40; ++k) { b.clear(); q.processBlock (b, m); este = juce::jmax (este, b.getMagnitude (0, 512)); if (k % 10 == 0) juce::Thread::sleep (2); }
            ok (este > 0.9f, "mezcla a " + juce::String (mz, 2) + ": suena"); pico = juce::jmax (pico, este); q.escucha.parar();
        }
        ok (pico <= 1.0f, "los dos a la vez no pasan de 0 dB (pico " + juce::String (pico, 3) + ")");
        q.cargarResultado (juce::File()); fuerte.deleteFile();
    }

    // Casos raros.
    const auto corto = salida.getChildFile ("corto.wav"); escribir (corto, 300, [] (int, int64 i) { return (int) i * 100; });
    p.cargarResultado (resultado (salida, corto, 300 / sr, 120.0)); { const auto a = juce::Time::getMillisecondCounterHiRes(); esperar ([&] { return p.picos.completo(); }, 5000); std::cout << "   la onda corta tarda " << juce::String (juce::Time::getMillisecondCounterHiRes() - a, 0) << " ms" << std::endl; } esperaMs (120); captura (*base, salida.getChildFile ("onda_7_corto.png"));
    ok (p.picos.completo() && dynamic_cast<Editor&> (*base).vistas().onda.canales() == 1, "un audio de 7 ms no da problemas");
    p.cargarResultado (resultado (salida, salida.getChildFile ("borrado.wav"), 20.0, 120.0)); esperaMs (120); captura (*base, salida.getChildFile ("onda_8_sin_audio.png"));
    ok (! p.picos.abierto() && dynamic_cast<Editor&> (*base).vistas().onda.getHeight() == Onda::regla, "si se ha borrado el audio, quedan los compases y las notas");
    base.reset();
    p.cargarResultado (salida.getChildFile ("corto.json"));   // suelta el archivo grande
    f.deleteFile();
}

//==============================================================================
/** Una hora de audio: lo que tarda en leerse y en dibujarse a todas las escalas. */
void pruebaLarga (const juce::File& salida)
{
    const double dur = 3600.0;
    const auto f = salida.getChildFile ("una_hora.wav");
    std::vector<int> ruido (65536); juce::Random azar (1); for (auto& x : ruido) x = azar.nextInt (30001) - 15000;
    escribir (f, (int64) (sr * dur), [&] (int c, int64 i) { return ruido[(size_t) ((i * (c + 1)) & 65535)] * (int) (1 + (i >> 15) % 2) / 1; });
    Procesador p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    p.cargarResultado (resultado (salida, f, dur, 120.0));
    const double abrir = juce::Time::getMillisecondCounterHiRes() - t0;
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780);
    t0 = juce::Time::getMillisecondCounterHiRes();
    double atasco = 0; auto ultimo = t0;
    esperar ([&] { const auto a = juce::Time::getMillisecondCounterHiRes(); atasco = juce::jmax (atasco, a - ultimo); ultimo = a; return p.picos.completo(); }, 60000);
    std::cout << "   una hora: abrirla " << juce::String (abrir, 0) << " ms, leer la onda " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s; mientras, la ventana responde cada " << juce::String (atasco, 0) << " ms como mucho" << std::endl;
    ok (p.picos.completo() && atasco < 200, "una hora de audio se lee sin congelar la ventana");
    double peor = 0;
    auto& o = e.vistas().onda;
    for (bool grande : { false, true })
    {
        o.ampliar (grande);
        for (double visible : { 3600.0, 600.0, 60.0, 8.0, 1.0, 0.06, 0.005 })
        {
            double suma = 0;
            // Sobre una imagen de la tarjeta gráfica, como la ventana. Sacar una foto tarda unos 9 ms más y no es dibujar.
            juce::Image lienzo (juce::Image::ARGB, o.getWidth() * 3, o.getHeight() * 3, true, juce::NativeImageType());
            for (int k = 0; k < 6; ++k)
            {
                e.tramo().poner (100.0 + 500.0 * k, visible);
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                { juce::Graphics g (lienzo); g.addTransform (juce::AffineTransform::scale (3.0f)); o.paintEntireComponent (g, true); }
                const double ms = juce::Time::getMillisecondCounterHiRes() - t1; suma += ms;
            }
            peor = juce::jmax (peor, suma / 6);
            std::cout << "   " << (grande ? "ampliada" : "normal  ") << " " << juce::String (visible, 3) << " s a la vista: " << juce::String (suma / 6, 1) << " ms" << std::endl;
        }
    }
    ok (peor < 16.0, "la fila de la onda se dibuja en menos de un fotograma (16 ms) en 4K, a cualquier escala");
    base.reset(); p.cargarResultado (resultado (salida, salida.getChildFile ("nada.wav"), 1.0, 120.0)); esperaMs (50);
    ok (f.deleteFile(), "y al cambiar de audio, el archivo queda libre");
}
}

/** Capturas para los informes, con una conversión de verdad. */
static void fotos (const juce::File& salida, const juce::File& json)
{
    Procesador p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    p.ultimoAudio = p.audioResultado = json.getParentDirectory().getChildFile (json.getParentDirectory().getFileName() + ".wav");
    p.cargarResultado (json);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor()); auto& e = dynamic_cast<Editor&> (*base); e.setSize (1200, 780);
    esperar ([&] { return p.picos.completo(); }, 20000);
    const auto n = json.getParentDirectory().getFileName(); const double d = p.resultado()->duracion;
    auto foto = [&] (const char* q) { esperaMs (80); captura (e, salida.getChildFile (n + "_" + q + ".png"), 1.5f); };
    auto& l = e.tramo();
    const auto& pu = p.rejilla().pulsos; auto pulso = [&] (double t) { return pu.empty() ? t : *std::lower_bound (pu.begin(), pu.end() - 1, t); };
    l.poner (d * 0.25, juce::jmin (d * 0.5, 16.0)); foto ("1");
    l.region = { pulso (l.inicio + l.visible * 0.3), pulso (l.inicio + l.visible * 0.62) }; l.alMarcar (true); foto ("2_region");
    e.vistas().onda.ampliar (true); foto ("3_ampliada");
    l.poner (l.region.getStart() - 0.006, 0.02); foto ("4_muestras");
    e.vistas().onda.ampliar (false); l.poner (d * 0.25, juce::jmin (d * 0.5, 10.0)); e.verNotas (true, 0); foto ("5_notas");
}

#if JUCE_WINDOWS
extern "C" __declspec (dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec (dllimport) int __stdcall SetProcessAffinityMask (void*, size_t);
/** Un solo núcleo y más trabajo del que cabe, como con el PC compilando: cerrar a media lectura no puede matar el hilo que lee. */
void pruebaHambre (const juce::File& salida)
{
    const auto f = salida.getChildFile ("hambre.wav");
    escribir (f, (int64) (sr * 240), [] (int c, int64 i) { return (int) ((i * (c + 3)) % 20000) - 10000; });
    SetProcessAffinityMask (GetCurrentProcess(), 1);
    std::atomic<bool> ya { false };
    std::vector<std::thread> gente;
    for (int i = 0; i < 24; ++i) gente.emplace_back ([&] { volatile double x = 1; while (! ya) x = x * 1.0000001; });
    juce::uint32 peor = 0;
    for (int i = 0; i < 3; ++i)
    {
        auto p = std::make_unique<Picos>();
        p->abrir (f); p->empezar();
        juce::Thread::sleep (300);
        const float leido = p->hecho();
        const auto t = juce::Time::getMillisecondCounter();
        p.reset();
        peor = juce::jmax (peor, juce::Time::getMillisecondCounter() - t);
        std::cout << "   leido " << leido << ", cerrar tarda " << (juce::Time::getMillisecondCounter() - t) << " ms" << std::endl;
    }
    ya = true;
    for (auto& g : gente) g.join();
    SetProcessAffinityMask (GetCurrentProcess(), ~(size_t) 0);
    ok (peor < 5000, "sin sitio en el procesador, cerrar a media lectura tarda como mucho " + juce::String ((int) peor) + " ms");
}
#endif

int pruebaOnda (const juce::File& salida, const juce::String& parte, const juce::File& json)
{
    salida.createDirectory();
    if (parte == "fotos") { fotos (salida, json); return 0; }
    if (parte.isEmpty() || parte == "picos")   pruebaPicos (salida);
    if (parte.isEmpty() || parte == "bucle")   pruebaBucle (salida);
    if (parte.isEmpty() || parte == "ventana") pruebaVentana (salida);
    if (parte.isEmpty() || parte == "larga")   pruebaLarga (salida);
   #if JUCE_WINDOWS
    if (parte.isEmpty() || parte == "hambre")  pruebaHambre (salida);
   #endif
    std::cout << (fallos ? "FALLOS: " : "TODO CORRECTO ") << fallos << std::endl;
    return fallos ? 1 : 0;
}
