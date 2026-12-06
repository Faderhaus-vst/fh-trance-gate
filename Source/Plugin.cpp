#include "PbPlugin.h"
#include "TranceGateDsp.h"

using namespace juce;

namespace
{
    constexpr int numPatterns = 8;
    // Muster 1 = Muster von 1.0.0 (liegt in den Parametern step1..step16), 2..8 als Vorlagen
    constexpr uint32_t defaultPatterns[numPatterns] = { 0xB5B5, 0x5555, 0xEEEE, 0x9249, 0x3333, 0x7F7F, 0x0F0F, 0xDB6D };
    const StringArray rateNames { "1/4", "1/8", "1/16", "1/32", "1/8 T", "1/16 T" };
    constexpr double rateBeats[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };

    String stepId (int k) { return "step" + String (k + 1); }
    Identifier patternProperty (int index) { return Identifier ("pattern" + String (index + 1)); }
}

/** FH Trance Gate: 8 umschaltbare Muster mit 1..16 Schritten (Ring in der Anzeige), Takt, Swing,
    Hüllkurve (Attack, Decay, Sustain, Release) und Mix - im Songtempo, ohne Latenz. */
class TranceGateProcessor : public pb::Processor
{
public:
    TranceGateProcessor() : pb::Processor (createLayout())
    {
        for (int i = 0; i < numPatterns; ++i)
            patterns[(size_t) i] = defaultPatterns[i];
    }

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::choiceParam ("rate", "param.rate", rateNames, 2));
        layout.add (pb::msParam ("attack", "param.attack", 0.5f, 100.0f, 3.0f));
        layout.add (pb::msParam ("release", "param.release", 1.0f, 500.0f, 20.0f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        for (int k = 0; k < TranceGateDsp::numSteps; ++k)
            layout.add (pb::boolParam (stepId (k), "param." + stepId (k), ((defaultPatterns[0] >> k) & 1u) != 0));
        // ab 1.1.0 hinten angehängt; Standardwerte = Verhalten von 1.0.0 (Muster 1, 16 Schritte, Sustain 100 %, kein Swing)
        layout.add (pb::msParam ("decay", "param.decay", 1.0f, 1000.0f, 100.0f));
        layout.add (pb::percentParam ("sustain", "param.sustain", 1.0f));
        layout.add (pb::floatParam ("swing", "param.swing", 10.0f, 90.0f, 50.0f, "%", 0.0f, 0));
        // Schritte: ganze Zahlen (Raster 1), damit Regler und Host keine Kommazahlen zeigen
        layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
            ParameterID { "length", 1 }, "param.length", NormalisableRange<float> (1.0f, 16.0f, 1.0f), 16.0f,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)); })
                .withValueFromStringFunction ([] (const String& t) { return (float) jlimit (1, 16, roundToInt (t.getFloatValue())); })));
        StringArray patternNames;
        for (int i = 0; i < numPatterns; ++i)
            patternNames.add (String (i + 1));
        layout.add (pb::choiceParam ("pattern", "param.pattern", patternNames, 0));
        // hinten angehängt: Kurvenform von Attack und Release (0 = linear wie bisher)
        layout.add (pb::floatParam ("attackCurve", "param.attackCurve", -100.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::floatParam ("releaseCurve", "param.releaseCurve", -100.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        return layout;
    }

    StringArray getEditorParameters() const override
    {
        return { "rate", "length", "swing", "attack", "attackCurve", "decay", "sustain", "release", "releaseCurve", "mix" };
    }
    Point<int> getEditorSize() const override { return { 1020, 420 }; }
    Colour getPluginColour() const override { return Colour (0xff3cc878); }   // Schema §4: Trance Gate
    std::unique_ptr<Component> createDisplay() override;

    /** Werks-Presets: Muster 1 mit eigenen Schritten (Bit k = Schritt k+1), Takt als Index
        (0 = 1/4, 1 = 1/8, 2 = 1/16, 3 = 1/32, 4 = 1/8 T, 5 = 1/16 T). Je Kategorie von zurückhaltend bis extrem. */
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        const auto preset = [] (const String& category, const String& name, uint32_t bits, std::vector<pb::Preset::Value> values)
        {
            for (int k = 0; k < TranceGateDsp::numSteps; ++k)
                if ((((bits >> k) & 1u) != 0) != (((defaultPatterns[0] >> k) & 1u) != 0))
                    values.emplace_back (stepId (k).toRawUTF8(), ((bits >> k) & 1u) != 0 ? 1.0f : 0.0f);
            return pb::Preset { category, name, std::move (values) };
        };

        return {
            preset ("Pads", "Pad sanft atmen",      0x5555, { { "rate", 1 }, { "attack", 20 }, { "decay", 250 }, { "sustain", 70 }, { "release", 150 }, { "mix", 50 } }),
            preset ("Pads", "Pad Achtel-Puls",      0xFFFF, { { "rate", 1 }, { "attack", 10 }, { "decay", 150 }, { "sustain", 40 }, { "release", 80 }, { "mix", 80 } }),
            preset ("Pads", "Pad zerhackt",         0xB5B5, { { "attack", 1 }, { "decay", 60 }, { "sustain", 20 }, { "release", 10 } }),

            preset ("Trance", "Trance leicht",      0xB5B5, { { "mix", 45 } }),
            preset ("Trance", "Trance klassisch",   0xDDDD, { { "attack", 3 }, { "decay", 100 }, { "release", 25 } }),
            preset ("Trance", "Trance Stakkato",    0xB5B5, { { "attack", 0.5f }, { "decay", 40 }, { "sustain", 0 }, { "release", 10 } }),

            preset ("Rhythmus", "Offbeat",          0x4444, { { "attack", 2 }, { "decay", 120 }, { "sustain", 50 }, { "release", 40 } }),
            preset ("Rhythmus", "Triolen",          0x06DB, { { "rate", 5 }, { "length", 12 }, { "attack", 2 }, { "decay", 80 }, { "sustain", 60 }, { "release", 20 } }),
            preset ("Rhythmus", "Swing-Gate",       0xFFFF, { { "swing", 64 }, { "attack", 2 }, { "decay", 70 }, { "sustain", 35 }, { "release", 20 } }),
            preset ("Rhythmus", "Stotter 32tel",    0x5555, { { "rate", 3 }, { "attack", 0.5f }, { "decay", 15 }, { "sustain", 0 }, { "release", 5 } }),

            preset ("Effekt", "Langsamer Einsatz",  0x5555, { { "rate", 1 }, { "attack", 80 }, { "decay", 300 }, { "release", 200 } }),
            preset ("Effekt", "Sidechain-Pumpe",    0xEEEE, { { "attack", 40 }, { "decay", 1000 }, { "release", 40 } }),
            preset ("Effekt", "Build-up Viertel", 0xFFFF, { { "rate", 0 }, { "attack", 3 }, { "decay", 150 }, { "sustain", 30 }, { "release", 60 } }),
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, currentSettings(), transport());
    }

    TranceGateDsp::Settings currentSettings() const
    {
        TranceGateDsp::Settings s;
        s.pattern = pattern (currentPattern());
        s.length = length();
        s.stepBeats = rateBeats[jlimit (0, rateNames.size() - 1, (int) param ("rate"))];
        s.swing = param ("swing") / 100.0f;
        s.attackMs = param ("attack");
        s.decayMs = param ("decay");
        s.sustain = param ("sustain");
        s.releaseMs = param ("release");
        s.mix = param ("mix");
        s.attackCurve = param ("attackCurve") / 100.0f;
        s.releaseCurve = param ("releaseCurve") / 100.0f;
        return s;
    }

    int currentPattern() const { return jlimit (0, numPatterns - 1, (int) param ("pattern")); }
    int length() const { return jlimit (1, TranceGateDsp::numSteps, roundToInt (param ("length"))); }

    /** Bits eines Musters: Muster 1 aus den Schritt-Parametern (wie 1.0.0), 2..8 aus dem Zustand. */
    uint32_t pattern (int index) const
    {
        if (index > 0)
            return patterns[(size_t) index].load();
        uint32_t bits = 0;
        for (int k = 0; k < TranceGateDsp::numSteps; ++k)
            if (param (stepId (k)) > 0.5f)
                bits |= 1u << k;
        return bits;
    }

    /** Schritt eines Musters setzen (Message-Thread, aus der Anzeige). */
    void setStep (int index, int k, bool on)
    {
        if (index == 0)
        {
            if (auto* p = params.getParameter (stepId (k)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (on ? 1.0f : 0.0f);
                p->endChangeGesture();
            }
            return;
        }
        auto bits = patterns[(size_t) index].load();
        bits = on ? (bits | (1u << k)) : (bits & ~(1u << k));
        patterns[(size_t) index] = bits;
        params.state.setProperty (patternProperty (index), (int) bits, nullptr);   // wird mit dem Projekt gespeichert
    }

    void selectPattern (int index)
    {
        if (auto* p = params.getParameter ("pattern"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
            p->endChangeGesture();
        }
    }

    void setStateInformation (const void* data, int sizeInBytes) override
    {
        pb::Processor::setStateInformation (data, sizeInBytes);
        for (int i = 1; i < numPatterns; ++i)
            patterns[(size_t) i] = (uint32_t) (int) params.state.getProperty (patternProperty (i), (int) defaultPatterns[i]);
    }

    TranceGateDsp dsp;

private:
    TranceGateDsp::Transport transport()
    {
        TranceGateDsp::Transport t;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                if (auto bpm = pos->getBpm())
                    t.bpm = *bpm;
                if (auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying())
                {
                    t.playing = true;
                    t.ppq = *ppq;
                }
            }
        return t;
    }

    std::array<std::atomic<uint32_t>, numPatterns> patterns;
};

/** Anzeige: das Muster als Ring (Schritte im Uhrzeigersinn, Swing verschiebt jeden zweiten), anklicken schaltet,
    Ziehen malt. Rechts die 8 Muster zum Umschalten und die Hüllkurve eines Schritts. Alu-Look (Schema §6.6). */
class TranceGateDisplay : public pb::Display, public SettableTooltipClient, private Timer
{
public:
    explicit TranceGateDisplay (TranceGateProcessor& p) : processor (p)
    {
        setTitle (pb::tr ("param.pattern"));
        pb::setTooltipKey (*this, "tip.display");
        startTimerHz (30);
    }

    void paintBackground (Graphics& g, Rectangle<float>, const ds::AluTheme& t, Colour) override
    {
        g.setFont (ds::alu::scaleFont());
        g.setColour (t.scale);
        g.drawText (pb::tr ("label.envelope"), envelopeLabel(), Justification::centredLeft);
    }

    void paintContent (Graphics& g, Rectangle<float>, const ds::AluTheme& t, Colour pc) override
    {
        const auto s = processor.currentSettings();
        const int len = s.length, current = processor.currentPattern(), playing = processor.dsp.getCurrentStep();

        // Ring: an = pc mit Glow, aus = ledOff; laufender Schritt aufgehellt
        const auto ring = ringArea();
        const float rOut = ring.getWidth() * 0.5f, inner = innerRatio();
        const auto c = ring.getCentre();
        Path onSegments, offSegments, playingSegment;
        for (int k = 0; k < len; ++k)
        {
            const auto [a0, a1] = stepAngles (k, len, s.swing);
            const float gap = jmin (0.056f, (a1 - a0) * 0.2f);
            Path seg;
            seg.addPieSegment (ring, a0 + gap * 0.5f, a1 - gap * 0.5f, inner);
            const bool on = ((s.pattern >> k) & 1u) != 0;
            (on ? onSegments : offSegments).addPath (seg);
            if (k == playing)
                playingSegment = seg;
        }
        g.setColour (t.ledOff);
        g.fillPath (offSegments);
        ds::alu::fillGlow (g, onSegments, pc.withAlpha (0.9f), 2.2f);
        if (! playingSegment.isEmpty())
        {
            g.setColour (t.readout.withAlpha (0.3f));   // laufender Schritt
            g.fillPath (playingSegment);
        }

        // Schrittnummern außen am Ring
        g.setFont (ds::alu::font (10.0f, ds::Weight::regular, true));
        g.setColour (t.scale);
        for (int k = 0; k < len; ++k)
        {
            const auto [a0, a1] = stepAngles (k, len, s.swing);
            const float mid = 0.5f * (a0 + a1), rText = rOut + 9.0f;
            g.drawText (String (k + 1), Rectangle<float> (c.x + rText * std::sin (mid) - 10.0f, c.y - rText * std::cos (mid) - 6.0f, 20.0f, 12.0f),
                        Justification::centred);
        }

        // Mitte: Muster groß, darunter die Schrittzahl
        g.setColour (t.readout);
        g.setFont (ds::alu::font (26.0f, ds::Weight::extraBold, true));
        g.drawText (String (current + 1), Rectangle<float> (c.x - 30.0f, c.y - 22.0f, 60.0f, 30.0f), Justification::centredBottom);
        g.setColour (t.scale);
        g.setFont (ds::alu::scaleFont());
        g.drawText (pb::tr ("label.steps", len), Rectangle<float> (c.x - 50.0f, c.y + 10.0f, 100.0f, 14.0f), Justification::centredTop);

        // Muster-Wahl: 2 x 4 Schaltflächen im Display mit Mini-Vorschau
        for (int i = 0; i < numPatterns; ++i)
        {
            const auto cell = patternCell (i);
            const bool selected = i == current;
            g.setColour (selected ? t.cellFillOn : t.cellFill);
            g.fillRoundedRectangle (cell, 5.0f);
            g.setColour (selected ? pc : t.gridStrong);
            const float border = selected ? 1.5f : 1.0f;
            g.drawRoundedRectangle (cell.reduced (border * 0.5f), 5.0f, border);

            g.setColour (selected ? pc : t.scale);
            g.setFont (ds::alu::font (11.0f, ds::Weight::semiBold, true));
            g.drawText (String (i + 1), Rectangle<float> (cell.getX() + 7.0f, cell.getY() + 3.0f, 30.0f, 13.0f), Justification::centredLeft);

            const auto bits = processor.pattern (i);
            const float sw = (cell.getWidth() - 14.0f) / (float) TranceGateDsp::numSteps;
            Path onBars, offBars;
            for (int k = 0; k < TranceGateDsp::numSteps; ++k)
            {
                const bool on = ((bits >> k) & 1u) != 0 && k < len;
                (on ? onBars : offBars).addRoundedRectangle (cell.getX() + 7.0f + sw * (float) k, cell.getY() + 21.0f, sw - 1.5f, 8.0f, 1.0f);
            }
            g.setColour (t.ledOff);
            g.fillPath (offBars);
            g.setColour (pc.withAlpha (selected ? 1.0f : 0.7f));
            g.fillPath (onBars);
        }

        // Hüllkurve eines Schritts (Attack, Decay auf Sustain, Release nach dem Schritt)
        const auto env = envelopeArea();
        const double bpm = 120.0;
        const float stepMs = (float) (s.stepBeats * 60000.0 / bpm);
        const float total = stepMs + s.releaseMs;
        auto xFor = [&] (float ms) { return env.getX() + env.getWidth() * jmin (1.0f, ms / total); };
        auto yFor = [&] (float level) { return env.getBottom() - env.getHeight() * level; };
        const float a = jmin (s.attackMs, stepMs), d = jmin (s.decayMs, stepMs - a);
        const float levelAtEnd = d < s.decayMs ? 1.0f - (1.0f - s.sustain) * d / jmax (1.0f, s.decayMs) : s.sustain;
        // Attack und Release mit Kurvenform wie im DSP
        const float kA = TranceGateDsp::attackK (s.attackCurve), kR = TranceGateDsp::releaseK (s.releaseCurve);
        constexpr int segments = 32;
        Path curve;
        curve.startNewSubPath (xFor (0.0f), yFor (0.0f));
        for (int i = 1; i <= segments; ++i)
        {
            const float x = (float) i / segments;
            curve.lineTo (xFor (a * x), yFor (TranceGateDsp::shape (x, kA)));
        }
        curve.lineTo (xFor (a + d), yFor (levelAtEnd));
        curve.lineTo (xFor (stepMs), yFor (levelAtEnd));
        const float linStart = TranceGateDsp::inverseShape (levelAtEnd, kR);
        for (int i = 1; i <= segments; ++i)
        {
            const float lin = linStart * (1.0f - (float) i / segments);
            curve.lineTo (xFor (stepMs + s.releaseMs * (linStart - lin)), yFor (TranceGateDsp::shape (lin, kR)));
        }

        g.setColour (t.gridStrong);
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine ({ xFor (stepMs), yFor (levelAtEnd), xFor (stepMs), env.getBottom() }, dash, 2, 1.0f);

        Path fill (curve);
        fill.closeSubPath();
        g.setColour (pc.withAlpha (0.15f));
        g.fillPath (fill);
        ds::alu::strokeGlow (g, curve, pc, 2.0f, 2.2f);
    }

    void mouseDown (const MouseEvent& e) override
    {
        for (int i = 0; i < numPatterns; ++i)
            if (patternCell (i).contains (e.position))
            {
                processor.selectPattern (i);
                repaint();
                return;
            }

        const int k = stepAt (e.position);
        if (k < 0)
            return;
        const int index = processor.currentPattern();
        paintValue = ((processor.pattern (index) >> k) & 1u) == 0;   // Klick schaltet um; Ziehen malt denselben Zustand
        processor.setStep (index, k, paintValue);
        lastPainted = k;
        repaint();
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (lastPainted < 0)
            return;
        const int k = stepAt (e.position);
        if (k >= 0 && k != lastPainted)
        {
            processor.setStep (processor.currentPattern(), k, paintValue);
            lastPainted = k;
            repaint();
        }
    }

    void mouseUp (const MouseEvent&) override { lastPainted = -1; }

private:
    static constexpr float ringWidth = 22.0f, cellH = 36.0f, cellGap = 8.0f;

    /** Ring links: Durchmesser = Höhe - 28 (Platz für die Nummern), Mitte 6 px rechts von der halben Höhe. */
    Rectangle<float> ringArea() const
    {
        const auto well = wellArea();
        const float size = well.getHeight() - 28.0f;
        return Rectangle<float> (size, size).withCentre ({ well.getX() + well.getHeight() * 0.5f + 6.0f, well.getCentreY() });
    }

    float innerRatio() const
    {
        const float r = ringArea().getWidth() * 0.5f;
        return jmax (0.3f, (r - ringWidth) / r);
    }

    Rectangle<float> sidePanel() const
    {
        const auto well = wellArea();
        return well.withLeft (ringArea().getRight() + 30.0f).withTrimmedRight (12.0f);
    }

    Rectangle<float> patternCell (int i) const
    {
        const auto panel = sidePanel();
        const float w = (panel.getWidth() - 3.0f * cellGap) / 4.0f;
        return { panel.getX() + (float) (i % 4) * (w + cellGap), panel.getY() + 8.0f + (float) (i / 4) * (cellH + cellGap), w, cellH };
    }

    Rectangle<float> envelopeLabel() const
    {
        const auto panel = sidePanel();
        return { panel.getX(), panel.getY() + 8.0f + 2.0f * (cellH + cellGap), panel.getWidth(), 13.0f };
    }

    Rectangle<float> envelopeArea() const
    {
        const auto label = envelopeLabel();
        return sidePanel().withTop (label.getBottom() + 6.0f).withTrimmedBottom (8.0f).reduced (1.0f, 0.0f);
    }

    /** Winkel (JUCE: 0 = oben, im Uhrzeigersinn) von Anfang und Ende eines Schritts, mit Swing. */
    static std::pair<float, float> stepAngles (int k, int len, float swing)
    {
        auto startOf = [&] (int step) { return (float) (step / 2) * 2.0f + (step % 2 == 1 ? 2.0f * swing : 0.0f); };
        const float end = k + 1 >= len ? (float) len : startOf (k + 1);
        constexpr float twoPi = MathConstants<float>::twoPi;
        return { twoPi * startOf (k) / (float) len, twoPi * jmin (end, (float) len) / (float) len };
    }

    int stepAt (Point<float> p) const
    {
        const auto ring = ringArea();
        const auto c = ring.getCentre();
        const float dx = p.x - c.x, dy = p.y - c.y, r = std::sqrt (dx * dx + dy * dy);
        if (r < ring.getWidth() * 0.5f * innerRatio() - 8.0f || r > ring.getWidth() * 0.5f + 8.0f)
            return -1;
        float angle = std::atan2 (dx, -dy);
        if (angle < 0.0f)
            angle += MathConstants<float>::twoPi;
        const auto s = processor.currentSettings();
        for (int k = 0; k < s.length; ++k)
        {
            const auto [a0, a1] = stepAngles (k, s.length, s.swing);
            if (angle >= a0 && angle < a1)
                return k;
        }
        return -1;
    }

    void timerCallback() override { repaint(); }

    TranceGateProcessor& processor;
    bool paintValue = true;
    int lastPainted = -1;
};

std::unique_ptr<Component> TranceGateProcessor::createDisplay() { return std::make_unique<TranceGateDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TranceGateProcessor(); }
