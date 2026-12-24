#include "dsp/HitClassifier.h"
#include <juce_dsp/juce_dsp.h>

namespace bs
{

namespace
{
    /** 0 por debajo de a, 1 por encima de b, lineal entre medias. */
    float ramp (float x, float a, float b)
    {
        return juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    }

    /** 1 dentro de [lo, hi], con bordes suaves proporcionales (para Hz). */
    float bandPass (float x, float lo, float hi)
    {
        return ramp (x, lo * 0.7f, lo) * (1.0f - ramp (x, hi, hi * 1.4f));
    }
}

HitClassifier::HitClassifier (double sr)
    : sampleRate (sr),
      fftOrder (sr > 60000.0 ? 13 : 12),
      fftSize (1 << fftOrder)
{
}

HitFeatures HitClassifier::extract (const std::vector<float>& mono, juce::int64 start, juce::int64 length,
                                    juce::int64 samplesSincePrevious) const
{
    HitFeatures f;
    f.timeProfile.fill (-1.0f);
    const auto total = (juce::int64) mono.size();
    start = juce::jlimit ((juce::int64) 0, total, start);
    length = juce::jlimit ((juce::int64) 0, total - start, length);

    if (length < 32)
        return f;

    const float* x = mono.data() + start;
    const auto preAvailable = juce::jlimit ((juce::int64) 0, start, samplesSincePrevious);

    // --- Envolventes (bloques de 1 ms, hasta 1,5 s) ----------------------------
    // env: nivel normal. hpEnv: sobre la derivada de la senal (realza el ruido
    // agudo e ignora la oscilacion de los graves, para contar rafagas).
    const int block = juce::jmax (8, (int) std::round (sampleRate * 0.001));
    const auto envLength = juce::jmin (length, (juce::int64) (1.5 * sampleRate));
    const int numBlocks = (int) (envLength / block);
    std::vector<float> env ((size_t) juce::jmax (1, numBlocks), 0.0f);
    std::vector<float> hpEnv ((size_t) juce::jmax (1, numBlocks), 0.0f);

    for (int b = 0; b < numBlocks; ++b)
    {
        double acc = 0.0, hpAcc = 0.0;
        for (int i = 0; i < block; ++i)
        {
            const int n = b * block + i;
            const float s = x[n];
            const float prevSample = (n > 0 || start > 0) ? x[n - 1] : 0.0f;
            acc += (double) s * s;
            hpAcc += (double) (s - prevSample) * (s - prevSample);
            f.peak = juce::jmax (f.peak, std::abs (s));
        }
        env[(size_t) b] = (float) std::sqrt (acc / block);
        hpEnv[(size_t) b] = (float) std::sqrt (hpAcc / block);
    }

    // Nivel de la cola del golpe anterior justo antes de este (ultimos 5 ms).
    float preRms = 0.0f, preHpRms = 0.0f;
    {
        const int n = (int) juce::jmin (preAvailable - 1, (juce::int64) (0.005 * sampleRate));
        double acc = 0.0, hpAcc = 0.0;
        for (int i = 1; i <= n; ++i)
        {
            const float d = x[-i] - x[-i - 1];
            acc += (double) x[-i] * x[-i];
            hpAcc += (double) d * d;
        }
        if (n > 0)
        {
            preRms = (float) std::sqrt (acc / n);
            preHpRms = (float) std::sqrt (hpAcc / n);
        }
    }

    const double blockSec = (double) block / sampleRate;
    const int attackWindow = juce::jmin (numBlocks, (int) (0.05 / blockSec));

    // Cola del golpe anterior: se estima como sigue cayendo (con dos ventanas de
    // 5 ms antes del ataque) y se resta de las envolventes. Asi un shaker justo
    // detras de un hat abierto, o un hat sobre la cola de un kick, se miden solos.
    auto projectTail = [&] (bool derivative)
    {
        // Ventanas de 12 ms: mas que un ciclo de un grave de 50 Hz, para que el
        // nivel no dependa de en que punto de la onda caiga el corte.
        const int w = (int) (0.012 * sampleRate);
        std::vector<float> tail ((size_t) juce::jmax (1, numBlocks), 0.0f);

        if (preAvailable < 2 * w + 2)
            return tail;

        auto rms = [&] (int from, int to)
        {
            double acc = 0.0;
            for (int i = from; i < to; ++i)
            {
                const float v = derivative ? x[i] - x[i - 1] : x[i];
                acc += (double) v * v;
            }
            return (float) std::sqrt (acc / juce::jmax (1, to - from));
        };

        const float older = rms (-2 * w, -w);
        const float recent = rms (-w, 0);

        // Si la cola no parece caer (sigue sonando o la medida no es fiable) se
        // supone una caida moderada (-20 dB en ~0,3 s): restar una cola constante
        // haria que el golpe nuevo pareciera mas corto de lo que es.
        const double minRate = 8.0;
        const double rate = (older > recent && recent > 0.0f) ? juce::jmax (minRate, std::log (older / recent) / (w / sampleRate))
                                                              : minRate;

        for (int b = 0; b < numBlocks; ++b)
            tail[(size_t) b] = recent * (float) std::exp (-rate * ((b + 0.5) * blockSec + 0.5 * w / sampleRate));

        return tail;
    };

    auto subtract = [numBlocks] (const std::vector<float>& e, const std::vector<float>& tail)
    {
        std::vector<float> out (e.size(), 0.0f);
        for (int b = 0; b < numBlocks; ++b)
            out[(size_t) b] = std::sqrt (juce::jmax (0.0f, e[(size_t) b] * e[(size_t) b] - tail[(size_t) b] * tail[(size_t) b]));
        return out;
    };

    const auto envSub = subtract (env, projectTail (false));
    const auto hpSub = subtract (hpEnv, projectTail (true));
    juce::ignoreUnused (preRms, preHpRms);

    struct DecayResult { float attack, decay; bool truncated; };

    // Ataque y caida sobre una envolvente: ha decaido al bajar 20 dB o al
    // volver al nivel de la cola del golpe anterior.
    auto measure = [&] (const std::vector<float>& e, float tailLevel)
    {
        int peakBlock = 0;
        for (int b = 1; b < attackWindow; ++b)
            if (e[(size_t) b] > e[(size_t) peakBlock])
                peakBlock = b;

        const float peakEnv = e[(size_t) peakBlock];

        // Si la cola anterior es casi tan fuerte como este golpe (redobles de
        // toms en un fill), no sirve de referencia: se usa solo la caida de 20 dB.
        const float tailRef = tailLevel < peakEnv * 0.3f ? tailLevel * 1.5f : 0.0f;
        const float threshold = juce::jmin (peakEnv * 0.7f, juce::jmax (peakEnv * 0.1f, tailRef));

        // Si el umbral queda por encima de -20 dB (por la cola anterior), se
        // extrapola: con caida exponencial, T(-20 dB) = t * ln(0,1) / ln(nivel).
        const float level = threshold / juce::jmax (1.0e-9f, peakEnv);
        const float extrapolate = level > 0.11f ? std::log (0.1f) / std::log (level) : 1.0f;

        for (int b = peakBlock + 1; b < numBlocks; ++b)
            if (e[(size_t) b] < threshold)
                return DecayResult { (float) (peakBlock * blockSec), (float) ((b - peakBlock) * blockSec) * extrapolate, false };

        const bool cut = envLength == length && length < (juce::int64) (1.5 * sampleRate);
        float observed = (float) ((numBlocks - peakBlock) * blockSec);
        const float maxExtrapolated = juce::jmax (0.25f, 4.0f * observed);   // no inventar mas de lo que se oye

        // El siguiente golpe corto la cola: estimamos la caida completa
        // extrapolando la pendiente (exponencial) que si se llego a ver.
        if (cut && numBlocks - peakBlock > 5)
        {
            const float endLevel = (e[(size_t) numBlocks - 1] + e[(size_t) numBlocks - 2] + e[(size_t) numBlocks - 3]) / 3.0f;
            const float elapsed = (float) ((numBlocks - 2 - peakBlock) * blockSec);

            if (endLevel > 0.0f && endLevel < peakEnv * 0.95f && elapsed > 0.0f)
            {
                const float rate = std::log (peakEnv / endLevel) / elapsed;   // nepers por segundo
                observed = juce::jmax (observed, juce::jmin (maxExtrapolated, std::log (10.0f) / rate));
            }
            else if (endLevel >= peakEnv * 0.95f)
            {
                observed = juce::jmax (observed, maxExtrapolated);   // practicamente sin caida: sostenido
            }
        }

        return DecayResult { (float) (peakBlock * blockSec), observed, cut };
    };

    // Para medir la caida se suaviza ~10 ms: los graves (40-150 Hz) hacen que
    // una envolvente de 1 ms ondule y parezca que el sonido ya ha caido.
    auto smooth = [numBlocks] (const std::vector<float>& e)
    {
        std::vector<float> out (e.size(), 0.0f);
        for (int b = 0; b < numBlocks; ++b)
        {
            const int lo = juce::jmax (0, b - 4), hi = juce::jmin (numBlocks - 1, b + 5);
            double acc = 0.0;
            for (int j = lo; j <= hi; ++j)
                acc += (double) e[(size_t) j] * e[(size_t) j];
            out[(size_t) b] = (float) std::sqrt (acc / (hi - lo + 1));
        }
        return out;
    };

    const auto fullDecay = measure (smooth (envSub), 0.0f);
    const auto brightDecay = measure (hpSub, 0.0f);

    // Rafagas en los primeros 40 ms (las palmas tienen 3 o 4 repeticiones).
    {
        const int n = juce::jmin (numBlocks, (int) (0.04 / blockSec));
        float lastPeak = 0.0f, trough = 0.0f;
        bool falling = false;
        int bursts = 1;

        for (int b = 0; b < n; ++b)
        {
            // media de 3 ms para ignorar el rizado de los graves
            const float v = (hpSub[(size_t) b] + hpSub[(size_t) juce::jmax (0, b - 1)] + hpSub[(size_t) juce::jmin (numBlocks - 1, b + 1)]) / 3.0f;

            if (! falling)
            {
                if (v >= lastPeak)          lastPeak = v;
                else if (v < lastPeak * 0.6f) { falling = true; trough = v; }
            }
            else
            {
                trough = juce::jmin (trough, v);
                if (v > trough * 1.6f && v > lastPeak * 0.4f)
                {
                    ++bursts;
                    lastPeak = v;
                    falling = false;
                }
            }
        }

        f.bursts = bursts;
    }

    // --- Espectro de los primeros ~85 ms -------------------------------------
    juce::dsp::FFT fft (fftOrder);
    std::vector<float> data ((size_t) fftSize * 2, 0.0f);
    const int segLen = (int) juce::jmin (length, (juce::int64) fftSize);
    const int rampIn = juce::jmin (32, segLen / 4);
    const int fallStart = segLen / 2;

    for (int i = 0; i < segLen; ++i)
    {
        float w = 1.0f;
        if (i < rampIn)
            w = (float) i / (float) rampIn;
        else if (i >= fallStart)
            w = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - fallStart) / (float) juce::jmax (1, segLen - fallStart));
        data[(size_t) i] = x[i] * w;
    }

    fft.performFrequencyOnlyForwardTransform (data.data(), true);

    // Copia sin restar la cola: la resta deja picos sueltos que falsean la
    // tonalidad en agudos.
    const std::vector<float> rawSpectrum (data.begin(), data.begin() + fftSize / 2 + 1);

    double sliceWindowEnergy = 0.0;
    for (int i = 0; i < segLen; ++i)
    {
        const float w = i < rampIn ? (float) i / (float) rampIn
                      : i >= fallStart ? 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - fallStart) / (float) juce::jmax (1, segLen - fallStart))
                      : 1.0f;
        sliceWindowEnergy += (double) w * w;
    }

    // Espectro de la cola anterior (la mitad final del hueco desde el golpe
    // previo) para restarlo: asi un hat que suena sobre la cola de un kick no
    // parece un sonido grave.
    std::vector<float> tailPower;
    {
        const int preLen = (int) juce::jmin ((juce::int64) segLen, preAvailable / 2);

        if (preLen >= 256)
        {
            std::vector<float> pre ((size_t) fftSize * 2, 0.0f);
            double preWindowEnergy = 0.0;

            for (int i = 0; i < preLen; ++i)
            {
                const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (preLen - 1));
                pre[(size_t) i] = x[i - preLen] * w;
                preWindowEnergy += (double) w * w;
            }

            fft.performFrequencyOnlyForwardTransform (pre.data(), true);

            const float scale = (float) (sliceWindowEnergy / juce::jmax (1.0e-9, preWindowEnergy));
            tailPower.resize ((size_t) (fftSize / 2 + 1));

            for (size_t k = 0; k < tailPower.size(); ++k)
                tailPower[k] = pre[k] * pre[k] * scale;
        }
    }

    if (! tailPower.empty())
    {
        // La resolucion del trozo previo es menor: se suaviza para no dejar huecos.
        std::vector<float> smoothed (tailPower.size());
        for (size_t k = 0; k < tailPower.size(); ++k)
        {
            float m = tailPower[k];
            for (int d = -3; d <= 3; ++d)
            {
                const auto j = (size_t) juce::jlimit (0, (int) tailPower.size() - 1, (int) k + d);
                m = juce::jmax (m, tailPower[j]);
            }
            smoothed[k] = m;
        }

        // Se deja un suelo del 2 % para no destrozar la planitud del espectro.
        for (size_t k = 0; k < smoothed.size(); ++k)
        {
            const float p = data[k] * data[k];
            data[k] = std::sqrt (juce::jmax (0.02f * p, p - smoothed[k]));
        }
    }

    const int numBins = fftSize / 2 + 1;
    const float binHz = (float) (sampleRate / fftSize);
    double bands[6] = {};
    double magSum = 0.0, weightedHz = 0.0;
    double logSum = 0.0, powSum = 0.0;
    int flatCount = 0;
    float bestLow = 0.0f, bestMid = 0.0f;
    std::vector<float> tonalMags;
    std::array<double, HitFeatures::numProfileBands> profilePower {};
    double wirePower = 0.0, bodyPower = 0.0;
    const double profileSpan = std::log (16000.0 / 40.0);

    for (int k = 1; k < numBins; ++k)
    {
        const float hz = (float) k * binHz;
        if (hz > 20000.0f)
            break;

        const float mag = data[(size_t) k];
        const double power = (double) mag * mag;

        const int band = hz < 100.0f ? 0 : hz < 250.0f ? 1 : hz < 800.0f ? 2 : hz < 3000.0f ? 3 : hz < 8000.0f ? 4 : 5;
        bands[band] += power;

        if (hz >= 40.0f && hz < 16000.0f)
        {
            const int pb = juce::jlimit (0, HitFeatures::numProfileBands - 1,
                                         (int) (std::log (hz / 40.0) / profileSpan * HitFeatures::numProfileBands));
            profilePower[(size_t) pb] += power;
        }

        if (hz >= 2500.0f && hz < 10000.0f) wirePower += power;
        if (hz >= 80.0f && hz < 1000.0f)    bodyPower += power;

        if (hz >= 20.0f)
        {
            magSum += mag;
            weightedHz += (double) mag * hz;
        }

        if (hz >= 200.0f && hz <= 16000.0f)
        {
            logSum += std::log (power + 1.0e-12);
            powSum += power;
            ++flatCount;
        }

        if (hz >= 60.0f && hz <= 2000.0f)
            tonalMags.push_back (mag);

        if (hz >= 35.0f && hz <= 700.0f && mag > bestLow)  { bestLow = mag; f.lowPeakHz = hz; }
        if (hz >= 300.0f && hz <= 2000.0f && mag > bestMid) { bestMid = mag; f.midPeakHz = hz; }
    }

    const double bandTotal = bands[0] + bands[1] + bands[2] + bands[3] + bands[4] + bands[5];

    if (bandTotal > 0.0)
    {
        f.sub    = (float) (bands[0] / bandTotal);
        f.low    = (float) (bands[1] / bandTotal);
        f.lowMid = (float) (bands[2] / bandTotal);
        f.mid    = (float) (bands[3] / bandTotal);
        f.high   = (float) (bands[4] / bandTotal);
        f.air    = (float) (bands[5] / bandTotal);
    }

    f.centroidHz = magSum > 0.0 ? (float) (weightedHz / magSum) : 0.0f;
    f.wireNoise = (float) (10.0 * std::log10 ((wirePower + 1.0e-12) / (bodyPower + 1.0e-12)));

    // Tonalidad en agudos (parciales metalicos del ride frente al ruido del crash)
    {
        std::vector<float> hi;
        float hiPeak = 0.0f;
        for (int k = 1; k < numBins; ++k)
        {
            const float hz = (float) k * binHz;
            if (hz >= 2000.0f && hz <= 12000.0f)
            {
                hi.push_back (rawSpectrum[(size_t) k]);
                hiPeak = juce::jmax (hiPeak, rawSpectrum[(size_t) k]);
            }
        }

        if (! hi.empty())
        {
            auto mid = hi.begin() + (std::ptrdiff_t) (hi.size() / 2);
            std::nth_element (hi.begin(), mid, hi.end());
            f.hiTonality = juce::Decibels::gainToDecibels (juce::jmax (1.0e-9f, hiPeak) / juce::jmax (1.0e-9f, *mid));
        }
    }

    // Caida de tono: pico grave en los primeros ~20 ms frente a los 32-53 ms.
    {
        const int win = (int) (0.021 * sampleRate);
        const int lateStart = (int) (0.032 * sampleRate);

        auto lowPeakAt = [&] (int offset) -> float
        {
            if (offset + win > (int) length)
                return 0.0f;

            std::vector<float> buf ((size_t) fftSize * 2, 0.0f);
            for (int i = 0; i < win; ++i)
                buf[(size_t) i] = x[offset + i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (win - 1)));

            fft.performFrequencyOnlyForwardTransform (buf.data(), true);

            float best = 0.0f, bestHz = 0.0f;
            for (int k = 1; k < numBins; ++k)
            {
                const float hz = (float) k * binHz;
                if (hz < 35.0f) continue;
                if (hz > 400.0f) break;
                if (buf[(size_t) k] > best) { best = buf[(size_t) k]; bestHz = hz; }
            }
            return bestHz;
        };

        const float early = lowPeakAt (0);
        const float late = lowPeakAt (lateStart);
        f.latePeakHz = late > 0.0f ? late : early;
        f.pitchDrop = (early > 0.0f && late > 0.0f) ? early / late : 1.0f;
    }

    {
        const double maxBand = *std::max_element (profilePower.begin(), profilePower.end());
        for (size_t b = 0; b < profilePower.size(); ++b)
            f.profile[b] = (float) juce::jmax (-60.0, 10.0 * std::log10 ((profilePower[b] + 1.0e-12) / (maxBand + 1.0e-12)));
    }

    // Segundo pico tonal en 300 Hz - 2 kHz, lejos del primero.
    if (bestMid > 0.0f)
    {
        float second = 0.0f;
        for (int k = 2; k < numBins - 1; ++k)
        {
            const float hz = (float) k * binHz;
            if (hz < 300.0f || hz > 2000.0f || std::abs (hz - f.midPeakHz) < 0.15f * f.midPeakHz)
                continue;

            const float m = data[(size_t) k];
            if (m > data[(size_t) k - 1] && m >= data[(size_t) k + 1])
                second = juce::jmax (second, m);
        }
        f.secondPeakRatio = second / bestMid;
    }

    // En sonidos brillantes la caida se mide en los agudos: la cola grave de
    // otro golpe no alarga artificialmente un hat.
    const auto& decay = (f.mid + f.high + f.air > 0.5f) ? brightDecay : fullDecay;
    f.attackSec = decay.attack;
    f.decaySec = decay.decay;
    f.truncated = decay.truncated;

    if (flatCount > 0 && powSum > 0.0)
        f.flatness = (float) juce::jlimit (0.0, 1.0, std::exp (logSum / flatCount) / (powSum / flatCount));

    if (! tonalMags.empty())
    {
        auto mid = tonalMags.begin() + (std::ptrdiff_t) (tonalMags.size() / 2);
        std::nth_element (tonalMags.begin(), mid, tonalMags.end());
        const float median = juce::jmax (1.0e-9f, *mid);
        const float maxMag = juce::jmax (bestLow, bestMid);
        f.tonality = juce::Decibels::gainToDecibels (juce::jmax (1.0e-9f, maxMag) / median);
    }

    // --- Mapa espectro-temporal para la red --------------------------------------
    // Como evoluciona cada banda en los primeros ~150 ms: el bordon de una caja
    // sigue sonando en agudos cuando el cuerpo ya ha caido; un kick se queda en
    // graves. Se resta la cola del golpe anterior igual que en el espectro.
    {
        constexpr int bandsT = HitFeatures::numTimeBands, framesT = HitFeatures::numTimeFrames;
        const int order = sampleRate > 60000.0 ? 12 : 11;
        const int n = 1 << order;
        juce::dsp::FFT tf (order);
        const double starts[framesT] = { 0.0, 0.021, 0.050, 0.110 };
        const double span = std::log (16000.0 / 40.0);
        const double tfBinHz = sampleRate / n;

        auto bandOf = [&] (double hz) { return juce::jlimit (0, bandsT - 1, (int) (std::log (hz / 40.0) / span * bandsT)); };

        std::vector<float> window ((size_t) n);
        double frameWindowEnergy = 0.0;
        for (int i = 0; i < n; ++i)
        {
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1));
            frameWindowEnergy += (double) window[(size_t) i] * window[(size_t) i];
        }

        // Cola anterior por banda, llevada a la escala de esta ventana.
        std::array<double, bandsT> tailBand {};
        if (! tailPower.empty())
        {
            const double scale = (n * frameWindowEnergy) / (fftSize * juce::jmax (1.0e-9, sliceWindowEnergy));
            for (size_t k = 1; k < tailPower.size(); ++k)
            {
                const double hz = (double) k * binHz;
                if (hz >= 40.0 && hz < 16000.0)
                    tailBand[(size_t) bandOf (hz)] += tailPower[k] * scale;
            }
        }

        std::array<double, bandsT * framesT> power {};
        std::array<bool, framesT> present {};
        std::vector<float> buf ((size_t) n * 2, 0.0f);
        int available = 0;

        for (int fr = 0; fr < framesT; ++fr)
        {
            const auto s0 = (juce::int64) std::llround (starts[fr] * sampleRate);
            if (s0 >= length - n / 8)
                continue;

            present[(size_t) fr] = true;
            ++available;
            std::fill (buf.begin(), buf.end(), 0.0f);
            for (int i = 0; i < n && s0 + i < length; ++i)
                buf[(size_t) i] = x[s0 + i] * window[(size_t) i];

            tf.performFrequencyOnlyForwardTransform (buf.data(), true);

            for (int k = 1; k <= n / 2; ++k)
            {
                const double hz = k * tfBinHz;
                if (hz < 40.0) continue;
                if (hz >= 16000.0) break;
                power[(size_t) (fr * bandsT + bandOf (hz))] += (double) buf[(size_t) k] * buf[(size_t) k];
            }

            for (int b = 0; b < bandsT; ++b)
            {
                auto& p = power[(size_t) (fr * bandsT + b)];
                p = juce::jmax (0.02 * p, p - tailBand[(size_t) b]);
            }
        }

        const double maxPower = juce::jmax (1.0e-12, *std::max_element (power.begin(), power.end()));
        for (int fr = 0; fr < framesT; ++fr)
            for (int b = 0; b < bandsT; ++b)
            {
                const auto idx = (size_t) (fr * bandsT + b);
                const double db = present[(size_t) fr] ? 10.0 * std::log10 ((power[idx] + 1.0e-12) / maxPower) : -60.0;
                f.timeProfile[idx] = (float) (juce::jlimit (-60.0, 0.0, db) / 60.0);
            }

        f.framesAvailable = (float) available / (float) framesT;
    }

    // --- Contexto del inicio (para reconocer golpes falsos del detector) ---------------
    {
        constexpr int order = 9;
        const int n = 1 << order;   // ~11 ms
        juce::dsp::FFT cf (order);
        const double hzPerBin = sampleRate / n;
        auto bandEnergies = [&] (const float* src, int count)
        {
            std::array<double, 4> e {};
            std::vector<float> buf ((size_t) n * 2, 0.0f);
            for (int i = 0; i < count && i < n; ++i)
                buf[(size_t) i] = src[i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
            cf.performFrequencyOnlyForwardTransform (buf.data(), true);
            for (int k = 1; k <= n / 2; ++k)
            {
                const double hz = k * hzPerBin;
                const int b = hz < 200.0 ? 0 : hz < 2000.0 ? 1 : hz < 7000.0 ? 2 : 3;
                e[(size_t) b] += (double) buf[(size_t) k] * buf[(size_t) k];
            }
            return e;
        };

        const int after = (int) juce::jmin ((juce::int64) n, length);
        const int before = (int) juce::jmin ((juce::int64) n, preAvailable);
        const auto post = bandEnergies (x, after);
        std::array<double, 4> pre {};
        if (before >= n / 4)
            pre = bandEnergies (x - before, before);

        double totalPost = 0.0;
        for (auto v : post) totalPost += v;
        const double floorE = 1.0e-7 * totalPost + 1.0e-12;
        for (int b = 0; b < 4; ++b)
            f.onsetContrast[(size_t) b] = (float) juce::jlimit (-20.0, 60.0, 10.0 * std::log10 ((post[(size_t) b] + floorE) / (pre[(size_t) b] + floorE)));

        f.gapSec = (float) juce::jmax (0.001, (double) samplesSincePrevious / sampleRate);
    }

    return f;
}

