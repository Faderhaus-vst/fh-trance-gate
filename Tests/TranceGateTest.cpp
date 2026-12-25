// Messprogramm für FH Trance Gate - läuft im Release-CI, Release nur wenn alles grün ist.
#include "TranceGateDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    /** Wie ein spielender Host: 512er-Blöcke, Position am Blockanfang aus Start-PPQ und Tempo. */
    void run (TranceGateDsp& dsp, Buffer& b, const TranceGateDsp::Settings& s, double startPpq, double bpm, bool playing = true)
    {
        for (int pos = 0; pos < b.getNumSamples(); pos += 512)
        {
            const int n = juce::jmin (512, b.getNumSamples() - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            TranceGateDsp::Transport t;
            t.playing = playing;
            t.bpm = playing ? bpm : 0.0;
            t.ppq = startPpq + pos * bpm / 60.0 / sr;
            dsp.process (view, s, t);
        }
    }

    Buffer dc (double seconds, float value = 1.0f)
    {
        auto b = silence (seconds, sr);
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill (b.getWritePointer (ch), value, b.getNumSamples());
        return b;
    }

    float mean (const Buffer& b, int start, int length)
    {
        double sum = 0.0;
        for (int i = start; i < start + length; ++i)
            sum += b.getSample (0, i);
        return (float) (sum / length);
    }

    TranceGateDsp::Settings sharp (uint32_t pattern)
    {
        TranceGateDsp::Settings s;
        s.pattern = pattern;
        s.attackMs = 1.0f;
        s.releaseMs = 1.0f;
        return s;
    }
}

