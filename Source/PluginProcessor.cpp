#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace sl;

SweepLabXLProcessor::SweepLabXLProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SweepLabXL", createLayout())
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (isAssignable (*r)) modParams.push_back (r);
    assigns = std::make_unique<Assign[]> (modParams.size());
    effNorm = std::make_unique<std::atomic<float>[]> (modParams.size());
    for (size_t i = 0; i < modParams.size(); ++i) effNorm[i] = modParams[i]->getValue();
    eff.assign (modParams.size(), 0.0f);

    for (size_t m = 0; m < modules().size(); ++m)
    {
        const auto& def = modules()[m];
        auto& x = mi[m];
        for (auto* n : namesFor (def.kind)) x.p.push_back (modIndexOf (pid (def.prefix, n)));
        for (auto* n : lfoNames()) x.lfo.push_back (modIndexOf (pid (def.prefix, n)));
        x.on = raw (pid (def.prefix, "on"));
        x.shape = raw (pid (def.prefix, "lfoShape"));
        x.mode = raw (pid (def.prefix, "lfoMode"));
        x.t1 = raw (pid (def.prefix, "lfoT1"));
        x.t2 = raw (pid (def.prefix, "lfoT2"));
        if (def.kind == Kind::filter) { x.a = raw (pid (def.prefix, "type")); x.b = raw (pid (def.prefix, "mode")); x.c = raw (pid (def.prefix, "slope")); }
        if (def.kind == Kind::noise) { x.a = raw (pid (def.prefix, "channels")); x.b = raw (pid (def.prefix, "colour")); }
        for ([[maybe_unused]] int v : x.p) jassert (v >= 0);
        for ([[maybe_unused]] int v : x.lfo) jassert (v >= 0);
    }

    pc.master = raw ("master"); pc.autoRun = raw ("autoRun"); pc.autoLen = raw ("autoLen"); pc.autoEnd = raw ("autoEnd");
    pc.volume = raw ("volume"); pc.osLive = raw ("osLive"); pc.osRender = raw ("osRender");
    for (int k = 0; k < numMacros; ++k) pc.macro[(size_t) k] = raw ("macro" + String (k + 1));

    loadFactoryPreset (1);   // start with a ready-to-play layered riser
}

bool SweepLabXLProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

int SweepLabXLProcessor::modIndexOf (const String& id) const
{
    for (size_t i = 0; i < modParams.size(); ++i)
        if (modParams[i]->getParameterID() == id) return (int) i;
    return -1;
}

String SweepLabXLProcessor::modDisplayName (int i) const
{
    if (i < 0 || i >= (int) modParams.size()) return {};
    const auto id = modParams[(size_t) i]->getParameterID();
    auto p = modParams[(size_t) i]->getName (64);
    for (auto& d : modules())
        if (id.startsWith (d.prefix + "_"))
        {
            const String lane = d.kind == Kind::filter ? laneSource (d.lane).title + " FLT" : d.title;
            if (p.startsWith (d.name + " ")) p = p.substring (d.name.length() + 1);
            return lane + "  " + p;
        }
    return p;
}

void SweepLabXLProcessor::refreshDisplayValues()
{
    for (size_t i = 0; i < modParams.size(); ++i)
    {
        const int a = assigns[i].macro.load();
        if (a < 0) { effNorm[i] = modParams[i]->getValue(); continue; }
        auto& m = macros[(size_t) a];
        const float v = m.follow.load() ? m.effective.load() : pc.macro[(size_t) a]->load();
        effNorm[i] = assigns[i].lo.load() + (assigns[i].hi.load() - assigns[i].lo.load()) * v;
    }
}

void SweepLabXLProcessor::assignToMacro (int i, int macro)
{
    if (i < 0 || i >= (int) modParams.size()) return;
    auto& a = assigns[(size_t) i];
    if (macro < 0) { a.macro = -1; return; }
    if (a.macro.load() < 0)
    {
        auto* p = modParams[(size_t) i];
        const float lo = p->getValue();
        float hi = lo < 0.5f ? 1.0f : 0.0f;
        if (p->getParameterID().endsWith ("_pitch")) hi = p->convertTo0to1 (jmin (48.0f, p->convertFrom0to1 (lo) + 12.0f));
        a.lo = lo; a.hi = hi;
    }
    a.macro = macro;
}