Classification HitClassifier::classify (const HitFeatures& f) const
{
    const float lowTotal = f.sub + f.low;

    // Brillo sin contar lo que hay por debajo de 250 Hz: la cola de un kick que
    // aun suena no le quita brillo a un hat o a un ride.
    const float upper = f.lowMid + f.mid + f.high + f.air;
    const float highTotal = upper > 1.0e-6f ? (f.high + f.air) / upper : 0.0f;

    std::array<float, numDrumClasses> score {};
    auto set = [&score] (DrumClass c, float v) { score[(size_t) c] = v; };

    // El bordon (ruido de 2,5 a 10 kHz sobre el cuerpo) es lo que distingue una
    // caja de una conga o un tom: los parches de mano casi no tienen ruido agudo.
    const float wires = ramp (f.wireNoise, -24.0f, -12.0f);
    const float noWires = 1.0f - ramp (f.wireNoise, -20.0f, -10.0f);
    const float notClap = 1.0f - 0.8f * ramp ((float) f.bursts, 2.0f, 3.0f);
    const float twoPartials = ramp (f.secondPeakRatio, 0.3f, 0.6f);   // cencerro: dos parciales

    // Kick: graves dominantes y caida de tono rapida (de 100-190 Hz a 40-60 Hz).
    set (DrumClass::Kick,
         ramp (f.sub + 0.5f * f.low, 0.3f, 0.55f)
         * (1.0f - 0.5f * ramp (f.centroidHz, 1500.0f, 5000.0f))
         * (f.latePeakHz < 110.0f ? 1.0f : 0.45f)
         * (0.7f + 0.5f * ramp (f.pitchDrop, 1.15f, 1.6f)));

    // Tom: tono grave-medio sostenido, sin apenas caida de tono ni bordon.
    set (DrumClass::Tom,
         ramp (f.low + f.lowMid + 0.5f * f.sub, 0.45f, 0.7f)
         * bandPass (f.lowPeakHz, 60.0f, 280.0f)
         * ramp (f.decaySec, 0.12f, 0.25f)
         * ramp (f.tonality, 6.0f, 14.0f)
         * (1.0f - 0.6f * ramp (f.sub, 0.35f, 0.6f))
         * (1.0f - 0.8f * ramp (f.pitchDrop, 1.35f, 1.8f))
         * (0.6f + 0.4f * ramp (f.pitchDrop, 1.03f, 1.08f))   // el parche del tom baja un poco de tono
         * noWires);

    // Caja: cuerpo medio-grave mas bordon. El cuerpo se mide en las bandas del
    // perfil de 130 a 320 Hz (bandas 4-6), sin mirar lo que hay por debajo.
    const float body = f.low + f.lowMid;
    const float snareBodyDb = juce::jmax (f.profile[4], f.profile[5], f.profile[6]);
    const float noisyTop = f.mid + highTotal;

    // El cuerpo de una caja esta entre ~150 y 300 Hz (cencerros y rims son mas agudos)
    // y suena mas que un hat cerrado.
    set (DrumClass::Snare,
         ramp (body, 0.06f, 0.15f)
         * wires
         * (0.5f + 0.5f * ramp (noisyTop, 0.1f, 0.3f))
         * (1.0f - ramp (f.sub, 0.3f, 0.5f))
         * (1.0f - ramp (f.lowPeakHz, 330.0f, 450.0f))
         * ramp (snareBodyDb, -32.0f, -22.0f)               // hay cuerpo en 130-320 Hz (no solo cola de kick)
         * (1.0f - ramp (f.wireNoise, 18.0f, 28.0f))       // casi solo agudos: es un platillo
         * ramp (f.decaySec, 0.04f, 0.065f)
         * (1.0f - 0.8f * ramp (f.decaySec, 0.40f, 0.55f))    // tan largo es un platillo abierto
         * (1.0f - 0.8f * ramp (f.hiTonality, 19.0f, 23.0f))  // parciales metalicos: ride o cencerro
         * (1.0f - 0.6f * ramp (f.tonality, 38.0f, 48.0f))    // tono muy puro: parche de mano
         * (1.0f - 0.7f * ramp ((float) f.bursts, 2.0f, 3.0f)));

    // Palmas: varias rafagas en los primeros 40 ms. Admiten un kick debajo
    // (palmas en capa con el bombo, tipico del house).
    set (DrumClass::Clap,
         ramp ((float) f.bursts, 2.0f, 3.0f)
         * bandPass (f.centroidHz, 600.0f, 9000.0f)
         * (1.0f - 0.6f * ramp (lowTotal, 0.3f, 0.6f))
         * ramp (f.flatness, 0.05f, 0.2f));

    // Rimshot: chasquido corto y tonal en medios.
    set (DrumClass::Rim,
         (1.0f - ramp (f.decaySec, 0.05f, 0.09f))
         * bandPass (f.centroidHz, 400.0f, 5000.0f)
         * ramp (f.tonality, 8.0f, 16.0f)
         * (1.0f - ramp (f.tonality, 40.0f, 50.0f))       // un bongo es mucho mas tonal
         * ramp (f.wireNoise, -24.0f, -14.0f)              // el chasquido de la baqueta
         * (1.0f - ramp (highTotal, 0.45f, 0.7f))
         * (1.0f - ramp (lowTotal, 0.3f, 0.5f)));

    // Hats: casi todo por encima de 3 kHz. El cerrado corto, el abierto largo.
    // Ataque instantaneo (el shaker sube despacio).
    const float instantAttack = 1.0f - ramp (f.attackSec, 0.005f, 0.01f);

    // Tonalidad en agudos: ruido (hats, crash) < 20 dB < parciales de ride < cencerro.
    const float metallic = ramp (f.hiTonality, 19.0f, 23.0f);

    set (DrumClass::ClosedHat,
         ramp (highTotal, 0.45f, 0.7f)
         * (1.0f - ramp (f.decaySec, 0.055f, 0.085f))
         * (1.0f - 0.7f * ramp (lowTotal, 0.4f, 0.7f))
         * instantAttack
         * notClap);

    set (DrumClass::OpenHat,
         ramp (highTotal, 0.45f, 0.7f)
         * ramp (f.decaySec, 0.07f, 0.12f)
         * (1.0f - ramp (f.decaySec, 0.45f, 0.65f))
         * (1.0f - 0.7f * ramp (lowTotal, 0.4f, 0.7f))
         * (1.0f - 0.8f * metallic)
         * notClap);

    // Ride: largo y con parciales metalicos marcados. Crash: mas largo y ruidoso.
    set (DrumClass::Ride,
         ramp (highTotal + 0.5f * f.mid, 0.5f, 0.75f)
         * ramp (f.decaySec, 0.3f, 0.45f)
         * metallic
         * (1.0f - ramp (f.hiTonality, 32.0f, 38.0f)));

    set (DrumClass::Crash,
         ramp (highTotal + 0.3f * f.mid, 0.45f, 0.7f)
         * ramp (f.decaySec, 0.5f, 0.7f)
         * (1.0f - 0.8f * ramp (f.hiTonality, 17.0f, 22.0f)));

    // Cencerro: dos parciales metalicos muy marcados en 450 Hz - 1,3 kHz.
    set (DrumClass::Cowbell,
         ramp (f.tonality, 10.0f, 18.0f)
         * bandPass (f.midPeakHz, 450.0f, 1300.0f)
         * ramp (f.mid + f.lowMid, 0.45f, 0.7f)
         * ramp (f.decaySec, 0.02f, 0.06f)
         * (1.0f - ramp (f.flatness, 0.15f, 0.3f))
         * (0.3f + 0.7f * twoPartials)
         * (0.6f + 0.4f * ramp (f.hiTonality, 26.0f, 34.0f)));

    // Congas y bongos: parche con un tono dominante, mas corto que un tom, sin
    // bordon. La conga por debajo de ~380 Hz y el bongo por encima.
    const float highDrum = ramp (f.lowPeakHz, 340.0f, 420.0f);

    set (DrumClass::Conga,
         ramp (f.tonality, 8.0f, 15.0f)
         * bandPass (f.lowPeakHz, 170.0f, 420.0f)
         * ramp (f.low + f.lowMid, 0.45f, 0.7f)
         * (1.0f - ramp (f.sub, 0.25f, 0.45f))
         * (1.0f - ramp (f.decaySec, 0.2f, 0.32f))
         * (1.0f - 0.7f * twoPartials)
         * (1.0f - highDrum)
         * (1.0f - 0.5f * ramp (f.pitchDrop, 1.04f, 1.1f))   // la conga casi no cambia de tono
         * noWires);

    set (DrumClass::Bongo,
         ramp (f.tonality, 8.0f, 15.0f)
         * bandPass (f.lowPeakHz, 350.0f, 700.0f)
         * ramp (f.lowMid + f.mid, 0.45f, 0.7f)
         * ramp (f.decaySec, 0.03f, 0.05f)
         * (1.0f - ramp (f.decaySec, 0.15f, 0.28f))
         * (1.0f - 0.7f * twoPartials)
         * highDrum
         * noWires);

    set (DrumClass::Shaker,
         ramp (highTotal, 0.5f, 0.75f)
         * ramp (f.attackSec, 0.004f, 0.009f)
         * (1.0f - ramp (f.decaySec, 0.25f, 0.5f)));

    set (DrumClass::Perc, 0.12f);

    return decide (score, f);
}