int main()
{
    Report r ("FH Trance Gate");

    // 120 BPM, 1/16: ein Schritt = 6000 Samples. Muster an/aus/an/aus...
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = dc (1.0);
        run (dsp, x, sharp (0x5555), 0.0, 120.0);
        r.check (near (mean (x, 1000, 4000), 1.0f, 1.0e-4f) && near (mean (x, 7000, 4000), 0.0f, 1.0e-4f),
                 "120 BPM, 1/16: Schritt 1 offen (" + fmt (mean (x, 1000, 4000), 3) + "), Schritt 2 zu (" + fmt (mean (x, 7000, 4000), 3) + ")");
        r.check (near (x.getSample (0, 5999), 1.0f, 1.0e-4f) && x.getSample (0, 6000) < 1.0f && x.getSample (0, 6048) < 1.0e-3f,
                 "Schrittgrenze sampelgenau bei 6000, Release 1 ms (48 Samples) danach zu");
        r.check (near (x.getSample (0, 12000 + 48), 1.0f, 1.0e-3f) && x.getSample (0, 12000) < 0.05f,
                 "Schritt 3 öffnet bei 12000, Attack 1 ms");
    }

    // Folgt der Host-Position: Start bei PPQ 0,25 = Schritt 2 (zu)
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = dc (0.2);
        run (dsp, x, sharp (0x5555), 0.25, 120.0);
        r.check (peak (x, 0, 5000) < 1.0e-6f && near (mean (x, 7000, 2000), 1.0f, 1.0e-3f),
                 "Host-Position PPQ 0,25: beginnt in Schritt 2 (zu), Schritt 3 offen");
        r.check (dsp.getCurrentStep() == 2, "Anzeige meldet Schritt " + String (dsp.getCurrentStep() + 1) + " (soll 3)");
    }

    // Takt 1/8 bei 90 BPM: Schritt = 0,5 Viertel = 16000 Samples
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = dc (1.0);
        auto s = sharp (0x5555);
        s.stepBeats = 0.5;
        run (dsp, x, s, 0.0, 90.0);
        r.check (near (x.getSample (0, 15999), 1.0f, 1.0e-4f) && x.getSample (0, 16048) < 1.0e-3f,
                 "90 BPM, 1/8: Schrittgrenze bei Sample 16000");
    }

    // Mix 50 %: zu-Schritte auf halben Pegel
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x5555);
        s.mix = 0.5f;
        auto warm = dc (0.1);
        run (dsp, warm, s, 0.0, 120.0);   // Glättung einschwingen lassen
        auto x = dc (0.5);
        run (dsp, x, s, 0.0, 120.0);
        r.check (near (mean (x, 7000, 4000), 0.5f, 1.0e-3f), "Mix 50 %: zu-Schritt bei halbem Pegel (" + fmt (mean (x, 7000, 4000), 3) + ")");
    }

    // Host steht: läuft frei im Standardtempo 120 BPM weiter
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = dc (1.0);
        run (dsp, x, sharp (0x5555), 0.0, 120.0, false);
        r.check (near (mean (x, 1000, 4000), 1.0f, 1.0e-4f) && near (mean (x, 7000, 4000), 0.0f, 1.0e-4f),
                 "Host steht: Muster läuft frei mit 120 BPM");
    }

    // Latenz 0: offenes Gate lässt einen Impuls im selben Sample unverändert durch
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = impulse (4096, 1000);
        run (dsp, x, sharp (0xFFFF), 0.0, 120.0);
        r.check (indexOfPeak (x) == 1000 && near (x.getSample (0, 1000), 1.0f, 1.0e-6f), "Offen: Impuls unverändert, Latenz 0 Samples");
    }

    // Standard-Attack/Release: keine Knackser an den Schrittgrenzen
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        TranceGateDsp::Settings s;   // 3 ms / 20 ms
        auto x = sine (200.0, 2.0, sr, 0.5f);
        run (dsp, x, s, 0.0, 128.0);
        const float step = maxStep (x);
        r.check (step < 0.03f, "Attack 3 ms / Release 20 ms: ohne Sprung (größter Schritt " + fmt (step, 4) + ")");
    }

    // Laut, Stille
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 1);
        auto mono = noise (1.0, sr, 1.0f, 1);
        run (dsp, mono, {}, 0.0, 174.0);
        r.check (allFinite (mono) && peak (mono) <= 1.0f, "Mono, lautes Rauschen: gültig, nie lauter als der Eingang");

        auto quiet = silence (0.5, sr);
        run (dsp, quiet, {}, 0.0, 120.0);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    // Schrittzahl 3: Muster an/zu/zu wiederholt sich alle 3 Schritte (18000 Samples bei 120 BPM, 1/16)
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x0001);
        s.length = 3;
        auto x = dc (1.0);
        run (dsp, x, s, 0.0, 120.0);
        r.check (near (mean (x, 1000, 4000), 1.0f, 1.0e-4f) && near (mean (x, 7000, 10000), 0.0f, 1.0e-4f)
                     && near (mean (x, 19000, 4000), 1.0f, 1.0e-4f) && near (mean (x, 25000, 4000), 0.0f, 1.0e-4f),
                 "Schritte 3: Schritt 1 offen bei 0 und 18000 Samples, dazwischen zu");
    }

    // Swing 75 %: im Schrittpaar dauert der erste Schritt 1,5 Schritte (9000 Samples), der zweite 0,5
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x5555);
        s.swing = 0.75f;
        auto x = dc (0.5);
        run (dsp, x, s, 0.0, 120.0);
        r.check (near (x.getSample (0, 8999), 1.0f, 1.0e-4f) && x.getSample (0, 9100) < 1.0e-3f && near (x.getSample (0, 12100), 1.0f, 1.0e-3f),
                 "Swing 75 %: zweiter Schritt beginnt bei 9000 statt 6000, dritter wieder bei 12000");
        r.check (TranceGateDsp::stepAt (0.375, 0.25, 16, 0.75f) == 1 && TranceGateDsp::stepAt (0.374, 0.25, 16, 0.75f) == 0,
                 "Swing 75 %: Schrittgrenze bei 0,375 Vierteln");
    }

    // ADSR: Attack 1 ms, Decay 10 ms auf Sustain 25 %, Release 1 ms; jeder offene Schritt startet neu
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x0003);   // Schritt 1 und 2 offen
        s.decayMs = 10.0f;
        s.sustain = 0.25f;
        auto x = dc (0.5);
        run (dsp, x, s, 0.0, 120.0);
        r.check (near (x.getSample (0, 48), 1.0f, 0.02f), "ADSR: Spitze nach Attack (" + fmt (x.getSample (0, 48), 3) + ")");
        r.check (near (x.getSample (0, 48 + 240), 0.625f, 0.02f), "ADSR: halber Decay (" + fmt (x.getSample (0, 288), 3) + ", soll 0,625)");
        r.check (near (mean (x, 2000, 3000), 0.25f, 1.0e-3f), "ADSR: Sustain 25 % (" + fmt (mean (x, 2000, 3000), 3) + ")");
        r.check (near (x.getSample (0, 6000 + 48), 1.0f, 0.02f), "ADSR: Schritt 2 startet neu (" + fmt (x.getSample (0, 6048), 3) + ")");
        r.check (x.getSample (0, 12000 + 60) < 1.0e-3f, "ADSR: Schritt 3 zu, Release");
    }

    // Sustain 100 % (Standard): aufeinanderfolgende offene Schritte bleiben ohne Einbruch offen (wie 1.0.0)
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x0007);
        auto x = dc (0.5);
        run (dsp, x, s, 0.0, 120.0);
        float lowest = 1.0f;
        for (int i = 100; i < 17900; ++i)
            lowest = juce::jmin (lowest, x.getSample (0, i));
        r.check (lowest > 0.9999f, "Sustain 100 %: Schritte 1-3 durchgehend offen (kleinster Wert " + fmt (lowest, 4) + ")");
    }

    // Pegel mit Standardwerten wie FH Inspect (1 kHz, -18 dBFS, Host steht): Muster B5B5 = 10 von 16 Schritten offen
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = sine (1000.0, 4.0, sr, juce::Decibels::decibelsToGain (-18.0f));
        run (dsp, x, {}, 0.0, 120.0, false);
        const float gain = rmsDb (x, 0, -1) + 21.0103f;
        r.check (gain < 0.0f && gain > -4.0f, "Standardwerte: Pegel " + fmt (gain, 1) + " dB (Referenz -5,5 dB)");
    }

    // Kurvenform: Attack 10 ms / Release 10 ms; bei 0 linear, sonst Exponentialkurve mit endlicher Steigung
    for (float curve : { 0.0f, 1.0f, -1.0f })
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x0001);   // Schritt 1 offen (0..6000), dann zu
        s.attackMs = 10.0f;
        s.releaseMs = 10.0f;
        s.attackCurve = curve;
        s.releaseCurve = curve;
        auto x = dc (0.5);
        run (dsp, x, s, 0.0, 120.0);
        const float midAttack = x.getSample (0, 239), midRelease = x.getSample (0, 6000 + 239);
        const float wantA = TranceGateDsp::shape (0.5f, TranceGateDsp::attackK (curve)), wantR = TranceGateDsp::shape (0.5f, TranceGateDsp::releaseK (curve));
        r.check (near (midAttack, wantA, 0.01f) && near (midRelease, wantR, 0.01f),
                 "Kurve " + juce::String (juce::roundToInt (curve * 100)) + " %: halber Attack " + fmt (midAttack, 3) + " (soll " + fmt (wantA, 3)
                     + "), halber Release " + fmt (midRelease, 3) + " (soll " + fmt (wantR, 3) + ")");
        r.check (near (x.getSample (0, 480 + 10), 1.0f, 1.0e-4f) && x.getSample (0, 6000 + 490) < 1.0e-4f, "Kurve: Attack/Release-Zeit unverändert");
    }

    // Wechsel mitten im Attack auf Release (kurzer Schritt, lange Attack) mit verschiedenen Kurven: kein Sprung
    {
        TranceGateDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto s = sharp (0x5555);
        s.attackMs = 200.0f;     // länger als ein Schritt (125 ms): Release beginnt mitten im Attack
        s.releaseMs = 200.0f;
        s.attackCurve = 1.0f;
        s.releaseCurve = -1.0f;
        auto x = dc (1.0);
        run (dsp, x, s, 0.0, 120.0);
        float step = 0.0f;
        for (int i = 1; i < x.getNumSamples(); ++i)
            step = juce::jmax (step, std::abs (x.getSample (0, i) - x.getSample (0, i - 1)));
        r.check (step < 0.01f, "Kurven: Wechsel Attack -> Release mitten in der Rampe ohne Sprung (größter Schritt " + fmt (step, 4) + ")");
    }

    return r.finish();
}
