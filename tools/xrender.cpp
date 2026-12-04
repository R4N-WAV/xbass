// xrender - VANTA render and measurement harness (spec 18: repeatable test set with reproducible metadata).
//
// usage: xrender <outdir>            render pack (WAV) + RENDER_REPORT.md (matrix metrics, every setting recorded)
//        xrender --level             measure each factory preset's loudness on the riff (tools/apply_levels.py writes the trims)
//        xrender --crossover         evaluate crossover candidates (spec 10.2) for sub preservation and density
//        xrender --sensing           compare displacement / velocity / magnetic sensing (spec 5.1)
#include "RenderUtil.h"
#include <filesystem>
#include <functional>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cstring>
#include <chrono>

// engine * 10 + generator: 0 = VANTA string (the only source in 0.3.1), 1/2/3 = 808/SUSTAIN/DIGITAL, 10 = SCME
static int generatorTag (const xe::Patch& p) { return p.engine == xe::EngineKind::scme ? 10 : (int) p.generator; }

namespace fs = std::filesystem;
using namespace xe;

#ifndef X_BUILD_ID
#define X_BUILD_ID __DATE__ " " __TIME__
#endif

static std::string slug (std::string s)
{
    for (auto& c : s) c = (char) (std::isalnum ((unsigned char) c) ? std::tolower ((unsigned char) c) : '_');
    return s;
}

// A bass riff (100 BPM eighths): repeated notes at different velocities, an octave, a held note, an overlap, a long low E.
static std::vector<xt::Note> riff()
{
    return { { 0.00, 0.25, 28, 1.00f }, { 0.30, 0.55, 28, 0.55f }, { 0.60, 0.80, 40, 0.80f }, { 0.90, 1.15, 28, 0.60f },
             { 1.20, 1.70, 31, 0.90f }, { 1.80, 2.05, 33, 0.85f }, { 2.10, 2.35, 33, 0.50f }, { 2.40, 2.75, 35, 0.90f },
             { 2.65, 3.00, 38, 0.80f }, { 3.00, 4.00, 28, 1.00f } };
}
constexpr double kRiffSeconds = 4.8;

static double shortTermMaxDb (const xt::Stereo& s)   // highest 100 ms RMS
{
    double best = 0; const size_t w = (size_t) (0.1 * s.fs);
    for (size_t a = 0; a + w < s.l.size(); a += w / 10)
    {
        double e = 0; for (size_t i = a; i < a + w; ++i) e += (double) s.l[i] * s.l[i];
        best = std::max (best, e / (double) w);
    }
    return 10 * std::log10 (std::max (best, 1e-20));
}

static double peakDb (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return 20 * std::log10 (std::max (p, 1e-20)); }
static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10 * std::log10 (std::max (1e-30, s / (double) std::max<size_t> (1, b - a)));
}
static double toneDb (const std::vector<float>& x, size_t a, size_t N, double fs, double f)
{
    double re = 0, im = 0, ws = 0; const double w = kTwoPi * f / fs;
    for (size_t i = 0; i < N && a + i < x.size(); ++i)
    { const double h = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1)); re += h * x[a + i] * std::cos (w * (double) i); im -= h * x[a + i] * std::sin (w * (double) i); ws += h; }
    return 20 * std::log10 (std::max (1e-20, 2 * std::sqrt (re * re + im * im) / ws));
}
static double bandShareDb (const std::vector<float>& x, size_t a, size_t N, double fs, double fLo)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i) b[i] = (a + i < x.size() ? x[a + i] : 0.0f) * (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1)));
    xt::fft (b); double hi = 0, tot = 0;
    for (size_t k = 1; k < N / 2; ++k) { tot += std::norm (b[k]); if ((double) k * fs / (double) N >= fLo) hi += std::norm (b[k]); }
    return 10 * std::log10 (std::max (hi, 1e-30) / std::max (tot, 1e-30));
}
static double centroidHz (const std::vector<float>& x, size_t a, size_t N, double fs)
{
    std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i) b[i] = (a + i < x.size() ? x[a + i] : 0.0f) * (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) (N - 1)));
    xt::fft (b); double num = 0, den = 0;
    for (size_t k = 1; k < N / 2; ++k) { const double p = std::norm (b[k]); num += p * (double) k * fs / (double) N; den += p; }
    return num / std::max (den, 1e-30);
}
// T60 of the fundamental from its level at 0.25 s and 0.75 s (held note)
static double fundT60 (const std::vector<float>& x, double fs, double f0)
{
    const size_t N = (size_t) (8192.0 * fs / 48000.0);   // same window length in seconds at every rate
    const double a = toneDb (x, (size_t) (0.25 * fs), N, fs, f0), b = toneDb (x, (size_t) (0.75 * fs), N, fs, f0);
    return a > b ? 60.0 * 0.5 / (a - b) : 99.0;
}

static void patchLine (std::ostream& md, const Patch& p)
{
    const auto& v = p.vt;
    md << std::setprecision (3) << "sustain " << v.sustainS << " s, damping " << v.damping << ", stiffness " << v.stiffness << "e-4, tension " << v.tension
       << ", settle " << v.settle << " / " << v.settleMs << " ms, pluck " << v.pluck << ", contact " << v.contact << ", strike " << v.strike
       << ", dynamics " << v.dynamics << ", vel tone " << v.velTone << ", noise " << v.noiseDb << " dB, pickup " << v.pickup << " / width " << v.pickupWidth
       << " / tone " << v.pickupToneHz << " Hz, drive " << v.driveDb << " dB, release " << v.releaseMs << " ms, level " << v.levelDb << " dB, output "
       << p.outputDb << " dB, macros W/B/M " << p.weight << "/" << p.bite << "/" << p.motion << ", " << (p.poly ? "poly" : "mono")
       << (p.legato ? " legato" : "") << ", glide " << p.glideMs << " ms";
}

static const char* qName (Quality q) { return q == Quality::eco ? "Eco" : q == Quality::normal ? "Normal" : "High"; }

// ------------------------------------------------------------------------------------------------ --level
static int level()
{
    const auto all = makeFactoryPresets();
    const double target = -16.0;   // short-term max (100 ms RMS) on the riff, dBFS
    std::printf ("preset short-term max (current trim) -> trim for %.1f dBFS\n", target);
    std::string table = "{ ";
    for (size_t i = 0; i < all.size(); ++i)
    {
        Patch p = all[i].patch; p.outputDb = 0.0f; p.vt.levelDb = 0.0f; p.sc.levelDb = 0.0f;   // measure untrimmed
        const auto s = xt::renderPhrase (p, riff(), 48000, kRiffSeconds);
        // loudness trim, capped so the riff peak stays <= -3 dBFS (spec 12: bright, resonant presets are not pushed into the ceiling)
        const double st = shortTermMaxDb (s), trim = std::min (target - st, -3.0 - peakDb (s.l));
        std::printf ("  %-16s %6.2f dBFS -> %+.2f dB (peak after trim %.2f dBFS)\n", all[i].name.c_str(), st, trim, peakDb (s.l) + trim);
        std::ostringstream o; o << std::fixed << std::setprecision (2) << trim << "f";
        table += o.str() + (i + 1 < all.size() ? ", " : " }");
    }
    std::printf ("kPresetLevel = %s\n", table.c_str());
    return 0;
}