Classification HitClassifier::decide (const std::array<float, numDrumClasses>& raw, const HitFeatures& f)
{
    // Prioridades: los sonidos que se reconocen con mas fiabilidad (y que mas
    // importan en un ritmo) pesan mas; los de percusion necesitan clara ventaja.
    static const std::array<float, numDrumClasses> weight = {
        1.20f,  // Kick
        1.20f,  // Snare
        1.10f,  // Clap
        0.80f,  // Rim
        0.90f,  // Tom
        1.15f,  // Closed Hat
        1.05f,  // Open Hat
        0.85f,  // Ride
        0.90f,  // Crash
        0.80f,  // Cowbell
        0.75f,  // Conga
        0.75f,  // Bongo
        0.85f,  // Shaker
        1.00f,  // Perc
        0.80f,  // Tambourine (la red los reconoce; las reglas no)
        0.80f,  // Wood
        0.80f,  // Timbale
        0.80f,  // Agogo
        0.80f,  // Triangle
        0.80f,  // Snap
        0.80f,  // Scraper
        0.80f,  // WorldDrum
        0.80f,  // Fx
    };

    std::array<float, numDrumClasses> score {};
    for (size_t i = 0; i < score.size(); ++i)
        score[i] = raw[i] * weight[i];

    int best = (int) DrumClass::Perc, second = -1;
    for (int i = 0; i < numDrumClasses; ++i)
    {
        if (score[(size_t) i] > score[(size_t) best])
        {
            second = best;
            best = i;
        }
        else if (i != best && (second < 0 || score[(size_t) i] > score[(size_t) second]))
        {
            second = i;
        }
    }

    // Un sonido de percusion solo gana a uno principal si le saca ventaja clara.
    const auto bestClass = (DrumClass) best;
    const bool exotic = bestClass == DrumClass::Rim || bestClass == DrumClass::Cowbell || bestClass == DrumClass::Conga
                     || bestClass == DrumClass::Bongo || bestClass == DrumClass::Shaker;

    if (exotic)
    {
        int bestCore = -1;
        for (auto c : { DrumClass::Kick, DrumClass::Snare, DrumClass::Clap, DrumClass::ClosedHat, DrumClass::OpenHat })
            if (bestCore < 0 || score[(size_t) c] > score[(size_t) bestCore])
                bestCore = (int) c;

        if (score[(size_t) bestCore] >= 0.75f * score[(size_t) best] && score[(size_t) bestCore] > 0.2f)
        {
            second = best;
            best = bestCore;
        }
    }

    Classification result;
    result.cls = (DrumClass) best;
    result.scores = raw;   // sin prioridades: el analisis por grupos las aplica al decidir

    const float b = score[(size_t) best];
    const float s = second >= 0 ? score[(size_t) second] : 0.0f;
    result.confidence = juce::jlimit (0.0f, 1.0f, (b - s) / juce::jmax (1.0e-3f, b) * juce::jmin (1.0f, b / 0.5f));

    result.midiNote = midiNoteFor (result.cls, f);
    return result;
}

int HitClassifier::midiNoteFor (DrumClass cls, const HitFeatures& f)
{
    const float hz = f.lowPeakHz;

    switch (cls)
    {
        case DrumClass::Tom:   return hz < 90.0f ? 41 : hz < 120.0f ? 43 : hz < 160.0f ? 45 : hz < 210.0f ? 47 : hz < 270.0f ? 48 : 50;
        case DrumClass::Conga: return hz < 250.0f ? 64 : 63;
        case DrumClass::Bongo: return hz < 480.0f ? 61 : 60;
        case DrumClass::Timbale: return hz < 300.0f ? 66 : 65;
        case DrumClass::Agogo: return hz < 700.0f ? 68 : 67;
        case DrumClass::WorldDrum: return hz < 120.0f ? 87 : 86;
        default:               return getInfo (cls).defaultMidiNote;
    }
}

} // namespace bs