void SweepLabXLProcessor::reverseFall()
{
    const double bpm = lastBpm.load();
    bool allSynced = true;
    double maxMs = 0.0, maxBeats = 0.0;
    for (auto& m : macros)
        if (m.follow.load())
        {
            if (m.riseMode.load() == 1 && m.riseVal.load() > 0.0f) allSynced = false;
            maxMs = jmax (maxMs, Cascade::delayMs (m.riseMode.load(), m.riseVal.load(), bpm));
            if (m.riseMode.load() == 0) maxBeats = jmax (maxBeats, (double) m.riseVal.load());
        }
    for (auto& m : macros)
        if (m.follow.load())
        {
            if (allSynced) { m.fallMode = 0; m.fallVal = (float) (maxBeats - m.riseVal.load()); }
            else { m.fallMode = 1; m.fallVal = (float) (maxMs - Cascade::delayMs (m.riseMode.load(), m.riseVal.load(), bpm)); }
        }
}

void SweepLabXLProcessor::fallTogether()
{
    for (auto& m : macros) { m.fallMode = 0; m.fallVal = 0.0f; }
}

//==============================================================================
namespace
{
    struct LaneClipboard
    {
        bool full = false;
        Kind kind = Kind::osc;
        std::vector<std::pair<String, float>> values;            // id without the lane prefix (e.g. "_pitch", "f_freq") -> normalised
        std::vector<std::tuple<String, int, float, float>> assigns;
    };
    LaneClipboard& clipboard() { static LaneClipboard c; return c; }

    // "o1_pitch" -> "_pitch", "o1f_freq" -> "f_freq" (relative to the lane's source prefix)
    String laneSuffix (const String& id, const String& sourcePrefix)
    {
        return id.startsWith (sourcePrefix + "_") || id.startsWith (sourcePrefix + "f_") ? id.substring (sourcePrefix.length()) : String();
    }
}

void SweepLabXLProcessor::copyLane (int lane)
{
    auto& cb = clipboard();
    const auto& src = laneSource (lane);
    cb = {};
    cb.kind = src.kind;
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            const auto suf = laneSuffix (r->getParameterID(), src.prefix);
            if (suf.isNotEmpty() && suf != "_on") cb.values.push_back ({ suf, r->getValue() });
        }
    for (size_t i = 0; i < modParams.size(); ++i)
    {
        const auto suf = laneSuffix (modParams[i]->getParameterID(), src.prefix);
        if (suf.isNotEmpty() && assigns[i].macro.load() >= 0)
            cb.assigns.push_back ({ suf, assigns[i].macro.load(), assigns[i].lo.load(), assigns[i].hi.load() });
    }
    cb.full = true;
}

bool SweepLabXLProcessor::canPaste (int lane) const
{
    return clipboard().full && clipboard().kind == laneSource (lane).kind;
}

void SweepLabXLProcessor::pasteLane (int lane, bool withMacros)
{
    if (! canPaste (lane)) return;
    const auto& cb = clipboard();
    const auto prefix = laneSource (lane).prefix;
    for (auto& [suf, v] : cb.values)
        if (auto* p = apvts.getParameter (prefix + suf)) p->setValueNotifyingHost (v);
    if (withMacros)
    {
        for (size_t i = 0; i < modParams.size(); ++i)
            if (laneSuffix (modParams[i]->getParameterID(), prefix).isNotEmpty()) assigns[i].macro = -1;
        for (auto& [suf, m, lo, hi] : cb.assigns)
        {
            const int i = modIndexOf (prefix + suf);
            if (i < 0) continue;
            assigns[(size_t) i].lo = lo; assigns[(size_t) i].hi = hi; assigns[(size_t) i].macro = m;
        }
    }
    refreshDisplayValues();
}

