#include "PluginProcessor.h"

// Factory presets. Every preset starts from the defaults (lanes 2 off), then sets what it needs.
// Raising the Master plays the transition; Rise delays stagger the macros.
// Divisions for lfoDiv: 2 = 1 bar, 4 = 1/2, 7 = 1/4, 10 = 1/8, 11 = 1/8T, 13 = 1/16, 14 = 1/16T, 15 = 1/32.
// LFO targets: osc 1 Pitch 2 Level 3 Pan 4 Saw/Sq 5 PW 6 Detune 7 Width; noise 1 Level 2 Pan 3 Width; filter 1 Freq 2 Res 3 Drive 4 Mix.

const std::vector<SweepLabXLProcessor::FactoryPreset>& SweepLabXLProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> p {
        { "",        "Init" },
        { "Risers",  "Layered Riser" },
        { "Risers",  "Classic Riser (SweepLab)" },
        { "Risers",  "Layered Riser (auto-run 8 bars)" },
        { "Risers",  "Octave Stack" },
        { "Risers",  "Supersaw Wall" },
        { "Risers",  "Noise Riser" },
        { "Risers",  "Acid Scream Riser" },
        { "Risers",  "Tension Fifths" },
        { "Downers", "Classic Downer (SweepLab)" },
        { "Downers", "Octave-Split Downer" },
        { "Downers", "Power Down" },
        { "Downers", "Noise Fall" },
        { "Whooshes and Sweeps", "Two-Noise Whoosh" },
        { "Whooshes and Sweeps", "Fly-by" },
        { "Whooshes and Sweeps", "Band-pass Sweep" },
        { "Whooshes and Sweeps", "Reverse Swell" },
        { "Wobbles", "Wobble Build" },
        { "Wobbles", "Stereo Wobble Pair" },
        { "Wobbles", "Pan Spinner" },
        { "FX",      "Siren" },
        { "FX",      "Laser Drop (auto-run 1/2 bar)" },
        { "FX",      "Pad Bloom" },
        { "FX",      "Tremolo Build" } };
    return p;
}

