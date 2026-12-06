#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cstdint>

/** DSP von FH Trance Gate - ohne JUCE-Processor, damit der Test ihn direkt messen kann.
    Schritt-Muster (1..16 Schritte) im Songtempo: Die Position kommt pro Block vom Host (PPQ, BPM) und wird im
    Block sampelgenau weitergezählt. Läuft der Host nicht, läuft das Muster frei im Host-Tempo (sonst 120 BPM).
    Hüllkurve je Schritt: Attack, Decay, Sustain, Release (linear). Jeder eingeschaltete Schritt startet neu;
    bei Sustain 100 % bleiben aufeinanderfolgende Schritte offen (wie 1.0.0).
    Swing verschiebt jeden zweiten Schritt (50 % = gerade). Nur eine Verstärkung pro Sample: Latenz 0. */
class TranceGateDsp
{
public:
    static constexpr int numSteps = 16;

    struct Settings
    {
        uint32_t pattern = 0xB5B5;   // Bit k = Schritt k an
        int length = numSteps;       // Schritte im Muster, 1..16
        double stepBeats = 0.25;     // Schrittlänge in Vierteln (1/16 = 0,25)
        float swing = 0.5f;          // 0,1..0,9: Anteil des ersten Schritts an einem Schrittpaar
        float attackMs = 3.0f;
        float decayMs = 100.0f;
        float sustain = 1.0f;        // 0..1
        float releaseMs = 20.0f;
        float mix = 1.0f;            // 0..1: 0 = kein Gate, 1 = aus-Schritte ganz stumm
        float attackCurve = 0.0f;    // -1..1: 0 linear, + schnell an und weich oben (exponentiell), - langsam an
        float releaseCurve = 0.0f;   // -1..1: 0 linear, + schnell runter und weich auslaufend, - erst langsam
    };

    /** Kurvenform: Pegel = shape (linearer Fortschritt, k) mit shape (x, k) = (1 - e^(-k x)) / (1 - e^(-k)).
        k > 0 rund nach oben, k < 0 rund nach unten, k = 0 linear; die Steigung bleibt endlich (kein Knackser).
        Attack k = 6 x Kurve, Release k = -6 x Kurve (+ = steil oben, weich auslaufend). */
    static float attackK (float curve) noexcept  { return 6.0f * juce::jlimit (-1.0f, 1.0f, curve); }
    static float releaseK (float curve) noexcept { return -6.0f * juce::jlimit (-1.0f, 1.0f, curve); }
    static float shape (float x, float k) noexcept
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        return std::abs (k) < 1.0e-4f ? x : (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k));
    }
    static float inverseShape (float y, float k) noexcept
    {
        y = juce::jlimit (0.0f, 1.0f, y);
        return std::abs (k) < 1.0e-4f ? y : juce::jlimit (0.0f, 1.0f, -std::log (1.0f - y * (1.0f - std::exp (-k))) / k);
    }

    struct Transport
    {
        bool playing = false;       // Host spielt und liefert eine Position
        double ppq = 0.0;           // Position am Blockanfang in Vierteln
        double bpm = 0.0;           // 0 = unbekannt (dann 120)
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Verarbeitet den Block an Ort und Stelle. */
    void process (juce::AudioBuffer<float>&, const Settings&, const Transport&);

    /** Aktueller Schritt im Muster (für die Anzeige), -1 vor dem ersten Block. */
    int getCurrentStep() const noexcept { return currentStep.load(); }

    /** Fortlaufender Schritt (ohne Musterlänge) an einer Position, mit Swing: im Schrittpaar dauert der erste
        Schritt swing x 2 Schritte. */
    static long long globalStepAt (double ppq, double stepBeats, float swing) noexcept
    {
        const double pairs = ppq / (2.0 * stepBeats) + 1.0e-9;   // Rundungsfehler an der Grenze zählen zum neuen Schritt
        const double pair = std::floor (pairs);
        return (long long) pair * 2 + ((pairs - pair) >= (double) juce::jlimit (0.1f, 0.9f, swing) ? 1 : 0);
    }

    static int stepAt (double ppq, double stepBeats, int length = numSteps, float swing = 0.5f) noexcept
    {
        const long long k = globalStepAt (ppq, stepBeats, swing);
        const int n = juce::jlimit (1, numSteps, length);
        return (int) (((k % n) + n) % n);
    }

private:
    enum class Stage { attack, decay, sustain, release };

    double sampleRate = 44100.0, freePosition = 0.0;
    float envelope = 0.0f;           // ausgegebener Pegel
    float linear = 0.0f;             // linearer Fortschritt der laufenden Stufe (Pegel = shape (linear, k))
    Stage stage = Stage::release;
    long long lastGlobalStep = -1;
    juce::SmoothedValue<float> mix { 1.0f };
    std::atomic<int> currentStep { -1 };
};