//==============================================================================
void SweepLabXLProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = jmax (samplesPerBlock, 32);
    auto make = [this]
    {
        std::array<std::unique_ptr<dsp::Oversampling<float>>, 3> a;
        for (int i = 0; i < 3; ++i)
        {
            a[(size_t) i] = std::make_unique<dsp::Oversampling<float>> (2, (size_t) (i + 1), dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
            a[(size_t) i]->initProcessing ((size_t) maxBlock);
        }
        return a;
    };
    osMain = make();
    osNoise[0] = make();
    osNoise[1] = make();
    laneBuf.setSize (2, maxBlock * 8);
    for (auto& b : noiseBuf) b.setSize (2, maxBlock);
    for (auto& v : noiseFilterChunks) v.resize ((size_t) (maxBlock / chunk + 2));
    osIndex = -1;
    applyOversampling();
    prepareEngines();
    for (auto& n : noise) n.prepare (sampleRate);
    for (auto& l : lfos) l.prepare (sampleRate);
    cascade.prepare (sampleRate);
    keyDown.fill (false);
    heldCount = 0;
    sweepState = 0;
    filterKnob.assign (modParams.size(), 0);
    glided.assign (modParams.size(), 0.0f);
    for (size_t i = 0; i < modParams.size(); ++i)
    {
        const auto id = modParams[i]->getParameterID();
        for (auto* k : { "_freq", "_res", "_drive", "_mix" }) if (id.endsWith (k)) filterKnob[i] = 1;
    }
    glideK = (float) (1.0 - std::exp (-(double) chunk / (0.015 * sampleRate)));
    gliding = false;
    outGain.reset (sampleRate, 0.03);
    const float vdb = pc.volume->load();
    outGain.setCurrentAndTargetValue (vdb <= -35.9f ? 0.0f : Decibels::decibelsToGain (vdb));
}

void SweepLabXLProcessor::prepareEngines()
{
    const double r = baseRate * (1 << osIndex);
    for (auto& o : osc) o.prepare (r);
    for (auto& f : filters) f.prepare (r);
    for (auto& o : osMain) if (o) o->reset();
    for (auto& a : osNoise) for (auto& o : a) if (o) o->reset();
}

bool SweepLabXLProcessor::applyOversampling()
{
    const int want = jlimit (0, 3, (int) std::round ((isNonRealtime() ? pc.osRender : pc.osLive)->load()));
    if (want == osIndex) return false;
    osIndex = want;
    osNow = want;
    setLatencySamples (osIndex == 0 ? 0 : roundToInt (osMain[(size_t) osIndex - 1]->getLatencyInSamples()));
    return true;
}

LfoCtl SweepLabXLProcessor::lfoCtlFor (int m) const
{
    const auto& x = mi[(size_t) m];
    LfoCtl c;
    c.shape = (int) std::round (x.shape->load());
    c.synced = x.mode->load() < 0.5f;
    c.div = (int) std::round (eff[(size_t) x.lfo[lDiv]]);
    c.rate = eff[(size_t) x.lfo[lRate]];
    c.t1 = (int) std::round (x.t1->load());
    c.t2 = (int) std::round (x.t2->load());
    c.a1 = eff[(size_t) x.lfo[lA1]];
    c.a2 = eff[(size_t) x.lfo[lA2]];
    return c;
}

FilterControls SweepLabXLProcessor::filterControls (int m, float lv) const
{
    const auto& ff = lfos[(size_t) m];
    const auto& x = mi[(size_t) m];
    FilterControls f;
    f.on = x.on->load() > 0.5f;
    f.type = (int) std::round (x.a->load());
    f.mode = (int) std::round (x.b->load());
    f.slope = (int) std::round (x.c->load());
    f.freqOct = jlimit (std::log2 (20.0f), std::log2 (20000.0f), std::log2 (E (m, fFreq)) + ff.amountFor (1, lv) * 5.0f);
    f.res = jlimit (0.0f, 1.0f, E (m, fRes) + ff.amountFor (2, lv));
    f.drive = jlimit (0.0f, 24.0f, E (m, fDrive) + ff.amountFor (3, lv) * 24.0f);
    f.mix = jlimit (0.0f, 1.0f, E (m, fMix) + ff.amountFor (4, lv));
    return f;
}

//==============================================================================
void SweepLabXLProcessor::startSweep()
{
    sweepState = 1;
    sweepVal = 0.0f;
    masterAtStart = pc.master->load();
}

void SweepLabXLProcessor::releaseSweep()
{
    if (sweepState == 0) return;
    const int end = (int) std::round (pc.autoEnd->load());
    if (end == 0) sweepState = 0;
    else if (end == 1) sweepState = 3;
}