// ------------------------------------------------------------------------------------------------ --crossover
static int crossover()
{
    std::printf ("crossover | fundamental change 0->36 dB drive (notes 23/28/33/40/45, dB) | upper density gain (>1.5 kHz, dB, mean)\n");
    for (double fc : { 70.0, 90.0, 110.0, 130.0, 160.0 })
    {
        double worst = 0, dens = 0; std::string row;
        for (int note : { 23, 28, 33, 40, 45 })
        {
            double f[2], d[2];
            for (int i = 0; i < 2; ++i)
            {
                const auto allp = makeFactoryPresets(); Patch p = allp[(size_t) presetIndex (allp, "Foundation")].patch;
                p.internal.crossoverHz = fc; p.internal.tension = false; p.internal.noise = false; p.vt.driveDb = i == 0 ? 0.0f : 36.0f;
                const auto s = xt::renderPhrase (p, { { 0.0, 1.0, note, 1.0f } }, 48000, 1.0);
                f[i] = toneDb (s.l, 4800, 32768, 48000, noteToHz (note)); d[i] = bandShareDb (s.l, 4800, 32768, 48000, 1500);
            }
            worst = std::max (worst, std::abs (f[1] - f[0])); dens += (d[1] - d[0]) / 5.0;
            char b[32]; std::snprintf (b, sizeof b, " %+.2f", f[1] - f[0]); row += b;
        }
        std::printf ("%6.0f Hz |%s (worst %.2f) | %+.1f\n", fc, row.c_str(), worst, dens);
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ --sensing
static int sensing()
{
    std::printf ("sensing      | RMS 0.6 s (dB) | centroid (Hz) | share > 2 kHz (dB) | note 40, v 0.9, default preset, drive/tension/noise off\n");
    for (int s = 0; s < 3; ++s)
    {
        const auto allp = makeFactoryPresets(); Patch p = allp[(size_t) presetIndex (allp, "Foundation")].patch;
        p.internal.sensing = (vanta::Sensing) s; p.internal.drive = false; p.internal.tension = false; p.internal.noise = false;
        const auto x = xt::renderPhrase (p, { { 0.0, 1.0, 40, 0.9f } }, 48000, 0.6);
        std::printf ("%-12s | %14.2f | %13.0f | %18.1f\n", s == 0 ? "displacement" : s == 1 ? "velocity" : "magnetic", rmsDb (x.l, 0, x.l.size()),
                     centroidHz (x.l, 0, 16384, 48000), bandShareDb (x.l, 0, 16384, 48000, 2000));
    }
    return 0;
}



// ------------------------------------------------------------------------------------------------ --character (0.4 stage C)
// A: phase-coherent projection residual (synth voice drive). B: the 0.3.1 split-band drive (LR4 130 Hz, 2x ADAA) applied to
// the same clean source. Matched source, note, drive dB; 48 kHz; measured after 0.25 s. Also: note-aware split for strings.
static double residDb (const std::vector<float>& x, size_t a, double fs, double f)   // harmonics 2..16 re the fundamental (energy)
{
    double e = 0; for (int k = 2; k <= 16 && k * f < 0.45 * fs; ++k) e += std::pow (10.0, toneDb (x, a, 32768, fs, k * f) / 10.0);
    return 10 * std::log10 (std::max (e, 1e-30)) - toneDb (x, a, 32768, fs, f);
}
static void harmAlias (const std::vector<float>& x, size_t a, double fs, double f, double& fundDb, double& upperDb, double& h2aDb)
{
    const size_t N = 32768; std::vector<std::complex<double>> b (N);
    for (size_t i = 0; i < N; ++i)
    {
        const double u = kTwoPi * (double) i / (double) N;
        b[i] = (0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u)) * (a + i < x.size() ? x[a + i] : 0.0f);
    }
    xt::fft (b); double harm = 0, rest = 0, up = 0, tot = 0;
    for (size_t k = 2; k < N / 2; ++k)
    {
        const double fk = (double) k * fs / (double) N, p = std::norm (b[k]), h = fk / f, d = std::abs (h - std::round (h)) * f;
        ((d < 8.0 * fs / (double) N) ? harm : rest) += p; tot += p; if (fk > 1500) up += p;
    }
    fundDb = toneDb (x, a, 32768, fs, f); upperDb = 10 * std::log10 (std::max (up, 1e-30) / tot); h2aDb = 10 * std::log10 (harm / std::max (rest, 1e-30));
}
static int character()
{
    const double fs = 48000;
    std::printf ("source        note drive | method        | fund change dB | h2-16 re fund dB | share >1.5k dB | harm-to-alias dB | CPU us/s audio\n");
    for (int src = 0; src < 2; ++src)
        for (int note : { 28, 40 })
            for (float d : { 6.0f, 18.0f, 36.0f })
            {
                Patch p; p.generator = src == 0 ? Generator::resonant : Generator::sustained; p.macros = {};
                p.vt.dynamics = 0; p.vt.velTone = 0; p.sy.decayS = 30; p.sy.sustain = 1; p.sy.punch = 0; p.sy.wave = SynthWave::saw; p.sy.shape = src == 0 ? 0.0f : 0.5f;
                const double f = noteToHz (note);
                Patch clean = p; clean.vt.driveDb = 0;
                const auto c = xt::renderPhrase (clean, { { 0.0, 2.0, note, 1.0f } }, fs, 1.2);
                double f0, u0, a0; harmAlias (c.l, 12000, fs, f, f0, u0, a0);
                if (d == 6.0f) std::printf ("%-12s %5d clean | (no drive)    | %14s | %16.1f | %14.1f | %16.1f |\n", src == 0 ? "808 sine" : "SUSTAIN saw", note, "-", residDb (c.l, 12000, fs, f), u0, a0);
                // A
                Patch q = p; q.vt.driveDb = d;
                auto t0 = std::chrono::steady_clock::now();
                const auto x = xt::renderPhrase (q, { { 0.0, 2.0, note, 1.0f } }, fs, 1.2);
                const double cpuA = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / 1.2;
                double fa, ua, aa; harmAlias (x.l, 12000, fs, f, fa, ua, aa);
                // B: split drive on the clean render (same g and make-up law as the string path)
                vanta::SplitBandDrive sd; sd.prepare (fs, 130.0);
                const float g = (float) std::pow (10.0, d / 20.0), mk = (float) vanta::driveMakeup (g);
                std::vector<float> y (c.l.size());
                t0 = std::chrono::steady_clock::now();
                for (size_t i = 0; i < y.size(); ++i) y[i] = sd.process (c.l[i] / 0.95f * 4.0f, g, mk, 2) * 0.95f / 4.0f;   // drive the source at string-like level
                const double cpuB = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / 1.2;
                double fb, ub, ab; harmAlias (y, 12000 + 16, fs, f, fb, ub, ab);
                const char* sn = src == 0 ? "808 sine" : "SUSTAIN saw";
                std::printf ("%-12s %5d %5.0f | A projection  | %+14.3f | %16.1f | %14.1f | %16.1f | %8.1f (whole voice)\n", sn, note, d, fa - f0, residDb (x.l, 12000, fs, f), ua, aa, cpuA);
                std::printf ("%-12s %5d %5.0f | B split 130Hz | %+14.3f | %16.1f | %14.1f | %16.1f | %8.1f (drive stage only)\n", sn, note, d, fb - f0, residDb (y, 12016, fs, f), ub, ab, cpuB);
            }
    std::printf ("\nclean reference: share > 1.5 kHz of the undriven source is the baseline for 'upper density'\n");
    // note-aware split for the STRING path (Foundation, tension/noise off), fundamental change 0 -> 36 dB drive
    std::printf ("\nstring split | fundamental change 0->36 dB drive (notes 23/28/33/40/45, dB) | upper density gain (>1.5 kHz, dB, mean)\n");
    for (double rho : { 0.0, 1.3, 1.5, 1.8, 2.5 })
    {
        double worst = 0, dens = 0; std::string row;
        for (int note : { 23, 28, 33, 40, 45 })
        {
            double fd[2], dd[2];
            for (int i = 0; i < 2; ++i)
            {
                const auto allp = makeFactoryPresets(); Patch p = allp[(size_t) presetIndex (allp, "Foundation")].patch;
                p.internal.splitRho = rho; p.internal.tension = false; p.internal.noise = false; p.vt.driveDb = i == 0 ? 0.0f : 36.0f;
                const auto s = xt::renderPhrase (p, { { 0.0, 1.0, note, 1.0f } }, 48000, 1.0);
                fd[i] = toneDb (s.l, 4800, 32768, 48000, noteToHz (note)); dd[i] = bandShareDb (s.l, 4800, 32768, 48000, 1500);
            }
            worst = std::max (worst, std::abs (fd[1] - fd[0])); dens += (dd[1] - dd[0]) / 5.0;
            char b[32]; std::snprintf (b, sizeof b, " %+.2f", fd[1] - fd[0]); row += b;
        }
        std::printf ("%s |%s (worst %.2f) | %+.1f\n", rho == 0 ? "fixed 130 Hz" : (std::string ("rho ") + std::to_string (rho).substr (0, 3) + "     ").c_str(), row.c_str(), worst, dens);
    }
    return 0;
}


// ------------------------------------------------------------------------------------------------ --alias (0.4)
// Steady-tone harmonic-to-alias ratio (20 Hz - 20 kHz, Hann 65536, harmonics = bins within 6 bins of k f0), after 0.5 s.
// Row 1 reproduces the historical bright A4 +24 dB string setup (xtests 10.4); the 384 kHz column is the high-rate reference
// (same patch, same metric: what remains there is modelling content, e.g. inharmonic or modulated partials, not aliasing).
static double h2aBH (const std::vector<float>& x, size_t start, double fs, double f0)   // 4-term Blackman-Harris, sidelobes < -92 dB
{
    const size_t N = 1 << 16; std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i)
    {
        const double u = kTwoPi * (double) i / (double) N;
        a[i] = (0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u)) * (start + i < x.size() ? x[start + i] : 0.0f);
    }
    xt::fft (a); double harm = 0, rest = 0;
    for (size_t k = 1; k < N / 2; ++k)
    {
        const double f = (double) k * fs / (double) N; if (f < 20 || f > 20000) continue;
        const double h = f / f0, d = std::abs (h - std::round (h)) * f0;
        ((d < 8.0 * fs / (double) N) ? harm : rest) += std::norm (a[k]);
    }
    return 10 * std::log10 (harm / std::max (1e-30, rest));
}
static int alias()
{
    const auto all = makeFactoryPresets();
    struct Case { const char* what; Patch p; int note; };
    std::vector<Case> cases;
    { Patch p = all[(size_t) presetIndex (all, "Foundation")].patch; p.internal.tension = false; p.internal.noise = false; p.vt.stiffness = 0; p.vt.driveDb = 24;
      p.vt.contact = 1; p.vt.pluck = 0.06f; p.vt.pickup = 0.06f; p.vt.strike = 0.6f; p.vt.sustainS = 8; p.vt.damping = 0; p.vt.settle = 0;
      cases.push_back ({ "STRING bright A4 +24 dB (0.3.x test)", p, 69 }); }
    auto syn = [] (Generator g) { Patch p; p.generator = g; p.macros = {}; p.vt.dynamics = 0; p.vt.velTone = 0; p.sy.decayS = 30; p.sy.sustain = 1; p.sy.punch = 0; return p; };
    { Patch p = syn (Generator::resonant); p.vt.driveDb = 24; p.sy.shape = 1; p.sy.shapeEnv = 1; cases.push_back ({ "808 A4, growl 100 %, drive +24 dB", p, 69 }); }
    { Patch p = syn (Generator::sustained); p.sy.wave = SynthWave::saw; p.sy.shape = 1; p.vt.driveDb = 24; cases.push_back ({ "SUSTAIN bright saw A4, drive +24 dB", p, 69 }); }
    { Patch p = syn (Generator::sustained); p.sy.wave = SynthWave::saw; p.sy.shape = 1; p.vt.driveDb = 24; p.sy.filter = SynthFilter::ladder; p.sy.cutoffHz = 3000; p.sy.reso = 0.7f; p.sy.keyTrack = 0;
      cases.push_back ({ "SUSTAIN saw A4 + ladder 3 kHz reso 70 %, drive +24", p, 69 }); }
    { Patch p = syn (Generator::sustained); p.sy.wave = SynthWave::pulse; p.sy.shape = 1; p.vt.driveDb = 24; cases.push_back ({ "SUSTAIN 12 % pulse A4, drive +24 dB", p, 69 }); }
    { Patch p = syn (Generator::digital); p.sy.table = DigitalTable::glass; p.sy.shape = 1; p.vt.driveDb = 24; cases.push_back ({ "DIGITAL glass A4, drive +24 dB", p, 69 }); }
    { Patch p; p.engine = EngineKind::scme; p.sc.driveDb = 24; p.sc.attackTiltDb = 18; p.sc.bodyTiltDb = 12; p.sc.t60Base = 8; p.sc.t60Min = 4; cases.push_back ({ "SCME A4, modal drive +24 dB, bright tilts", p, 69 }); }
    std::printf ("| case | Hann 44.1 | Hann 48 | Hann 384 ref | BH 44.1 | BH 48 | BH 384 ref |\n|---|---|---|---|---|---|---|\n");
    for (const auto& c : cases)
    {
        std::printf ("| %s", c.what);
        std::vector<double> bh;
        for (double fs : { 44100.0, 48000.0, 384000.0 })
        {
            const auto s = xt::renderPhrase (c.p, { { 0.0, 2.0, c.note, 1.0f } }, fs, 2.0);
            std::printf (" | %.1f dB", xt::harmonicToAliasDb (s.l, (size_t) (0.5 * fs), fs, noteToHz (c.note)));
            bh.push_back (h2aBH (s.l, (size_t) (0.5 * fs), fs, noteToHz (c.note)));
        }
        for (double v : bh) std::printf (" | %.1f dB", v);
        std::printf (" |\n");
    }
    return 0;
}


