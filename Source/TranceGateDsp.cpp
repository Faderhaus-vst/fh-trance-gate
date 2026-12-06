#include "TranceGateDsp.h"

void TranceGateDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    mix.reset (sr, 0.05);
    reset();
}

void TranceGateDsp::reset()
{
    freePosition = 0.0;
    envelope = 0.0f;
    linear = 0.0f;
    stage = Stage::release;
    lastGlobalStep = -1;
    currentStep = -1;
    mix.setCurrentAndTargetValue (mix.getTargetValue());
}

void TranceGateDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s, const Transport& t)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));

    const double bpm = t.bpm > 0.0 ? juce::jlimit (20.0, 999.0, t.bpm) : 120.0;
    const double beatsPerSample = bpm / 60.0 / sampleRate;
    const double stepBeats = juce::jmax (1.0 / 64.0, s.stepBeats);
    const int length = juce::jlimit (1, numSteps, s.length);
    const float swing = juce::jlimit (0.1f, 0.9f, s.swing);
    const float sustain = juce::jlimit (0.0f, 1.0f, s.sustain);

    // Läuft der Host, gilt seine Position; sonst frei weiterzählen
    const double start = t.playing ? t.ppq : freePosition;

    auto perSample = [&] (float ms) { return 1.0f / juce::jmax (1.0f, ms * 0.001f * (float) sampleRate); };
    const float attackStep = perSample (s.attackMs), decayStep = perSample (s.decayMs), releaseStep = perSample (s.releaseMs);
    const float kA = attackK (s.attackCurve), kR = releaseK (s.releaseCurve);

    int step = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const double position = start + i * beatsPerSample;   // nicht aufsummieren: keine wachsenden Rundungsfehler
        const long long global = globalStepAt (position, stepBeats, swing);
        step = (int) (((global % length) + length) % length);
        const bool open = ((s.pattern >> step) & 1u) != 0;

        // neuer Schritt: an -> Attack (vom aktuellen Pegel aus), aus -> Release. Der lineare Fortschritt wird so
        // gesetzt, dass die Kurve beim aktuellen Pegel weitermacht (kein Sprung beim Wechsel der Kurvenform)
        if (global != lastGlobalStep)
        {
            lastGlobalStep = global;
            stage = open ? Stage::attack : Stage::release;
            linear = inverseShape (envelope, open ? kA : kR);
        }

        switch (stage)
        {
            case Stage::attack:
                linear += attackStep;
                if (linear >= 1.0f) { linear = envelope = 1.0f; stage = Stage::decay; }
                else envelope = shape (linear, kA);
                break;
            case Stage::decay:
                envelope -= decayStep * (1.0f - sustain);
                if (envelope <= sustain) { envelope = sustain; stage = Stage::sustain; }
                break;
            case Stage::sustain:
                envelope += (sustain - envelope) * 0.001f;   // Sustain-Änderung gleitet
                break;
            case Stage::release:
                linear = juce::jmax (0.0f, linear - releaseStep);
                envelope = shape (linear, kR);
                break;
        }

        const float m = mix.getNextValue();
        const float gain = 1.0f - m + m * envelope;

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= gain;
    }

    freePosition = start + numSamples * beatsPerSample;
    currentStep = step;
}