void SweepLabXLProcessor::handleMidi (const MidiMessage& m)
{
    const int autoMode = (int) std::round (pc.autoRun->load());
    if (m.isNoteOn())
    {
        const int k = m.getNoteNumber();
        if (autoMode == 2 && k == 0) { startSweep(); return; }
        if (! keyDown[(size_t) k])
        {
            if (heldCount == 0 && autoMode == 1) startSweep();
            keyDown[(size_t) k] = true;
            ++heldCount;
        }
        for (auto& o : osc) o.noteOn (k, m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        const int k = m.getNoteNumber();
        if (autoMode == 2 && k == 0) { releaseSweep(); return; }
        if (keyDown[(size_t) k]) { keyDown[(size_t) k] = false; heldCount = jmax (0, heldCount - 1); }
        for (auto& o : osc) o.noteOff (k);
        if (heldCount == 0 && autoMode == 1) releaseSweep();
    }
    else if (m.isPitchWheel())
    {
        const float b = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        for (auto& o : osc) o.setBend (b);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        keyDown.fill (false);
        heldCount = 0;
        for (auto& o : osc) { o.allOff(); if (m.isAllSoundOff()) o.kill(); }
        if (autoMode != 0) releaseSweep();
    }
}

void SweepLabXLProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (numSamples == 0) return;

    if (numSamples > maxBlock) prepareToPlay (baseRate, numSamples);
    if (applyOversampling()) prepareEngines();

    double bpm = 120.0, ppq = 0.0, beatsPerBar = 4.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            if (auto ts = pos->getTimeSignature()) beatsPerBar = ts->numerator * 4.0 / jmax (1, ts->denominator);
            playing = pos->getIsPlaying();
        }
    lastBpm = bpm;
    for (auto& l : lfos) l.beginBlock (bpm, playing, ppq);
    sweepLenSamples = jmax (1.0, autoLenBars ((int) std::round (pc.autoLen->load())) * beatsPerBar * 60.0 / jmax (20.0, bpm) * baseRate);

    const int factor = 1 << osIndex;
    std::array<bool, numLanes> laneOn {};
    for (int lane = 0; lane < numLanes; ++lane) laneOn[(size_t) lane] = mi[(size_t) lane * 2].on->load() > 0.5f;
    std::array<float, numLanes> peak {};

    dsp::AudioBlock<float> outBlock (buffer);
    float* L; float* R;
    std::optional<dsp::AudioBlock<float>> up;
    if (osIndex > 0)
    {
        up = osMain[(size_t) osIndex - 1]->processSamplesUp (outBlock.getSubsetChannelBlock (0, 2));
        L = up->getChannelPointer (0); R = up->getChannelPointer (1);
        FloatVectorOperations::clear (L, (int) up->getNumSamples());
        FloatVectorOperations::clear (R, (int) up->getNumSamples());
    }
    else { L = buffer.getWritePointer (0); R = buffer.getWritePointer (1); }
    auto* tL = laneBuf.getWritePointer (0);
    auto* tR = laneBuf.getWritePointer (1);

    for (auto& b : noiseBuf) b.clear (0, numSamples);
    const int numChunks = (numSamples + chunk - 1) / chunk;
    for (auto& v : noiseFilterChunks) if ((int) v.size() < numChunks) v.resize ((size_t) numChunks);

    auto peakOf = [] (const float* a, const float* b, int n)
    {
        const auto ra = FloatVectorOperations::findMinAndMax (a, n), rb = FloatVectorOperations::findMinAndMax (b, n);
        return jmax (jmax (-ra.getStart(), ra.getEnd()), jmax (-rb.getStart(), rb.getEnd()));
    };

    auto it = midi.begin();
    for (int ci = 0, start = 0; start < numSamples; ++ci, start += chunk)
    {
        const int len = jmin (chunk, numSamples - start);
        while (it != midi.end() && (*it).samplePosition < start + len)
        {
            handleMidi ((*it).getMessage());
            ++it;
        }

        //== Master: the knob, or the auto-run sweep
        const float masterKnob = pc.master->load();
        if ((int) std::round (pc.autoRun->load()) == 0) sweepState = 0;
        if (sweepState != 0 && std::abs (masterKnob - masterAtStart) > 0.01f) sweepState = 0;
        if (sweepState == 1) sweepVal = jmin (1.0f, sweepVal + (float) (len / sweepLenSamples));
        else if (sweepState == 3) { sweepVal -= (float) (len / sweepLenSamples); if (sweepVal <= 0.0f) { sweepVal = 0.0f; sweepState = 0; } }
        const float master = sweepState == 0 ? masterKnob : sweepVal;
        masterEffective = master;
        autoState = sweepState == 1 ? (sweepVal >= 1.0f ? 2 : 1) : sweepState;

        //== macros and the value every parameter really has
        float mv[numMacros];
        for (int k = 0; k < numMacros; ++k) mv[k] = pc.macro[(size_t) k]->load();
        cascade.process (len, bpm, master, macros, mv);
        for (size_t i = 0; i < modParams.size(); ++i)
        {
            const int a = assigns[i].macro.load();
            float norm;
            if (a < 0) norm = modParams[i]->getValue();
            else { const float lo = assigns[i].lo.load(), hi = assigns[i].hi.load(); norm = lo + (hi - lo) * mv[a]; }
            if (filterKnob[i])
            {
                // a filter knob moved by hand, a macro or automation arrives in steps: glide over about 15 ms, or a sweep sounds grainy.
                // The LFOs are added later and stay quick.
                if (gliding) norm = glided[i] + (norm - glided[i]) * (len == chunk ? glideK : 1.0f - std::pow (1.0f - glideK, (float) len / (float) chunk));
                glided[i] = norm;
            }
            eff[i] = modParams[i]->convertFrom0to1 (jlimit (0.0f, 1.0f, norm));
            effNorm[i].store (norm, std::memory_order_relaxed);
        }
        gliding = true;

        //== LFOs
        float lv[numModules];
        for (int m = 0; m < numModules; ++m)
        {
            lv[m] = lfos[(size_t) m].advance (len, lfoCtlFor (m));
            lfoPhase[(size_t) m] = lfos[(size_t) m].displayPhase();
            lfoValue[(size_t) m] = lv[m];
        }

        //== oscillator lanes: render alone, filter, add
        for (int k = 0; k < 2; ++k)
        {
            const int m = k * 2;
            const auto& lf = lfos[(size_t) m];
            OscControls c;
            c.voices = (int) std::round (E (m, oVoices));
            c.blend = jlimit (0.0f, 1.0f, E (m, oBlend) + lf.amountFor (4, lv[m]));
            c.pw = jlimit (0.05f, 0.95f, E (m, oPw) + lf.amountFor (5, lv[m]) * 0.9f);
            c.detune = jlimit (0.0f, 1.0f, E (m, oDetune) + lf.amountFor (6, lv[m]));
            c.width = jlimit (0.0f, 1.0f, E (m, oWidth) + lf.amountFor (7, lv[m]));
            c.pitchOffset = E (m, oPitch) + E (m, oFine) * 0.01f + lf.amountFor (1, lv[m]) * 24.0f;
            c.level = jlimit (0.0f, 1.0f, E (m, oLevel) + lf.amountFor (2, lv[m]));
            c.pan = jlimit (-1.0f, 1.0f, E (m, oPan) + lf.amountFor (3, lv[m]));
            c.attack = E (m, oAttack); c.release = E (m, oRelease); c.glide = E (m, oGlide);
            auto& o = osc[(size_t) k];
            o.setControls (c);
            if (! laneOn[(size_t) k]) { o.kill(); continue; }
            const int n = len * factor;
            FloatVectorOperations::clear (tL, n);
            FloatVectorOperations::clear (tR, n);
            o.render (tL, tR, n);
            filters[(size_t) k].process (tL, tR, n, filterControls (m + 1, lv[m + 1]));
            peak[(size_t) k] = jmax (peak[(size_t) k], peakOf (tL, tR, n));
            FloatVectorOperations::add (L + start * factor, tL, n);
            FloatVectorOperations::add (R + start * factor, tR, n);
        }

        //== noise lanes (normal rate); their filters run after the noise is oversampled
        for (int k = 0; k < 2; ++k)
        {
            const int m = 4 + k * 2;
            const auto& lf = lfos[(size_t) m];
            NoiseControls c;
            c.level = jlimit (0.0f, 1.0f, E (m, nLevel) + lf.amountFor (1, lv[m]));
            c.pan = jlimit (-1.0f, 1.0f, E (m, nPan) + lf.amountFor (2, lv[m]));
            c.width = jlimit (0.0f, 2.0f, E (m, nWidth) + lf.amountFor (3, lv[m]) * 2.0f);
            c.attack = E (m, nAttack); c.release = E (m, nRelease);
            c.mono = mi[(size_t) m].a->load() > 0.5f;
            c.colour = (int) std::round (mi[(size_t) m].b->load());
            if (laneOn[(size_t) k + 2])
                noise[(size_t) k].render (noiseBuf[(size_t) k].getWritePointer (0) + start, noiseBuf[(size_t) k].getWritePointer (1) + start, len, c, heldCount > 0);
            else noise[(size_t) k].kill();
            noiseFilterChunks[(size_t) k][(size_t) ci] = filterControls (m + 1, lv[m + 1]);
        }
    }
    while (it != midi.end()) { handleMidi ((*it).getMessage()); ++it; }

    for (int k = 0; k < 2; ++k)
    {
        if (! laneOn[(size_t) k + 2]) continue;
        float* uL = noiseBuf[(size_t) k].getWritePointer (0);
        float* uR = noiseBuf[(size_t) k].getWritePointer (1);
        if (osIndex > 0)
        {
            dsp::AudioBlock<float> nb (noiseBuf[(size_t) k].getArrayOfWritePointers(), 2, (size_t) numSamples);
            auto nUp = osNoise[(size_t) k][(size_t) osIndex - 1]->processSamplesUp (nb);
            uL = nUp.getChannelPointer (0); uR = nUp.getChannelPointer (1);
        }
        for (int ci = 0, start = 0; start < numSamples; ++ci, start += chunk)
        {
            const int len = jmin (chunk, numSamples - start);
            filters[(size_t) k + 2].process (uL + start * factor, uR + start * factor, len * factor, noiseFilterChunks[(size_t) k][(size_t) ci]);
        }
        const int total = numSamples * factor;
        peak[(size_t) k + 2] = peakOf (uL, uR, total);
        FloatVectorOperations::add (L, uL, total);
        FloatVectorOperations::add (R, uR, total);
    }

    if (osIndex > 0)
    {
        auto out = outBlock.getSubsetChannelBlock (0, 2);
        osMain[(size_t) osIndex - 1]->processSamplesDown (out);
    }

    const float vdb = pc.volume->load();
    outGain.setTargetValue (vdb <= -35.9f ? 0.0f : Decibels::decibelsToGain (vdb));
    auto* oL = buffer.getWritePointer (0);
    auto* oR = buffer.getWritePointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outGain.getNextValue();
        oL[i] *= g; oR[i] *= g;
    }
    // lane meters (after the master volume, so they match what you hear)
    const float vg = outGain.getCurrentValue();
    for (int l = 0; l < numLanes; ++l)
        lanePeak[(size_t) l] = jmax (lanePeak[(size_t) l].load(), peak[(size_t) l] * vg);   // the editor reads and resets it
}

