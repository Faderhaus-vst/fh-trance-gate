// FH Trance Gate: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.rate",         "Rate",      "Takt" },
        { "param.attack",       "Attack",    "Attack" },
        { "param.release",      "Release",   "Release" },
        { "param.mix",          "Mix",       "Mix" },
        { "param.decay",        "Decay",     "Decay" },
        { "param.sustain",      "Sustain",   "Sustain" },
        { "param.swing",        "Swing",     "Swing" },
        { "param.length",       "Steps",     "Schritte" },
        { "param.pattern",      "Pattern",   "Muster" },
        { "param.attackCurve",  "A Curve",   "A-Kurve" },
        { "param.releaseCurve", "R Curve",   "R-Kurve" },
        { "param.step1",      "Step 1",  "Schritt 1" },
        { "param.step2",      "Step 2",  "Schritt 2" },
        { "param.step3",      "Step 3",  "Schritt 3" },
        { "param.step4",      "Step 4",  "Schritt 4" },
        { "param.step5",      "Step 5",  "Schritt 5" },
        { "param.step6",      "Step 6",  "Schritt 6" },
        { "param.step7",      "Step 7",  "Schritt 7" },
        { "param.step8",      "Step 8",  "Schritt 8" },
        { "param.step9",      "Step 9",  "Schritt 9" },
        { "param.step10",     "Step 10", "Schritt 10" },
        { "param.step11",     "Step 11", "Schritt 11" },
        { "param.step12",     "Step 12", "Schritt 12" },
        { "param.step13",     "Step 13", "Schritt 13" },
        { "param.step14",     "Step 14", "Schritt 14" },
        { "param.step15",     "Step 15", "Schritt 15" },
        { "param.step16",     "Step 16", "Schritt 16" },

        // Anzeige
        { "label.envelope", "ENVELOPE PER STEP",  "HÜLLKURVE JE SCHRITT" },
        { "label.steps",    "{0} STEPS",          "{0} SCHRITTE" },
        { "tip.display",    "Click a step in the ring to switch it on/off - drag to paint. Right: switch patterns 1-8",
                            "Schritt im Ring anklicken schaltet ihn an/aus - Ziehen malt. Rechts: Muster 1-8 umschalten" },

        // Preset-Kategorien (Effekt kommt aus dem Kit)
        { "Rhythmus", "Rhythm", "Rhythmus" },

        // Werks-Presets
        { "Pad sanft atmen",   "Pad Gentle Breath",  "Pad sanft atmen" },
        { "Pad Achtel-Puls",   "Pad Eighth Pulse",   "Pad Achtel-Puls" },
        { "Pad zerhackt",      "Pad Chopped",        "Pad zerhackt" },
        { "Trance leicht",     "Trance Light",       "Trance leicht" },
        { "Trance klassisch",  "Trance Classic",     "Trance klassisch" },
        { "Trance Stakkato",   "Trance Staccato",    "Trance Stakkato" },
        { "Offbeat",           "Offbeat",            "Offbeat" },
        { "Triolen",           "Triplets",           "Triolen" },
        { "Swing-Gate",        "Swing Gate",         "Swing-Gate" },
        { "Stotter 32tel",     "Stutter 32nds",      "Stotter 32tel" },
        { "Langsamer Einsatz", "Slow Entry",         "Langsamer Einsatz" },
        { "Sidechain-Pumpe",   "Sidechain Pump",     "Sidechain-Pumpe" },
        { "Build-up Viertel",  "Build-up Quarters",  "Build-up Viertel" },
    };
    return table;
}