void SweepLabXLProcessor::loadFactoryPreset (int index)
{
    resetToDefaults();
    auto set = [this] (const char* id, float v) { setParam (id, v); };
    auto mac = [this] (int k, const char* name, float rise, float fall = 0.0f, float start = 0.0f) { setMacro (k, name, rise, fall, start); };
    auto asg = [this] (const char* id, int k, float lo, float hi) { assignReal (id, k, lo, hi); };

    switch (index)
    {
        case 1: case 3:   // Layered Riser
            set ("o1_level", 0.7f); set ("o1f_freq", 250.0f); set ("o1f_res", 0.35f);
            set ("o2_on", 1.0f); set ("o2_blend", 0.6f); set ("o2_pitch", 12.0f); set ("o2_level", 0.45f); set ("o2_detune", 0.25f);
            set ("o2f_freq", 400.0f); set ("o2f_res", 0.3f);
            set ("n1_level", 0.65f); set ("n1f_freq", 300.0f); set ("n1f_res", 0.2f);
            set ("n1_lfoT1", 2.0f); set ("n1_lfoDiv", 10.0f);
            set ("n2_on", 1.0f); set ("n2_colour", 1.0f); set ("n2_level", 0.5f);
            set ("n2f_mode", 2.0f); set ("n2f_slope", 1.0f); set ("n2f_freq", 400.0f); set ("n2f_res", 0.5f);
            mac (0, "Noise open", 0);   asg ("n1f_freq", 0, 300, 14000); asg ("n2f_freq", 0, 400, 9000);
            mac (1, "Saws open", 2);    asg ("o1f_freq", 1, 250, 8000); asg ("o2f_freq", 1, 400, 10000);
            mac (2, "Pitch up", 4);     asg ("o1_pitch", 2, 0, 12); asg ("o2_pitch", 2, 12, 24);
            mac (3, "Spin", 4);         asg ("n1_lfoA1", 3, 0, 70); asg ("n1_width", 3, 1, 2); asg ("o1_detune", 3, 0.35f, 0.7f);
            if (index == 3) { set ("autoRun", 1.0f); set ("autoLen", 4.0f); }
            break;

        case 2:   // Classic Riser (same as SweepLab)
            set ("o1_level", 0.75f); set ("o1f_freq", 250.0f); set ("o1f_res", 0.35f);
            set ("n1_level", 0.7f); set ("n1f_freq", 300.0f); set ("n1f_res", 0.2f);
            set ("n1_lfoT1", 2.0f); set ("n1_lfoDiv", 10.0f);
            mac (0, "Noise open", 0);   asg ("n1f_freq", 0, 300, 14000);
            mac (1, "Saw open", 2);     asg ("o1f_freq", 1, 250, 8000);
            mac (2, "Pitch up", 4);     asg ("o1_pitch", 2, 0, 12);
            mac (3, "Spin", 4);         asg ("n1_lfoA1", 3, 0, 70); asg ("n1_width", 3, 1, 2);
            break;

        case 4:   // Octave Stack
            set ("o1_voices", 5.0f); set ("o1_level", 0.68f); set ("o1f_type", 0.0f); set ("o1f_freq", 300.0f); set ("o1f_res", 0.5f);
            set ("o2_on", 1.0f); set ("o2_voices", 5.0f); set ("o2_pitch", -12.0f); set ("o2_level", 0.45f);
            set ("o2f_type", 0.0f); set ("o2f_freq", 200.0f); set ("o2f_res", 0.5f);
            set ("n1_level", 0.5f); set ("n1f_freq", 500.0f);
            mac (0, "Filters", 0);      asg ("o1f_freq", 0, 300, 9000); asg ("o2f_freq", 0, 200, 4000);
            mac (1, "Up an octave", 4); asg ("o1_pitch", 1, 0, 12); asg ("o2_pitch", 1, -12, 0);
            mac (2, "Noise", 2);        asg ("n1f_freq", 2, 500, 16000); asg ("n1_level", 2, 0.3f, 0.8f);
            mac (3, "Resonance", 6);    asg ("o1f_res", 3, 0.5f, 0.8f); asg ("o2f_res", 3, 0.5f, 0.75f);
            break;

        case 5:   // Supersaw Wall
            set ("o1_voices", 16.0f); set ("o1_level", 0.7f); set ("o1f_freq", 400.0f);
            set ("o2_on", 1.0f); set ("o2_voices", 16.0f); set ("o2_pitch", 7.0f); set ("o2_level", 0.55f); set ("o2f_freq", 400.0f);
            set ("n1_colour", 1.0f); set ("n1_level", 0.4f); set ("n1f_mode", 1.0f); set ("n1f_freq", 2000.0f);
            mac (0, "Open", 0);         asg ("o1f_freq", 0, 400, 12000); asg ("o2f_freq", 0, 400, 12000);
            mac (1, "Detune", 0);       asg ("o1_detune", 1, 0.15f, 0.8f); asg ("o2_detune", 1, 0.15f, 0.8f);
            mac (2, "Width", 2);        asg ("o1_width", 2, 0.3f, 1.0f); asg ("o2_width", 2, 0.3f, 1.0f); asg ("n1_width", 2, 0.5f, 2.0f);
            mac (3, "Air", 4);          asg ("n1_level", 3, 0.2f, 0.7f); asg ("n1f_freq", 3, 2000, 6000);
            break;

        case 6:   // Noise Riser
            set ("o1_on", 0.0f);
            set ("n1_level", 0.7f); set ("n1f_freq", 300.0f); set ("n1f_res", 0.3f);
            set ("n1_lfoT1", 2.0f); set ("n1_lfoDiv", 10.0f);
            set ("n2_on", 1.0f); set ("n2_colour", 1.0f); set ("n2_level", 0.55f);
            set ("n2f_mode", 2.0f); set ("n2f_slope", 1.0f); set ("n2f_freq", 300.0f); set ("n2f_res", 0.6f);
            set ("n2_lfoT1", 2.0f); set ("n2_lfoDiv", 10.0f); set ("n2_lfoShape", 1.0f);
            mac (0, "White open", 0);   asg ("n1f_freq", 0, 300, 16000);
            mac (1, "Band sweep", 2);   asg ("n2f_freq", 1, 300, 6000); asg ("n2f_res", 1, 0.6f, 0.85f);
            mac (2, "Spin", 4);         asg ("n1_lfoA1", 2, 0, 80); asg ("n2_lfoA1", 2, 0, -80);
            mac (3, "Wide", 0);         asg ("n1_width", 3, 0.3f, 2.0f); asg ("n2_width", 3, 0.3f, 2.0f);
            break;

        case 7:   // Acid Scream Riser
            set ("o1_voices", 3.0f); set ("o1_detune", 0.15f);
            set ("o1f_type", 3.0f); set ("o1f_freq", 200.0f); set ("o1f_res", 0.4f); set ("o1f_drive", 6.0f);
            set ("o2_on", 1.0f); set ("o2_blend", 1.0f); set ("o2_pitch", -12.0f); set ("o2_level", 0.4f);
            set ("o2f_type", 0.0f); set ("o2f_freq", 300.0f);
            set ("n1_level", 0.4f); set ("n1f_mode", 1.0f); set ("n1f_freq", 1000.0f);
            mac (0, "Squelch", 0);      asg ("o1f_freq", 0, 200, 6000); asg ("o1f_res", 0, 0.4f, 0.9f);
            mac (1, "Drive", 2);        asg ("o1f_drive", 1, 6, 20);
            mac (2, "Pitch", 4);        asg ("o1_pitch", 2, 0, 12); asg ("o2_pitch", 2, -12, 0);
            mac (3, "Noise", 0);        asg ("n1f_freq", 3, 1000, 9000); asg ("n1_level", 3, 0.2f, 0.6f);
            break;

        case 8:   // Tension Fifths
            set ("o1f_freq", 2000.0f); set ("o1f_res", 0.2f);
            set ("o2_on", 1.0f); set ("o2_pitch", 7.0f); set ("o2_blend", 0.5f); set ("o2_level", 0.55f);
            set ("o2f_freq", 2000.0f); set ("o2f_res", 0.2f);
            set ("n1_level", 0.45f); set ("n1f_freq", 500.0f);
            set ("o1_lfoT1", 1.0f); set ("o1_lfoDiv", 13.0f);
            set ("o2_lfoT1", 1.0f); set ("o2_lfoDiv", 13.0f);
            mac (0, "Climb", 0);        asg ("o1_pitch", 0, 0, 24); asg ("o2_pitch", 0, 7, 31);
            mac (1, "Brighten", 2);     asg ("o1f_freq", 1, 2000, 12000); asg ("o2f_freq", 1, 2000, 12000);
            mac (2, "Noise", 0);        asg ("n1f_freq", 2, 500, 12000);
            mac (3, "Vibrato", 4);      asg ("o1_lfoA1", 3, 0, 15); asg ("o2_lfoA1", 3, 0, 15);
            break;

        case 9:   // Classic Downer (same as SweepLab)
            set ("o1_level", 0.8f); set ("o1f_freq", 9000.0f);
            set ("n1_level", 0.6f); set ("n1_colour", 1.0f); set ("n1f_freq", 12000.0f);
            mac (0, "Pitch down", 0);   asg ("o1_pitch", 0, 0, -24);
            mac (1, "Close", 1);        asg ("o1f_freq", 1, 9000, 200);
            mac (2, "Noise close", 1);  asg ("n1f_freq", 2, 12000, 400);
            mac (3, "Fade", 2);         asg ("o1_level", 3, 0.8f, 0.35f); asg ("n1_level", 3, 0.6f, 0.2f);
            break;

        case 10:  // Octave-Split Downer
            set ("o1f_freq", 9000.0f);
            set ("o2_on", 1.0f); set ("o2_pitch", -12.0f); set ("o2_level", 0.6f); set ("o2f_freq", 6000.0f);
            set ("n1_level", 0.6f); set ("n1f_freq", 14000.0f);
            mac (0, "Top falls", 0);    asg ("o1_pitch", 0, 0, -12); asg ("o1f_freq", 0, 9000, 800);
            mac (1, "Bottom falls", 1); asg ("o2_pitch", 1, -12, -36); asg ("o2f_freq", 1, 6000, 200);
            mac (2, "Noise close", 0);  asg ("n1f_freq", 2, 14000, 300);
            mac (3, "Fade", 4);         asg ("o1_level", 3, 0.8f, 0.2f); asg ("o2_level", 3, 0.6f, 0.2f); asg ("n1_level", 3, 0.6f, 0.0f);
            break;

        case 11:  // Power Down
            set ("o1_voices", 3.0f); set ("o1f_type", 0.0f); set ("o1f_freq", 8000.0f); set ("o1f_res", 0.2f);
            set ("o2_on", 1.0f); set ("o2_blend", 1.0f); set ("o2_pitch", -12.0f); set ("o2_level", 0.5f);
            set ("o2f_type", 0.0f); set ("o2f_freq", 8000.0f);
            set ("n1_colour", 2.0f); set ("n1_level", 0.4f); set ("n1f_freq", 2000.0f);
            mac (0, "Power down", 0);   asg ("o1_pitch", 0, 0, -36); asg ("o2_pitch", 0, -12, -48);
            mac (1, "Close", 1);        asg ("o1f_freq", 1, 8000, 120); asg ("o2f_freq", 1, 8000, 100);
            mac (2, "Choke", 4);        asg ("o1_level", 2, 0.8f, 0.0f); asg ("o2_level", 2, 0.5f, 0.0f);
            mac (3, "Rumble", 0);       asg ("n1f_freq", 3, 2000, 80); asg ("n1_level", 3, 0.4f, 0.15f);
            break;

        case 12:  // Noise Fall
            set ("o1_on", 0.0f);
            set ("n1_level", 0.65f); set ("n1f_freq", 16000.0f); set ("n1f_res", 0.3f);
            set ("n2_on", 1.0f); set ("n2_colour", 1.0f); set ("n2_level", 0.5f);
            set ("n2f_mode", 2.0f); set ("n2f_slope", 1.0f); set ("n2f_freq", 8000.0f); set ("n2f_res", 0.5f);
            mac (0, "White close", 0);  asg ("n1f_freq", 0, 16000, 200);
            mac (1, "Band fall", 1);    asg ("n2f_freq", 1, 8000, 150);
            mac (2, "Narrow", 2);       asg ("n1_width", 2, 2.0f, 0.0f); asg ("n2_width", 2, 2.0f, 0.0f);
            mac (3, "Fade", 4);         asg ("n1_level", 3, 0.65f, 0.0f); asg ("n2_level", 3, 0.5f, 0.0f);
            break;

        case 13:  // Two-Noise Whoosh
            set ("o1_on", 0.0f);
            set ("n1f_mode", 1.0f); set ("n1f_slope", 1.0f); set ("n1f_freq", 6000.0f);
            set ("n2_on", 1.0f); set ("n2_colour", 2.0f); set ("n2f_freq", 200.0f);
            mac (0, "Whoosh", 0);       asg ("n1f_freq", 0, 6000, 400); asg ("n2f_freq", 0, 200, 3000);
            mac (1, "Level", 0);        asg ("n1_level", 1, 0.2f, 0.7f); asg ("n2_level", 1, 0.2f, 0.6f);
            mac (2, "Pan across", 0);   asg ("n1_pan", 2, -1, 1); asg ("n2_pan", 2, 1, -1);
            mac (3, "Wide", 2);         asg ("n1_width", 3, 0.5f, 2.0f);
            break;

        case 14:  // Fly-by
            set ("o1_blend", 0.3f); set ("o1_voices", 5.0f);
            set ("o1f_mode", 2.0f); set ("o1f_slope", 1.0f); set ("o1f_res", 0.4f);
            set ("n1f_mode", 2.0f); set ("n1f_slope", 1.0f); set ("n1f_res", 0.5f);
            mac (0, "Pass", 0);         asg ("o1_pan", 0, -1, 1); asg ("n1_pan", 0, -1, 1); asg ("o1_pitch", 0, 3, -3);
            mac (1, "Approach", 0);     asg ("o1_level", 1, 0.1f, 0.8f); asg ("n1_level", 1, 0.1f, 0.7f);
            mac (2, "Brighten", 0);     asg ("o1f_freq", 2, 500, 3000); asg ("n1f_freq", 2, 800, 6000);
            mac (3, "Width", 0);        asg ("n1_width", 3, 0.2f, 2.0f);
            break;

        case 15:  // Band-pass Sweep
            set ("o1_voices", 9.0f); set ("o1_level", 0.5f);
            set ("o1f_mode", 2.0f); set ("o1f_slope", 1.0f); set ("o1f_res", 0.6f);
            set ("n1_colour", 1.0f); set ("n1f_mode", 2.0f); set ("n1f_slope", 1.0f); set ("n1f_res", 0.7f);
            set ("n1_lfoT1", 2.0f); set ("n1_lfoDiv", 13.0f);
            mac (0, "Sweep", 0);        asg ("n1f_freq", 0, 150, 12000); asg ("o1f_freq", 0, 200, 10000);
            mac (1, "Resonance", 2);    asg ("n1f_res", 1, 0.7f, 0.9f); asg ("o1f_res", 1, 0.6f, 0.85f);
            mac (2, "Pan", 0);          asg ("n1_lfoA1", 2, 0, 60);
            mac (3, "Body", 4);         asg ("o1_level", 3, 0.5f, 0.8f);
            break;

        case 16:  // Reverse Swell
            set ("o1_voices", 9.0f); set ("o1_detune", 0.4f); set ("o1_attack", 2.0f); set ("o1_release", 2.0f); set ("o1f_freq", 600.0f);
            set ("o2_on", 1.0f); set ("o2_pitch", 12.0f); set ("o2_attack", 3.0f); set ("o2_release", 2.0f); set ("o2f_freq", 600.0f);
            set ("n1_colour", 1.0f); set ("n1_attack", 3.0f); set ("n1_release", 2.0f); set ("n1f_freq", 800.0f);
            mac (0, "Swell", 0);        asg ("o1f_freq", 0, 600, 9000); asg ("o2f_freq", 0, 600, 9000);
            mac (1, "Level", 0);        asg ("o1_level", 1, 0.3f, 0.85f); asg ("o2_level", 1, 0.1f, 0.5f); asg ("n1_level", 1, 0.1f, 0.6f);
            mac (2, "Shimmer", 2);      asg ("o2_detune", 2, 0.2f, 0.6f); asg ("o1_width", 2, 0.5f, 1.0f);
            mac (3, "Air", 4);          asg ("n1f_freq", 3, 800, 14000);
            break;

        case 17:  // Wobble Build
            set ("o1f_type", 0.0f); set ("o1f_freq", 600.0f); set ("o1f_res", 0.45f);
            set ("o1f_lfoT1", 1.0f); set ("o1f_lfoA1", 40.0f); set ("o1f_lfoDiv", 7.0f);
            set ("o2_on", 1.0f); set ("o2_blend", 1.0f); set ("o2_pitch", -12.0f); set ("o2_level", 0.45f);
            set ("o2f_type", 0.0f); set ("o2f_freq", 300.0f); set ("o2f_lfoT1", 1.0f); set ("o2f_lfoA1", 40.0f); set ("o2f_lfoDiv", 7.0f);
            set ("n1_level", 0.5f); set ("n1_lfoT1", 2.0f); set ("n1_lfoDiv", 7.0f); set ("n1f_freq", 800.0f);
            mac (0, "Wobble faster", 0); asg ("o1f_lfoDiv", 0, 7, 15); asg ("o2f_lfoDiv", 0, 7, 15);
            mac (1, "Wobble deeper", 0); asg ("o1f_lfoA1", 1, 30, 90); asg ("o2f_lfoA1", 1, 30, 80);
            mac (2, "Noise spin", 1);   asg ("n1_lfoA1", 2, 0, 100); asg ("n1_lfoDiv", 2, 7, 13);
            mac (3, "Open", 2);         asg ("o1f_freq", 3, 600, 3000); asg ("o2f_freq", 3, 300, 1500); asg ("n1f_freq", 3, 800, 10000);
            break;

        case 18:  // Stereo Wobble Pair
            set ("o1_pan", -0.6f); set ("o1_level", 0.68f); set ("o1f_type", 0.0f); set ("o1f_freq", 500.0f); set ("o1f_res", 0.5f);
            set ("o1f_lfoT1", 1.0f); set ("o1f_lfoA1", 50.0f); set ("o1f_lfoDiv", 10.0f);
            set ("o2_on", 1.0f); set ("o2_pan", 0.6f); set ("o2_level", 0.62f);
            set ("o2f_type", 0.0f); set ("o2f_freq", 500.0f); set ("o2f_res", 0.5f);
            set ("o2f_lfoT1", 1.0f); set ("o2f_lfoA1", 50.0f); set ("o2f_lfoDiv", 11.0f);
            set ("n1_level", 0.3f);
            mac (0, "Faster", 0);       asg ("o1f_lfoDiv", 0, 10, 15); asg ("o2f_lfoDiv", 0, 11, 14);
            mac (1, "Deeper", 0);       asg ("o1f_lfoA1", 1, 30, 90); asg ("o2f_lfoA1", 1, 30, 90);
            mac (2, "Open", 2);         asg ("o1f_freq", 2, 500, 2500); asg ("o2f_freq", 2, 500, 2500);
            mac (3, "Grit", 4);         asg ("o1f_drive", 3, 0, 12); asg ("o2f_drive", 3, 0, 12);
            break;

        case 19:  // Pan Spinner
            set ("o1_on", 0.0f);
            set ("n1f_mode", 2.0f); set ("n1f_slope", 1.0f); set ("n1f_freq", 2000.0f); set ("n1f_res", 0.4f);
            set ("n1_lfoT1", 2.0f); set ("n1_lfoA1", 100.0f); set ("n1_lfoDiv", 7.0f);
            set ("n2_on", 1.0f); set ("n2_colour", 1.0f); set ("n2f_freq", 1500.0f);
            set ("n2_lfoT1", 2.0f); set ("n2_lfoA1", -100.0f); set ("n2_lfoDiv", 7.0f); set ("n2_lfoShape", 1.0f);
            mac (0, "Spin faster", 0);  asg ("n1_lfoDiv", 0, 7, 15); asg ("n2_lfoDiv", 0, 7, 15);
            mac (1, "Open", 0);         asg ("n1f_freq", 1, 2000, 9000); asg ("n2f_freq", 1, 1500, 12000);
            mac (2, "Level", 2);        asg ("n1_level", 2, 0.4f, 0.8f); asg ("n2_level", 2, 0.3f, 0.7f);
            mac (3, "Width", 0);        asg ("n1_width", 3, 0.5f, 2.0f); asg ("n2_width", 3, 0.5f, 2.0f);
            break;

        case 20:  // Siren
            set ("o1_voices", 3.0f); set ("o1_blend", 0.5f); set ("o1_detune", 0.1f); set ("o1f_freq", 2000.0f);
            set ("o1_lfoShape", 1.0f); set ("o1_lfoMode", 1.0f); set ("o1_lfoRate", 0.5f); set ("o1_lfoT1", 1.0f); set ("o1_lfoA1", 25.0f);
            set ("n1_on", 0.0f);
            mac (0, "Faster", 0);       asg ("o1_lfoRate", 0, 0.5f, 8.0f);
            mac (1, "Higher", 0);       asg ("o1_pitch", 1, 0, 12);
            mac (2, "Wider swing", 2);  asg ("o1_lfoA1", 2, 25, 50);
            mac (3, "Bright", 0);       asg ("o1f_freq", 3, 2000, 10000);
            break;

        case 21:  // Laser Drop
            set ("o1_voices", 1.0f); set ("o1f_type", 4.0f); set ("o1f_freq", 8000.0f); set ("o1f_res", 0.6f);
            set ("o2_on", 1.0f); set ("o2_voices", 1.0f); set ("o2_blend", 1.0f); set ("o2_level", 0.4f);
            set ("n1_on", 0.0f);
            mac (0, "Drop", 0);         asg ("o1_pitch", 0, 36, -24);
            mac (1, "Echo drop", 0.25f); asg ("o2_pitch", 1, 24, -36);
            mac (2, "Close", 0.5f);     asg ("o1f_freq", 2, 8000, 300);
            mac (3, "Scream", 0);       asg ("o1f_res", 3, 0.6f, 0.9f);
            set ("autoRun", 1.0f); set ("autoLen", 0.0f);
            break;

        case 22:  // Pad Bloom
            set ("o1_voices", 9.0f); set ("o1_detune", 0.25f); set ("o1_attack", 1.5f); set ("o1_release", 3.0f);
            set ("o1f_slope", 1.0f); set ("o1f_freq", 500.0f);
            set ("o2_on", 1.0f); set ("o2_pitch", 7.0f); set ("o2_voices", 7.0f); set ("o2_attack", 2.0f); set ("o2_release", 3.0f); set ("o2_level", 0.5f);
            set ("o2f_slope", 1.0f); set ("o2f_freq", 500.0f);
            set ("n1_colour", 1.0f); set ("n1_attack", 2.0f); set ("n1_release", 3.0f);
            set ("n1f_mode", 2.0f); set ("n1f_slope", 1.0f); set ("n1f_freq", 2000.0f);
            mac (0, "Bloom", 0);        asg ("o1f_freq", 0, 500, 6000); asg ("o2f_freq", 0, 500, 5000);
            mac (1, "Width", 2);        asg ("o1_width", 1, 0.3f, 1.0f); asg ("o2_width", 1, 0.3f, 1.0f);
            mac (2, "Detune", 4);       asg ("o1_detune", 2, 0.2f, 0.5f); asg ("o2_detune", 2, 0.2f, 0.5f);
            mac (3, "Breath", 0);       asg ("n1_level", 3, 0.1f, 0.5f); asg ("n1f_freq", 3, 2000, 9000);
            break;

        case 23:  // Tremolo Build
            set ("o1f_freq", 800.0f); set ("o1_level", 0.5f); set ("volume", -4.0f);
            set ("o1_lfoShape", 4.0f); set ("o1_lfoT1", 2.0f); set ("o1_lfoDiv", 10.0f);
            set ("o2_on", 1.0f); set ("o2_pitch", 12.0f); set ("o2_level", 0.35f); set ("o2f_freq", 800.0f);
            set ("o2_lfoShape", 4.0f); set ("o2_lfoT1", 2.0f); set ("o2_lfoDiv", 10.0f);
            set ("n1_level", 0.3f); set ("n1f_freq", 1000.0f);
            set ("n1_lfoShape", 4.0f); set ("n1_lfoT1", 1.0f); set ("n1_lfoDiv", 10.0f);
            mac (0, "Faster", 0);       asg ("o1_lfoDiv", 0, 10, 15); asg ("o2_lfoDiv", 0, 10, 15); asg ("n1_lfoDiv", 0, 10, 15);
            mac (1, "Deeper", 0);       asg ("o1_lfoA1", 1, -20, -45); asg ("o2_lfoA1", 1, -15, -32); asg ("n1_lfoA1", 1, -15, -30);
            mac (2, "Open", 2);         asg ("o1f_freq", 2, 800, 9000); asg ("o2f_freq", 2, 800, 9000); asg ("n1f_freq", 2, 1000, 14000);
            mac (3, "Pitch", 4);        asg ("o1_pitch", 3, 0, 12); asg ("o2_pitch", 3, 12, 24);
            break;

        default: break;   // Init
    }
    refreshDisplayValues();
}