// ------------------------------------------------------------------------------------------------ --listen (0.4)
// Listening pack. For every 0.4.0 preset (808 / SUB / ANALOG / DIGITAL / MODAL): the reference riff, held E1 + A1 (2 s each),
// hard repeats (A1 eighths at 150 BPM) and a slide pair. Mono 24-bit 48 kHz. Plus blind A/B pairs at matched short-term level
// (riff), labelled A/B by a fixed seed; the key is written to a separate file. events.txt lists every event list used.
static void writeMono24 (const std::string& path, const std::vector<float>& x, double fs)
{
    xt::Stereo s; s.fs = fs; s.l = x; s.r = x;
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) x.size(), sr = (uint32_t) fs, bytes = n * 3;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (1); u32 (sr); u32 (sr * 3); u16 (3); u16 (24);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : x) { const int32_t q = (int32_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 8388607.0f); const uint8_t b[3] = { (uint8_t) (q & 0xff), (uint8_t) ((q >> 8) & 0xff), (uint8_t) ((q >> 16) & 0xff) }; std::fwrite (b, 1, 3, f); }
    std::fclose (f);
}
static int listen (const char* dir, bool subset)
{
    const auto all = makeFactoryPresets();
    fs::create_directories (fs::path (dir) / "presets"); fs::create_directories (fs::path (dir) / "blind_ab");
    const double sr = 48000;
    const std::vector<xt::Note> held { { 0.0, 2.0, 28, 0.9f }, { 2.3, 4.3, 33, 0.9f } };
    std::vector<xt::Note> reps; for (int i = 0; i < 8; ++i) reps.push_back ({ i * 0.2, i * 0.2 + 0.15, 33, 0.85f });
    const std::vector<xt::Note> slide { { 0.0, 0.9, 28, 0.9f }, { 0.6, 1.6, 40, 0.9f }, { 1.4, 2.4, 35, 0.9f } };
    std::ofstream ev (fs::path (dir) / "events.txt");
    auto dump = [&] (const char* name, const std::vector<xt::Note>& n) { ev << name << ":"; for (auto& x : n) ev << " [on " << x.on << " s, off " << x.off << " s, note " << x.note << ", vel " << x.vel << "]"; ev << "\n"; };
    dump ("riff", riff()); dump ("held", held); dump ("repeats", reps); dump ("slide", slide);
    ev << "rate 48000 Hz, block 256, mono 24-bit WAV, engine build " << X_BUILD_ID << "\n";
    const char* keep[] = { "Clean 808", "Phone Growl 808", "Vintage Boom", "Sine Sub", "Reese Sub", "Warm Saw", "Ladder Growl", "Acid Line",
                           "Hollow Digital", "Wood Keys", "Glass Octave", "Modal Finger" };
    for (const auto& pr : all)
    {
        if (pr.patch.engine == EngineKind::vanta && pr.patch.generator == Generator::string) continue;
        if (subset && std::find_if (std::begin (keep), std::end (keep), [&] (const char* k) { return pr.name == k; }) == std::end (keep)) continue;
        const auto base = (fs::path (dir) / "presets" / slug (pr.name)).string();
        writeMono24 (base + "_riff.wav", xt::renderPhrase (pr.patch, riff(), sr, kRiffSeconds).l, sr);
        if (subset) continue;
        writeMono24 (base + "_held_e1_a1.wav", xt::renderPhrase (pr.patch, held, sr, 5.0).l, sr);
        writeMono24 (base + "_repeats.wav", xt::renderPhrase (pr.patch, reps, sr, 2.0).l, sr);
        writeMono24 (base + "_slide.wav", xt::renderPhrase (pr.patch, slide, sr, 3.0).l, sr);
    }
    // blind A/B pairs, matched short-term level (riff), fixed seed
    const std::pair<const char*, const char*> pairs[] = { { "Clean 808", "Phone Growl 808" }, { "Sine Sub", "Warm Saw" }, { "Hollow Digital", "Wood Keys" },
                                                          { "Foundation", "Modal Finger" }, { "Long 808", "Distant 808" }, { "Detuned Saw", "Reese Sub" } };
    std::ofstream key (fs::path (dir) / "blind_ab_KEY.txt");
    key << "Blind A/B key (do not open before listening). Level-matched to -16 dBFS short-term max on the riff.\n";
    uint32_t rng = 0xB11D5EEDu; int i = 0;
    for (const auto& [x, y] : pairs)
    {
        rng = rng * 1664525u + 1013904223u; const bool swap = (rng >> 16) & 1;
        const char* a = swap ? y : x; const char* b = swap ? x : y;
        for (const char* nm : { a, b })
        {
            Patch p = all[(size_t) presetIndex (all, nm)].patch;
            auto s = xt::renderPhrase (p, riff(), sr, kRiffSeconds);
            const double g = std::pow (10.0, (-16.0 - shortTermMaxDb (s)) / 20.0);
            for (auto& v : s.l) v = (float) (v * g);
            writeMono24 ((fs::path (dir) / "blind_ab" / ("pair" + std::to_string (i + 1) + (nm == a ? "_A.wav" : "_B.wav"))).string(), s.l, sr);
        }
        key << "pair" << i + 1 << ": A = " << a << ", B = " << b << "\n"; ++i;
    }
    std::printf ("wrote listening pack to %s\n", dir);
    return 0;
}