//==============================================================================
std::unique_ptr<XmlElement> SweepLabXLProcessor::stateToXml()
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return nullptr;
    auto* extra = xml->createNewChildElement ("SWEEPLAB");
    extra->setAttribute ("editorW", editorWidth);
    for (int k = 0; k < numMacros; ++k)
    {
        auto& m = macros[(size_t) k];
        auto* e = extra->createNewChildElement ("MACRO");
        e->setAttribute ("index", k);
        e->setAttribute ("name", m.name);
        e->setAttribute ("follow", m.follow.load());
        e->setAttribute ("riseMode", m.riseMode.load());
        e->setAttribute ("riseVal", m.riseVal.load());
        e->setAttribute ("fallMode", m.fallMode.load());
        e->setAttribute ("fallVal", m.fallVal.load());
        e->setAttribute ("startAt", m.startAt.load());
    }
    for (size_t i = 0; i < modParams.size(); ++i)
        if (assigns[i].macro.load() >= 0)
        {
            auto* e = extra->createNewChildElement ("ASSIGN");
            e->setAttribute ("id", modParams[i]->getParameterID());
            e->setAttribute ("macro", assigns[i].macro.load());
            e->setAttribute ("lo", assigns[i].lo.load());
            e->setAttribute ("hi", assigns[i].hi.load());
        }
    return xml;
}