// ------------------------------------------------------------------------------------------------ --listentest (0.4)
// Listening test material for docs/listening_test/index.html. 16-bit TPDF-dithered mono WAV, 48 kHz.
// ab/      decision pairs, level-matched to -16 dBFS short-term max (100 ms RMS) on the riff; file names carry no identity.
// presets/ every 0.4.0 preset + 3 string references on the riff at their factory trim (raw level, as shipped).
// checks/  behaviour clips. manifest.json describes everything; the A/B identities are in it (the page randomises sides).
static void writeWav16 (const std::string& path, const std::vector<float>& x, double fs, uint32_t seed)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) x.size(), sr = (uint32_t) fs, bytes = n * 2;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (1); u32 (sr); u32 (sr * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    uint32_t r = seed;
    auto rnd = [&] { r = r * 1664525u + 1013904223u; return (double) (r >> 8) / 16777216.0; };
    for (float v : x)
    {
        const double d = (rnd() - rnd());   // TPDF, +-1 LSB
        const int16_t q = (int16_t) std::clamp (std::lround (std::clamp ((double) v, -1.0, 1.0) * 32767.0 + d), -32768L, 32767L);
        std::fwrite (&q, 2, 1, f);
    }
    std::fclose (f);
}
static std::string jesc (const std::string& t) { std::string o; for (char c : t) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }
static int listenTest (const char* dir)
{
    const auto all = makeFactoryPresets();
    const double sr = 48000;
    const fs::path root (dir);
    for (const char* d : { "ab", "presets", "checks" }) fs::create_directories (root / d);
    auto pp = [&] (const char* n) { return all[(size_t) presetIndex (all, n)].patch; };
    auto match = [&] (std::vector<float> x) { xt::Stereo s; s.l = x; s.r = x; s.fs = sr; const double g = std::pow (10.0, (-16.0 - shortTermMaxDb (s)) / 20.0); for (auto& v : x) v = (float) (v * g); return x; };
    auto riffOf = [&] (const Patch& p) { return xt::renderPhrase (p, riff(), sr, kRiffSeconds).l; };
    // split-band drive (0.3.1 string method) applied to a clean synth render at the same drive amount
    auto splitDrive = [&] (Patch p, float driveDb)
    {
        p.vt.driveDb = 0; auto x = riffOf (p);
        vanta::SplitBandDrive sd; sd.prepare (sr, 130.0);
        const float g = (float) std::pow (10.0, driveDb / 20.0), mk = (float) vanta::driveMakeup (g);
        std::vector<float> y (x.size());
        for (size_t i = 0; i < x.size(); ++i) y[i] = sd.process (x[i] / 0.95f * 4.0f, g, mk, 2) * 0.95f / 4.0f;
        return y;
    };
    std::ostringstream js; js << std::fixed << std::setprecision (3);
    js << "{\n\"build\": \"" << jesc (X_BUILD_ID) << "\",\n\"riff\": \"E1 x2 (v 1.0 / 0.55), E2, E1, G1 held, A1 x2, B1 -> D2 overlap, long E1; 100 BPM eighths, 4.8 s\",\n\"ab\": [\n";
    struct Pair { std::string id, decision, question, xLabel, yLabel; std::vector<float> x, y; };
    std::vector<Pair> pairs;
    { Patch p = pp ("Clean 808"); p.vt.driveDb = 18; p.sy.shape = 0.0f;
      pairs.push_back ({ "drive808", "D-029 drive method", "Which driven 808 sounds better: weight, grit, clarity on the low notes?",
                         "projection drive (0.4.0 synth method)", "split-band drive above 130 Hz (0.3.1 string method)", riffOf (p), splitDrive (p, 18) }); }
    { Patch p = pp ("Warm Saw"); p.vt.driveDb = 30;
      pairs.push_back ({ "drivesaw", "D-029 drive method", "Driven saw bass: which is better? Listen for harshness, a hollow low end, or a grainy top.",
                         "projection drive (0.4.0 synth method)", "split-band drive above 130 Hz (0.3.1 string method)", riffOf (p), splitDrive (p, 30) }); }
    { Patch a = pp ("Grind"), b = a; b.internal.splitRho = 1.8;
      pairs.push_back ({ "stringsplit", "D-034 string crossover candidate", "Driven string bass: which keeps a steadier, fuller low end without losing bite?",
                         "fixed 130 Hz crossover (shipping)", "note-aware crossover 1.8 x f0 (candidate)", riffOf (a), riffOf (b) }); }
    pairs.push_back ({ "engine1", "D-027 SCME vs VANTA string", "Fingerstyle: which sounds more like a real, playable bass?",
                       "VANTA STRING: Foundation", "SCME: Modal Finger", riffOf (pp ("Foundation")), riffOf (pp ("Modal Finger")) });
    pairs.push_back ({ "engine2", "D-027 SCME vs VANTA string", "Pick near the bridge: which sounds better?",
                       "VANTA STRING: Bridge Pick", "SCME: Steel Pick", riffOf (pp ("Bridge Pick")), riffOf (pp ("Steel Pick")) });
    { Patch a = pp ("Ladder Growl"), b = a; b.sy.subLock = true;
      pairs.push_back ({ "sublock", "Sub Lock default for resonant analog presets", "Resonant filter bass: which low end do you prefer?",
                         "Sub Lock off (fundamental through the filter)", "Sub Lock on (fundamental bypasses the filter)", riffOf (a), riffOf (b) }); }
    { Patch a = pp ("Clean 808"), b = a; b.sy.punch = 0.0f;
      pairs.push_back ({ "punch", "R5.3 two-stage energy decay", "808 body: which has the better attack-to-tail shape?",
                         "punch + body (two-stage decay, shipping)", "single exponential decay", riffOf (a), riffOf (b) }); }
    { Patch a = pp ("Long 808"), b = a; b.sy.tailCents = 0.0f;
      pairs.push_back ({ "tailbend", "R5.2 slow pitch settle", "808 pitch: which sounds more natural after the initial drop?",
                         "fast drop + slow 25-cent settle (shipping)", "fast drop only", riffOf (a), riffOf (b) }); }
    { Patch a = pp ("Glass Octave");
      pairs.push_back ({ "control", "reliability check", "Which do you prefer?", "Glass Octave", "Glass Octave (identical file)", riffOf (a), riffOf (a) }); }
    for (size_t i = 0; i < pairs.size(); ++i)
    {
        auto& q = pairs[i];
        const auto x = match (q.x), y = match (q.y);
        const std::string fx = "ab/p" + std::to_string (i + 1) + "_1.wav", fy = "ab/p" + std::to_string (i + 1) + "_2.wav";
        writeWav16 ((root / fx).string(), x, sr, 11u + (uint32_t) i); writeWav16 ((root / fy).string(), y, sr, 101u + (uint32_t) i);
        js << " {\"id\":\"" << q.id << "\",\"decision\":\"" << jesc (q.decision) << "\",\"question\":\"" << jesc (q.question) << "\",\"files\":[\"" << fx << "\",\"" << fy
           << "\"],\"labels\":[\"" << jesc (q.xLabel) << "\",\"" << jesc (q.yLabel) << "\"]}" << (i + 1 < pairs.size() ? ",\n" : "\n");
    }
    js << "],\n\"presets\": [\n";
    bool first = true; int k = 0;
    for (const auto& pr : all)
    {
        const bool string = pr.patch.engine == EngineKind::vanta && pr.patch.generator == Generator::string;
        if (string && pr.name != "Foundation" && pr.name != "Grind" && pr.name != "Classic Mono Pluck") continue;
        const auto x = riffOf (pr.patch);
        const std::string f = "presets/" + slug (pr.name) + ".wav";
        writeWav16 ((root / f).string(), x, sr, 1000u + (uint32_t) k++);
        xt::Stereo st; st.l = x; st.r = x; st.fs = sr;
        js << (first ? " " : ",\n ") << "{\"name\":\"" << jesc (pr.name) << "\",\"cat\":\"" << jesc (string ? "STRING (0.3.1 reference)" : pr.category) << "\",\"desc\":\"" << jesc (pr.description)
           << "\",\"file\":\"" << f << "\",\"peakDb\":" << peakDb (x) << ",\"stDb\":" << shortTermMaxDb (st) << "}";
        first = false;
    }
    js << "\n],\n\"checks\": [\n";
    struct Check { std::string id, title, listen, file; std::vector<float> x; };
    std::vector<Check> cs;
    cs.push_back ({ "held", "Held sub never fades", "E1 then A1 held 8 s each (Sine Sub). The level must stay constant while held and stop cleanly on release, no click.", "",
                    xt::renderPhrase (pp ("Sine Sub"), { { 0.0, 8.0, 28, 0.9f }, { 8.5, 16.5, 33, 0.9f } }, sr, 17.5).l });
    cs.push_back ({ "slides", "808 slides", "Overlapping notes glide (Glide 808). Slides should be smooth, land in tune, no restrike or click.", "",
                    xt::renderPhrase (pp ("Glide 808"), { { 0.0, 0.9, 28, 0.9f }, { 0.7, 1.7, 35, 0.9f }, { 1.5, 2.4, 31, 0.9f }, { 2.2, 4.0, 40, 0.9f } }, sr, 5.0).l });
    { std::vector<xt::Note> n; for (int i = 0; i < 16; ++i) n.push_back ({ i * 0.15, i * 0.15 + 0.15, i % 4 == 3 ? 31 : 28, i % 2 ? 0.7f : 1.0f });
      cs.push_back ({ "repeats", "Fast repeats and chokes", "16th-note 808s, note-off and next note-on on the same sample (Short Punch 808). Listen for clicks, flams or level jumps.", "", xt::renderPhrase (pp ("Short Punch 808"), n, sr, 3.0).l }); }
    { std::vector<float> x;
      for (float d : { 0.0f, 12.0f, 24.0f, 36.0f }) { Patch p = pp ("Crunch 808"); p.vt.driveDb = d; p.vt.levelDb = 0; const auto y = xt::renderPhrase (p, { { 0.0, 1.2, 28, 1.0f } }, sr, 1.5).l; x.insert (x.end(), y.begin(), y.end()); }
      cs.push_back ({ "drivesweep", "Drive keeps the sub", "E1 808 four times: drive 0, 12, 24, 36 dB. The deep fundamental should stay equally heavy while grit is added on top.", "", x }); }
    { std::vector<xt::Note> n; int t = 0; for (int note : { 23, 26, 28, 31, 33, 35, 38, 40 }) n.push_back ({ t++ * 0.6, t * 0.6 - 0.1, note, 0.9f });
      cs.push_back ({ "range", "Low range evenness", "Clean 808 from B0 up to E2. Notes should feel even in weight; none should vanish or boom.", "", xt::renderPhrase (pp ("Clean 808"), n, sr, 5.8).l }); }
    cs.push_back ({ "phone", "Small-speaker translation", "Play this on a phone or laptop speaker: Phone Growl 808 riff. The bass line should still be followable.", "", riffOf (pp ("Phone Growl 808")) });
    { std::vector<xt::Note> n { { 0.0, 3.0, 28, 0.9f }, { 3.2, 6.0, 33, 0.9f } };
      cs.push_back ({ "reese", "Detuned layer without low-end beating", "Reese Sub held notes. The top should move, the sub underneath should stay steady (no slow volume wobble).", "", xt::renderPhrase (pp ("Reese Sub"), n, sr, 6.5).l }); }
    for (size_t i = 0; i < cs.size(); ++i)
    {
        cs[i].file = "checks/" + cs[i].id + ".wav";
        writeWav16 ((root / cs[i].file).string(), cs[i].x, sr, 5000u + (uint32_t) i);
        js << " {\"id\":\"" << cs[i].id << "\",\"title\":\"" << jesc (cs[i].title) << "\",\"listen\":\"" << jesc (cs[i].listen) << "\",\"file\":\"" << cs[i].file << "\"}" << (i + 1 < cs.size() ? ",\n" : "\n");
    }
    js << "]\n}\n";
    std::ofstream (root / "manifest.json") << js.str();
    std::printf ("wrote listening test to %s (%zu pairs, %d preset clips, %zu checks)\n", dir, pairs.size(), k, cs.size());
    return 0;
}

// ------------------------------------------------------------------------------------------------ --golden
// Regression pack: every factory preset on the reference riff plus held E1 / A2 notes (48 kHz, block 256, 32-bit float).
// CSV: FNV-1a 64 hash of the float samples (bit-exact identity), peak, short-term max, early (0-50 ms) peak,
// 50-300 ms RMS, sub (< 120 Hz) fraction, crest. With a directory argument the riffs are also written as float WAV.
static uint64_t fnv (const std::vector<float>& x, uint64_t h = 1469598103934665603ull)
{
    for (float v : x) { uint32_t b; std::memcpy (&b, &v, 4); for (int i = 0; i < 4; ++i) { h ^= (b >> (8 * i)) & 0xffu; h *= 1099511628211ull; } }
    return h;
}
static bool writeWavF32 (const std::string& path, const std::vector<float>& x, double fs)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return false;
    const uint32_t n = (uint32_t) x.size(), sr = (uint32_t) fs, bytes = n * 4;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (3); u16 (1); u32 (sr); u32 (sr * 4); u16 (4); u16 (32); std::fwrite ("data", 1, 4, f); u32 (bytes);
    std::fwrite (x.data(), 4, n, f); std::fclose (f); return true;
}
static double subFractionDb (const std::vector<float>& x, double fs)
{
    double a = std::exp (-kTwoPi * 120.0 / fs), z[4] {}, lo = 0, tot = 0;
    for (float v : x) { double y = v; for (auto& s : z) { s = y + a * (s - y); y = s; } lo += y * y; tot += (double) v * v; }
    return 10 * std::log10 (std::max (lo, 1e-30) / std::max (tot, 1e-30));
}
static int golden (const char* dir, bool legacy040 = false)
{
    const auto all = makeFactoryPresets (legacy040);   // legacy: the 0.4.0 library as an old project stores it
    if (dir) fs::create_directories (dir);
    std::printf ("preset,engine_gen,hash_riff,hash_e1,hash_a2,peak_db,stmax_db,early_peak_db,rms_50_300_db,sub_frac_db,crest_db,e1_rms_db,a2_rms_db\n");
    for (const auto& pr : all)
    {
        const auto r = xt::renderPhrase (pr.patch, riff(), 48000, kRiffSeconds);
        const auto e1 = xt::renderPhrase (pr.patch, { { 0.0, 1.0, 28, 1.0f } }, 48000, 1.5);
        const auto a2 = xt::renderPhrase (pr.patch, { { 0.0, 1.0, 45, 1.0f } }, 48000, 1.5);
        double ep = 0; for (size_t i = 0; i < 2400; ++i) ep = std::max (ep, (double) std::abs (r.l[i]));
        const double pk = peakDb (r.l);
        std::printf ("%s,%d,%016llx,%016llx,%016llx,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", pr.name.c_str(), generatorTag (pr.patch),
                     (unsigned long long) fnv (r.l), (unsigned long long) fnv (e1.l), (unsigned long long) fnv (a2.l), pk, shortTermMaxDb (r),
                     20 * std::log10 (std::max (ep, 1e-20)), rmsDb (e1.l, 2400, 14400), subFractionDb (r.l, 48000), pk - rmsDb (r.l, 0, r.l.size()),
                     rmsDb (e1.l, 0, e1.l.size()), rmsDb (a2.l, 0, a2.l.size()));
        if (dir) writeWavF32 ((fs::path (dir) / ("riff_" + slug (pr.name) + ".wav")).string(), r.l, 48000);
    }
    return 0;
}