bool SweepLabXLProcessor::stateFromXml (const XmlElement& src)
{
    const bool fromSweepLab = src.hasTagName ("SweepLab");
    if (! src.hasTagName (apvts.state.getType()) && ! fromSweepLab) return false;
    XmlElement xml (src);
    std::unique_ptr<XmlElement> extra;
    if (auto* e = xml.getChildByName ("SWEEPLAB"))
    {
        extra = std::make_unique<XmlElement> (*e);
        xml.removeChildElement (e, true);
    }

    if (fromSweepLab)
    {
        // a SweepLab preset: same ids as lane 1 here; lanes 2 stay off
        const int keepW = editorWidth;
        resetToDefaults();
        for (auto* p : xml.getChildWithTagNameIterator ("PARAM"))
            setParam (p->getStringAttribute ("id"), (float) p->getDoubleAttribute ("value"));
        setParam ("o2_on", 0.0f);
        setParam ("n2_on", 0.0f);
        editorWidth = keepW;
    }
    else
    {
        apvts.replaceState (ValueTree::fromXml (xml));
        for (size_t i = 0; i < modParams.size(); ++i) assigns[i].macro = -1;
        for (int k = 0; k < numMacros; ++k) { macros[(size_t) k].resetCascade(); macros[(size_t) k].name = "Macro " + String (k + 1); }
    }

    if (extra != nullptr)
    {
        if (! fromSweepLab) editorWidth = extra->getIntAttribute ("editorW", editorWidth);
        for (auto* e : extra->getChildWithTagNameIterator ("MACRO"))
        {
            const int k = e->getIntAttribute ("index", -1);
            if (k < 0 || k >= numMacros) continue;
            auto& m = macros[(size_t) k];
            m.name = e->getStringAttribute ("name", "Macro " + String (k + 1));
            m.follow = e->getBoolAttribute ("follow", true);
            m.riseMode = e->getIntAttribute ("riseMode");
            m.riseVal = (float) e->getDoubleAttribute ("riseVal");
            m.fallMode = e->getIntAttribute ("fallMode");
            m.fallVal = (float) e->getDoubleAttribute ("fallVal");
            m.startAt = (float) e->getDoubleAttribute ("startAt");
        }
        for (auto* e : extra->getChildWithTagNameIterator ("ASSIGN"))
        {
            const int i = modIndexOf (e->getStringAttribute ("id"));
            const int k = e->getIntAttribute ("macro", -1);
            if (i < 0 || k < 0 || k >= numMacros) continue;
            assigns[(size_t) i].lo = (float) e->getDoubleAttribute ("lo");
            assigns[(size_t) i].hi = (float) e->getDoubleAttribute ("hi", 1.0);
            assigns[(size_t) i].macro = k;
        }
    }
    refreshDisplayValues();
    return true;
}

void SweepLabXLProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = stateToXml()) copyXmlToBinary (*xml, dest);
}

void SweepLabXLProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) stateFromXml (*xml);
}

//==============================================================================
void SweepLabXLProcessor::setParam (const String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (realValue));
    else jassertfalse;
}

void SweepLabXLProcessor::resetToDefaults()
{
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    for (size_t i = 0; i < modParams.size(); ++i) assigns[i].macro = -1;
    for (int k = 0; k < numMacros; ++k) { macros[(size_t) k].resetCascade(); macros[(size_t) k].name = "Macro " + String (k + 1); }
}

void SweepLabXLProcessor::assignReal (const String& id, int macro, float loReal, float hiReal)
{
    const int i = modIndexOf (id);
    if (i < 0) { jassertfalse; return; }
    auto* p = modParams[(size_t) i];
    assigns[(size_t) i].lo = p->convertTo0to1 (loReal);
    assigns[(size_t) i].hi = p->convertTo0to1 (hiReal);
    assigns[(size_t) i].macro = macro;
}

void SweepLabXLProcessor::setMacro (int k, const String& name, float riseBeats, float fallBeats, float startAt)
{
    auto& m = macros[(size_t) k];
    m.name = name; m.follow = true;
    m.riseMode = 0; m.riseVal = riseBeats;
    m.fallMode = 0; m.fallVal = fallBeats;
    m.startAt = startAt;
}

AudioProcessorEditor* SweepLabXLProcessor::createEditor() { return new SweepLabXLEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SweepLabXLProcessor(); }