// ------------------------------------------------------------------------------------------------ render pack
int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--level") return level();
    if (argc > 1 && std::string (argv[1]) == "--character") return character();
    if (argc > 1 && std::string (argv[1]) == "--alias") return alias();
    if (argc > 2 && std::string (argv[1]) == "--listentest") return listenTest (argv[2]);
    if (argc > 2 && std::string (argv[1]) == "--listen") return listen (argv[2], argc > 3 && std::string (argv[3]) == "subset");
    if (argc > 1 && std::string (argv[1]) == "--golden") return golden (argc > 2 ? argv[2] : nullptr);
    if (argc > 1 && std::string (argv[1]) == "--golden-legacy") return golden (nullptr, true);   // 0.5.1: old projects' sound
    if (argc > 1 && std::string (argv[1]) == "--crossover") return crossover();
    if (argc > 1 && std::string (argv[1]) == "--sensing") return sensing();
    const fs::path out = argc > 1 ? argv[1] : "audio_tests";
    fs::create_directories (out / "renders");
    const auto presets = makeFactoryPresets();
    std::ofstream md (out / "RENDER_REPORT.md");
    md << std::fixed << std::setprecision (2);
    md << "# VANTA render report (generated by `xrender`)\n\n"
          "Build: `" << X_BUILD_ID << "`. Engine: VANTA (one engine). Block size 256 with sample-accurate event splits; 24-bit WAV; "
          "contact-noise seeds are deterministic (per voice and strike number), so every file is bit-reproducible from this report.\n\n";

    // ---- 1. riff per preset at 48 kHz (all qualities for the first preset)
    md << "## 1. Riff per preset (48 kHz)\n\nRiff: E1 x2 (v 1.0 / 0.55), E2, E1, G1 (held), A1 x2 (v 0.85 / 0.5), B1 -> D2 (overlap), long E1.\n\n"
          "| preset | quality | peak dBFS | short-term max dBFS | crest (peak - st) dB | file |\n|---|---|---|---|---|---|\n";
    for (const auto& pr : presets)
        for (auto q : { Quality::eco, Quality::normal, Quality::high })
        {
            if (q != pr.patch.quality && pr.name != "Foundation") continue;
            Patch p = pr.patch; p.quality = q;
            const auto s = xt::renderPhrase (p, riff(), 48000, kRiffSeconds);
            const std::string file = "riff_" + slug (pr.name) + "_" + slug (qName (q)) + ".wav";
            xt::writeWav24 ((out / "renders" / file).string(), s);
            const double pk = peakDb (s.l), st = shortTermMaxDb (s);
            md << "| " << pr.name << " | " << qName (q) << " | " << pk << " | " << st << " | " << pk - st << " | `" << file << "` |\n";
        }
    md << "\nPreset settings (source of truth: `Source/Engine/FactoryPresets.h`):\n\n";
    for (const auto& pr : presets) { md << "- **" << pr.name << "** (" << pr.category << "): "; patchLine (md, pr.patch); md << "\n"; }

    // ---- 2. note x velocity matrix (measurements; held 1 s notes, default preset), all rates
    md << "\n## 2. Note x velocity matrix (Foundation, held 1.0 s, Normal)\n\n"
          "fund = fundamental level at 0.1 s (dBFS); RMS over 1 s; crest = peak - RMS; centroid of the first 170 ms; upper = energy above 1 kHz re total (first 170 ms); "
          "T60 = fundamental decay measured 0.25 -> 0.75 s.\n\n";
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        md << std::setprecision (2) << "### " << (int) fs << " Hz\n\n| note | vel | peak | RMS | crest | fund | centroid Hz | upper dB | T60 s |\n|---|---|---|---|---|---|---|---|---|\n";
        for (int note : { 23, 28, 35, 40, 47, 52, 59, 64 })
            for (float v : { 0.3f, 0.65f, 1.0f })
            {
                if (fs != 48000.0 && v != 0.65f) continue;
                const auto s = xt::renderPhrase (presets[(size_t) presetIndex (presets, "Foundation")].patch, { { 0.0, 1.0, note, v } }, fs, 1.0);
                const double pk = peakDb (s.l), r = rmsDb (s.l, 0, s.l.size());
                md << "| " << note << " | " << v << " | " << pk << " | " << r << " | " << pk - r << " | " << toneDb (s.l, (size_t) (0.1 * fs), (size_t) (4096.0 * fs / 48000.0), fs, noteToHz (note))
                   << " | " << std::setprecision (0) << centroidHz (s.l, 0, fs > 50000 ? 16384 : 8192, fs) << std::setprecision (2) << " | " << bandShareDb (s.l, 0, fs > 50000 ? 16384 : 8192, fs, 1000)
                   << " | " << fundT60 (s.l, fs, noteToHz (note)) << " |\n";
            }
        md << "\n";
    }

    // ---- 3. articulation and behaviour files (48 kHz)
    md << "## 3. Behaviour renders (48 kHz, Foundation unless stated)\n\n| file | what | measurement |\n|---|---|---|\n";
    auto write = [&] (const std::string& file, const Patch& p, const std::vector<xt::Note>& n, double secs, const std::string& what, std::function<std::string (const xt::Stereo&)> meas)
    {
        const auto s = xt::renderPhrase (p, n, 48000, secs);
        xt::writeWav24 ((out / "renders" / file).string(), s);
        md << "| `" << file << "` | " << what << " | " << meas (s) << " |\n";
    };
    const Patch base = presets[(size_t) presetIndex (presets, "Foundation")].patch;
    write ("repeat_overlap_a1.wav", base, { { 0.0, 0.2, 33, 1.0f }, { 0.25, 0.45, 33, 0.7f }, { 0.5, 0.7, 33, 0.85f }, { 0.75, 2.5, 33, 0.6f } }, 3.0,
           "repeated A1, each strike a new layer, old tails ring on", [] (const xt::Stereo& s) { return "peak " + std::to_string (peakDb (s.l)).substr (0, 6) + " dBFS"; });
    write ("fast_sequence.wav", base, { { 0.0, 0.1, 28, 0.9f }, { 0.1, 0.2, 31, 0.7f }, { 0.2, 0.3, 33, 0.8f }, { 0.3, 0.4, 35, 0.6f }, { 0.4, 0.5, 40, 1.0f }, { 0.5, 0.6, 35, 0.6f }, { 0.6, 1.4, 28, 0.9f } }, 2.0,
           "16th notes at 150 BPM, mono fret changes", [] (const xt::Stereo& s) { return "peak " + std::to_string (peakDb (s.l)).substr (0, 6) + " dBFS"; });
    { Patch p = presets[(size_t) presetIndex (presets, "Fretless Glide")].patch; write ("slide_fretless.wav", p, { { 0.0, 0.8, 28, 0.9f }, { 0.6, 1.6, 40, 0.9f }, { 1.4, 2.6, 35, 0.9f } }, 3.2, "legato slides (Fretless Glide)", [] (const xt::Stereo&) { return std::string ("-"); }); }
    for (float pl : { 0.06f, 0.15f, 0.23f, 0.35f, 0.5f })
    {
        Patch p = base; p.vt.pluck = pl;
        std::ostringstream f; f << "pluck_" << (int) (pl * 100) << ".wav";
        write (f.str(), p, { { 0.0, 1.0, 33, 0.9f } }, 1.2, "pluck position " + std::to_string ((int) (pl * 100)) + " %",
               [] (const xt::Stereo& s) { std::ostringstream o; o << std::fixed << std::setprecision (2) << "RMS " << rmsDb (s.l, 0, s.l.size()) << " dB, centroid " << std::setprecision (0) << centroidHz (s.l, 0, 8192, 48000) << " Hz"; return o.str(); });
    }
    for (float q : { 0.04f, 0.1f, 0.155f, 0.25f, 0.35f })
    {
        Patch p = base; p.vt.pickup = q;
        std::ostringstream f; f << "pickup_" << (int) (q * 1000) << ".wav";
        write (f.str(), p, { { 0.0, 1.0, 33, 0.9f } }, 1.2, "pickup position " + std::to_string (q).substr (0, 5),
               [] (const xt::Stereo& s) { std::ostringstream o; o << std::fixed << std::setprecision (2) << "RMS " << rmsDb (s.l, 0, s.l.size()) << " dB, centroid " << std::setprecision (0) << centroidHz (s.l, 0, 8192, 48000) << " Hz"; return o.str(); });
    }
    for (float d : { 0.0f, 12.0f, 24.0f, 36.0f })
    {
        Patch p = base; p.vt.driveDb = d;
        std::ostringstream f; f << "drive_" << (int) d << "db.wav";
        write (f.str(), p, { { 0.0, 1.0, 28, 1.0f }, { 1.2, 2.2, 40, 1.0f } }, 2.5, "drive " + std::to_string ((int) d) + " dB (E1, E2)",
               [] (const xt::Stereo& s) { std::ostringstream o; o << std::fixed << std::setprecision (2) << "E1 fundamental " << toneDb (s.l, 4800, 16384, 48000, noteToHz (28)) << " dBFS, share > 1.5 kHz " << bandShareDb (s.l, 4800, 16384, 48000, 1500) << " dB"; return o.str(); });
    }
    for (float v : { 0.2f, 0.5f, 0.8f, 1.0f })
    {
        std::ostringstream f; f << "velocity_" << (int) (v * 100) << ".wav";
        write (f.str(), base, { { 0.0, 1.0, 33, v } }, 1.2, "velocity " + std::to_string (v).substr (0, 4),
               [] (const xt::Stereo& s) { std::ostringstream o; o << std::fixed << std::setprecision (2) << "RMS " << rmsDb (s.l, 0, s.l.size()) << " dB, upper (>1 kHz) " << bandShareDb (s.l, 0, 4096, 48000, 1000) << " dB"; return o.str(); });
    }
    {
        Patch p = base;
        std::vector<xt::Note> n { { 0.0, 2.0, 33, 0.9f } };
        write ("bend_reference.wav", p, n, 2.2, "held A1 (bend test reference; bends are covered by xtests 3.4)", [] (const xt::Stereo&) { return std::string ("-"); });
    }
    // ---- 4. aliasing table (spec 10.4)
    md << "\n## 4. Aliasing (A4 440 Hz, bright strike, 24 dB drive, harmonic-to-alias ratio 20 Hz - 20 kHz)\n\n| quality | 48 kHz | 44.1 kHz |\n|---|---|---|\n";
    for (auto q : { Quality::eco, Quality::normal, Quality::high })
    {
        Patch p = base; p.internal.tension = false; p.internal.noise = false; p.vt.stiffness = 0; p.vt.driveDb = 24; p.vt.contact = 1; p.vt.pluck = 0.06f;
        p.vt.pickup = 0.06f; p.vt.strike = 0.6f; p.vt.sustainS = 8; p.vt.damping = 0; p.vt.settle = 0; p.quality = q;
        md << "| " << qName (q);
        for (double fs : { 48000.0, 44100.0 })
        {
            const auto s = xt::renderPhrase (p, { { 0.0, 2.0, 69, 1.0f } }, fs, 2.0);
            md << " | " << xt::harmonicToAliasDb (s.l, (size_t) (0.5 * fs), fs, noteToHz (69));
        }
        md << " |\n";
    }
    std::printf ("wrote %s\n", (out / "RENDER_REPORT.md").string().c_str());
    return 0;
}
