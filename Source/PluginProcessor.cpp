#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr float kCeiling = 0.966f; // -0.3 dB

    struct Preset { const char* name; int mode; float v[10]; bool compOn, crushOn, phat; };
    const Preset kPresets[] = {
        { "INIT",        0, { 40, 50,  0, 100, 10,  0,  8, 22050, 100,  0 }, false, false, false },
        { "AMIGA GRIT",  1, { 55, 30, 40,  85, 15, 20,  8, 22050, 100, -2 }, true,  true,  false },
        { "TUBE WARMTH", 0, { 45, 80,  0,  80, 10, 35, 16, 44100, 100, -2 }, true,  false, true  },
        { "TAPE FOLD",   2, { 48, 40, 25,  70, 20, 30, 12, 44100,  70, -3 }, true,  false, false },
        { "NOISE FLOOR", 3, { 80, 10, 90,  45, 40, 50,  4,  8000,  85, -6 }, true,  true,  false },
        { "SUB PHAT",    0, { 60, 70, 10,  35, 30, 70, 16, 44100, 100, -4 }, true,  false, true  },
        { "SOFT CRUSH",  0, { 30, 40, 15,  60, 10, 25,  6, 16000,  60,  0 }, true,  true,  false },
    };
    constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));

    inline float distSample (float x, float dr, float tu, float me, int mode)
    {
        const float g = 1.f + dr * dr * 30.f, xg = x * g;
        float base;
        switch (mode)
        {
            case 0:  base = std::tanh (xg); break;
            case 1:  base = juce::jlimit (-1.f, 1.f, xg); break;
            case 2:  base = std::sin (xg * juce::MathConstants<float>::halfPi); break;
            default: base = std::tanh (std::abs (xg) * 1.5f); break; // rectify (DC removed afterwards)
        }
        const float tubeY = std::tanh (xg + 0.25f) - std::tanh (0.25f);
        const float y = base * (1.f - tu) + tubeY * tu;
        const float f = juce::jlimit (-1.f, 1.f, std::sin (y * 1.5f * juce::MathConstants<float>::pi) * 1.2f);
        return y * (1.f - me) + f * me;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout DeformProcessor::createLayout()
{
    using NR = juce::NormalisableRange<float>;
    using APF = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto pid = [] (const char* s) { return juce::ParameterID { s, 1 }; };

    l.add (std::make_unique<APF> (pid ("drive"),  "Drive",  NR (0.f, 100.f, 0.1f), 40.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (pid ("tube"),   "Tube",   NR (0.f, 100.f, 0.1f), 50.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (pid ("mech"),   "Mech",   NR (0.f, 100.f, 0.1f),  0.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (pid ("cutoff"), "Cutoff", NR (0.f, 100.f, 0.1f), 100.f,
        Attr().withStringFromValueFunction ([] (float v, int)
        {
            const float hz = 20.f * std::pow (1000.f, v / 100.f);
            return hz >= 1000.f ? juce::String (hz / 1000.f, 1) + "K" : juce::String (juce::roundToInt (hz)) + "HZ";
        })));
    l.add (std::make_unique<APF> (pid ("reso"),   "Resonance", NR (0.f, 100.f, 0.1f), 10.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (pid ("comp"),   "Compressor", NR (0.f, 100.f, 0.1f), 0.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<juce::AudioParameterInt> (pid ("bits"), "Bits", 2, 16, 8,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + " BIT"; })));
    l.add (std::make_unique<APF> (pid ("rate"),   "Rate", NR (2000.f, 44100.f, 1.f), 22050.f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.f, 1) + "K"; })));
    l.add (std::make_unique<APF> (pid ("mix"),    "Mix", NR (0.f, 100.f, 0.1f), 100.f, Attr().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (pid ("out"),    "Level", NR (-24.f, 6.f, 0.1f), 0.f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v > 0 ? "+" : "") + juce::String (v, 1) + "DB"; })));
    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("mode"), "Shape", juce::StringArray { "Soft", "Hard", "Fold", "Rectify" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (pid ("os"), "Oversampling", juce::StringArray { "Off", "2x", "4x", "8x" }, 0));
    auto b = [&] (const char* id, const char* name, bool def) { l.add (std::make_unique<juce::AudioParameterBool> (pid (id), name, def)); };
    b ("phat", "Phat", false);
    b ("on_dist", "Distortion On", true);
    b ("on_filter", "Filter On", true);
    b ("on_comp", "Compressor On", false);
    b ("on_crush", "Crush On", false);
    b ("bypass", "Bypass", false);
    b ("agc", "Auto Gain", false);
    b ("delta", "Delta", false);
    b ("limit", "Limiter", true);
    return l;
}

DeformProcessor::DeformProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto r = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw = { r ("drive"), r ("tube"), r ("mech"), r ("cutoff"), r ("reso"), r ("comp"), r ("bits"), r ("rate"), r ("mix"),
            r ("out"), r ("mode"), r ("os"), r ("phat"), r ("on_dist"), r ("on_filter"), r ("on_comp"), r ("on_crush"),
            r ("bypass"), r ("agc"), r ("delta"), r ("limit") };
    for (auto& a : scopeWet) a.store (0.f);
    for (auto& a : scopeDry) a.store (0.f);
    hist.push_back (takeSnapshot());
    lastSeen = hist.back();
}

bool DeformProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return out == layouts.getMainInputChannelSet();
}

void DeformProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    for (int i = 0; i < 3; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, (size_t) (i + 1), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversamplers[(size_t) i]->initProcessing ((size_t) maxBlock);
    }
    for (auto& d : dly) d.assign (4096, 0.f);
    for (auto& d : dryBuf) d.assign ((size_t) maxBlock, 0.f);
    dBuf.assign ((size_t) maxBlock, 0.f); tBuf = dBuf; mBuf = dBuf;
    dlyW = 0; lastOs = -1;

    auto init = [this] (juce::SmoothedValue<float>& s, float v) { s.reset (fs, 0.03); s.setCurrentAndTargetValue (v); };
    init (driveSm, *raw.drive * 0.01f); init (tubeSm, *raw.tube * 0.01f); init (mechSm, *raw.mech * 0.01f);
    init (cutSm, *raw.cutoff * 0.01f); init (resoSm, *raw.reso * 0.01f); init (compSm, *raw.comp * 0.01f);
    init (mixSm, *raw.mix * 0.01f); init (outSm, *raw.out);

    svf = {}; dcX = {}; dcY = {}; held = {}; lp = {};
    holdPhase = env = inMS = outMS = 0.f; agcG = limG = 1.f;
    dcR = std::exp (-juce::MathConstants<float>::twoPi * 5.f / (float) fs);
}

void DeformProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    blkPeak = 0.f; blkSq = 0.f; blkGr = 1.f; blkN = 0;
    const int total = buffer.getNumSamples();
    for (int pos = 0; pos < total; pos += maxBlock)
        processChunk (buffer, pos, juce::jmin (maxBlock, total - pos));

    float cur = meterPeak.load();
    while (blkPeak > cur && ! meterPeak.compare_exchange_weak (cur, blkPeak)) {}
    meterRms.store (std::sqrt (blkSq / (float) juce::jmax (1, blkN)));
    float g = meterGr.load();
    while (blkGr < g && ! meterGr.compare_exchange_weak (g, blkGr)) {}
}

void DeformProcessor::processChunk (juce::AudioBuffer<float>& buf, int start, int n)
{
    const int nCh = juce::jmin (2, buf.getNumChannels());
    if (nCh < 1) return;
    float* io[2] = { buf.getWritePointer (0) + start, nCh > 1 ? buf.getWritePointer (1) + start : nullptr };

    auto on = [] (std::atomic<float>* a) { return a->load() > 0.5f; };
    const bool bypass = on (raw.bypass), distOn = on (raw.onDist), filtOn = on (raw.onFilter), compOn = on (raw.onComp),
               crushOn = on (raw.onCrush), phat = on (raw.phat), agc = on (raw.agc), delta = on (raw.delta), limit = on (raw.limit);
    const int mode = (int) raw.mode->load(), osIdx = juce::jlimit (0, 3, (int) raw.os->load());
    const float levels = std::pow (2.f, raw.bits->load() - 1.f), rate = raw.rate->load();
    const float sr = (float) fs;

    if (osIdx != lastOs)
    {
        lastOs = osIdx;
        delaySamples = 0;
        if (osIdx > 0)
        {
            oversamplers[(size_t) osIdx - 1]->reset();
            delaySamples = juce::jlimit (0, 2000, juce::roundToInt (oversamplers[(size_t) osIdx - 1]->getLatencyInSamples()));
        }
        setLatencySamples (delaySamples);
        for (auto& d : dly) std::fill (d.begin(), d.end(), 0.f);
    }

    driveSm.setTargetValue (*raw.drive * 0.01f); tubeSm.setTargetValue (*raw.tube * 0.01f); mechSm.setTargetValue (*raw.mech * 0.01f);
    cutSm.setTargetValue (*raw.cutoff * 0.01f);  resoSm.setTargetValue (*raw.reso * 0.01f); compSm.setTargetValue (*raw.comp * 0.01f);
    mixSm.setTargetValue (*raw.mix * 0.01f);     outSm.setTargetValue (*raw.out);

    // delayed dry copy (latency compensation)
    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < 2; ++c)
        {
            const float x = (c < nCh ? io[c] : io[0])[i];
            dly[(size_t) c][dlyW & 4095u] = x;
            dryBuf[(size_t) c][(size_t) i] = dly[(size_t) c][(dlyW - (unsigned) delaySamples) & 4095u];
        }
        ++dlyW;
    }

    // ---- distortion (optionally oversampled) ----
    if (distOn && ! bypass)
    {
        for (int i = 0; i < n; ++i)
        {
            dBuf[(size_t) i] = driveSm.getNextValue(); tBuf[(size_t) i] = tubeSm.getNextValue(); mBuf[(size_t) i] = mechSm.getNextValue();
        }
        if (osIdx == 0)
        {
            for (int c = 0; c < nCh; ++c)
                for (int i = 0; i < n; ++i)
                    io[c][i] = distSample (io[c][i], dBuf[(size_t) i], tBuf[(size_t) i], mBuf[(size_t) i], mode);
        }
        else
        {
            juce::dsp::AudioBlock<float> blk (io, (size_t) nCh, (size_t) n);
            auto& o = *oversamplers[(size_t) osIdx - 1];
            auto up = o.processSamplesUp (blk);
            const int f = 1 << osIdx;
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                float* d = up.getChannelPointer (c);
                for (int j = 0; j < (int) up.getNumSamples(); ++j)
                {
                    const size_t bi = (size_t) (j / f);
                    d[j] = distSample (d[j], dBuf[bi], tBuf[bi], mBuf[bi], mode);
                }
            }
            o.processSamplesDown (blk);
        }
        for (int c = 0; c < nCh; ++c) // DC blocker
            for (int i = 0; i < n; ++i)
            {
                const float x = io[c][i];
                const float y = x - dcX[(size_t) c] + dcR * dcY[(size_t) c];
                dcX[(size_t) c] = x; dcY[(size_t) c] = y; io[c][i] = y;
            }
    }
    else
    {
        driveSm.skip (n); tubeSm.skip (n); mechSm.skip (n);
        if (osIdx > 0 && ! bypass) // keep the wet path aligned with the oversampler latency
            for (int c = 0; c < nCh; ++c)
                for (int i = 0; i < n; ++i) io[c][i] = dryBuf[(size_t) c][(size_t) i];
    }

    // ---- per-sample chain ----
    const float atk = std::exp (-1.f / (0.005f * sr)), rel = std::exp (-1.f / (0.08f * sr));
    const float lpc = 1.f - std::exp (-juce::MathConstants<float>::twoPi * 150.f / sr);
    const float ca = std::exp (-1.f / (0.3f * sr)), limRel = std::exp (-1.f / (0.08f * sr));

    for (int i = 0; i < n; ++i)
    {
        const float cut = cutSm.getNextValue(), reso = resoSm.getNextValue(), cmp = compSm.getNextValue();
        const float mix = mixSm.getNextValue(), og = std::pow (10.f, outSm.getNextValue() / 20.f);
        const float d[2] = { dryBuf[0][(size_t) i], dryBuf[1][(size_t) i] };
        float s[2] = { io[0][i], nCh > 1 ? io[1][i] : io[0][i] };
        float o[2];

        if (bypass)
        {
            o[0] = d[0]; o[1] = d[1];
        }
        else
        {
            if (crushOn)
            {
                holdPhase += rate / sr;
                if (holdPhase >= 1.f)
                {
                    holdPhase -= std::floor (holdPhase);
                    for (int c = 0; c < 2; ++c) held[(size_t) c] = std::round (juce::jlimit (-4.f, 4.f, s[c]) * levels) / levels;
                }
                s[0] = held[0]; s[1] = held[1];
            }
            if (filtOn)
            {
                const float fc = juce::jmin (20.f * std::pow (1000.f, cut), 0.45f * sr);
                const float g = std::tan (juce::MathConstants<float>::pi * fc / sr), k = 2.f - 1.9f * reso;
                const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                for (int c = 0; c < 2; ++c)
                {
                    auto& st = svf[(size_t) c];
                    const float v3 = s[c] - st.ic2, v1 = a1 * st.ic1 + a2 * v3, v2 = st.ic2 + a2 * st.ic1 + a3 * v3;
                    st.ic1 = 2.f * v1 - st.ic1; st.ic2 = 2.f * v2 - st.ic2;
                    s[c] = v2;
                }
            }
            if (compOn)
            {
                const float lvl = juce::jmax (std::abs (s[0]), std::abs (s[1]));
                env = lvl > env ? atk * env + (1.f - atk) * lvl : rel * env + (1.f - rel) * lvl;
                if (cmp > 0.001f)
                {
                    const float thr = -24.f * cmp, ratio = 1.f + 7.f * cmp, slope = 1.f - 1.f / ratio;
                    const float over = 20.f * std::log10 (env + 1e-9f) - thr, knee = 6.f;
                    float gr = 0.f;
                    if (over > knee * 0.5f) gr = over * slope;
                    else if (over > -knee * 0.5f) gr = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
                    const float gain = std::pow (10.f, (-gr - thr * slope * 0.5f) / 20.f);
                    s[0] *= gain; s[1] *= gain;
                }
                if (phat)
                    for (int c = 0; c < 2; ++c)
                    {
                        lp[(size_t) c] += lpc * (s[c] - lp[(size_t) c]);
                        s[c] += (0.15f + 0.25f * cmp) * std::tanh (2.f * lp[(size_t) c]);
                    }
            }

            float m[2];
            for (int c = 0; c < 2; ++c) m[c] = d[c] * (1.f - mix) + s[c] * mix;
            inMS  = inMS  * ca + 0.5f * (d[0] * d[0] + d[1] * d[1]) * (1.f - ca);
            outMS = outMS * ca + 0.5f * (m[0] * m[0] + m[1] * m[1]) * (1.f - ca);
            if (agc) agcG += (juce::jlimit (0.25f, 4.f, std::sqrt ((inMS + 1e-9f) / (outMS + 1e-9f))) - agcG) * 0.0005f;
            else agcG = 1.f;
            for (int c = 0; c < 2; ++c)
            {
                o[c] = m[c] * agcG * og;
                if (delta) o[c] -= d[c];
            }
        }

        if (limit)
        {
            const float pk = juce::jmax (std::abs (o[0]), std::abs (o[1]));
            const float target = pk > kCeiling ? kCeiling / pk : 1.f;
            limG = target < limG ? target : target + (limG - target) * limRel;
            o[0] *= limG; o[1] *= limG;
            blkGr = juce::jmin (blkGr, limG);
        }
        else limG = 1.f;

        for (int c = 0; c < nCh; ++c) io[c][i] = o[c];

        blkPeak = juce::jmax (blkPeak, std::abs (o[0]), std::abs (o[1]));
        blkSq += 0.5f * (o[0] * o[0] + o[1] * o[1]);
        ++blkN;
        if ((scopeCtr++ & 3u) == 0)
        {
            const int sp = scopePos.load (std::memory_order_relaxed);
            scopeWet[(size_t) (sp & (scopeSize - 1))].store (0.5f * (o[0] + o[1]), std::memory_order_relaxed);
            scopeDry[(size_t) (sp & (scopeSize - 1))].store (0.5f * (d[0] + d[1]), std::memory_order_relaxed);
            scopePos.store (sp + 1, std::memory_order_release);
        }
    }
}

juce::AudioProcessorEditor* DeformProcessor::createEditor() { return new DeformEditor (*this); }

// ---------------- programs ----------------
int DeformProcessor::getNumPrograms() { return kNumPresets; }
const juce::String DeformProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, kNumPresets) ? kPresets[i].name : "INIT"; }

void DeformProcessor::setParam (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void DeformProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, kNumPresets)) return;
    curProgram = i;
    const auto& p = kPresets[i];
    for (int k = 0; k < 10; ++k) setParam (deformParamIds()[k], p.v[k]);
    setParam ("mode", (float) p.mode);
    setParam ("on_dist", 1.f); setParam ("on_filter", 1.f);
    setParam ("on_comp", p.compOn ? 1.f : 0.f); setParam ("on_crush", p.crushOn ? 1.f : 0.f);
    setParam ("phat", p.phat ? 1.f : 0.f);
    presetLabel = p.name;
}

void DeformProcessor::randomise()
{
    juce::Random r;
    auto rnd = [&] (float a, float b) { return a + r.nextFloat() * (b - a); };
    setParam ("drive", rnd (0, 100)); setParam ("tube", rnd (0, 100)); setParam ("mech", rnd (0, 100));
    setParam ("cutoff", rnd (0, 100)); setParam ("reso", rnd (0, 100)); setParam ("comp", rnd (0, 100));
    setParam ("bits", (float) juce::roundToInt (rnd (4, 16))); setParam ("rate", rnd (8000, 44100));
    setParam ("mix", rnd (40, 100)); setParam ("out", rnd (-8, 0));
    setParam ("mode", (float) r.nextInt (4)); setParam ("phat", r.nextFloat() < 0.4f ? 1.f : 0.f);
    presetLabel = "RANDOM";
}

// ---------------- state, history, A/B ----------------
void DeformProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void DeformProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

DeformProcessor::Snapshot DeformProcessor::takeSnapshot() const
{
    Snapshot s;
    for (auto& id : deformParamIds()) s.push_back (apvts.getParameter (id)->getValue());
    return s;
}

void DeformProcessor::applySnapshot (const Snapshot& s)
{
    for (int i = 0; i < deformParamIds().size() && i < (int) s.size(); ++i)
        if (auto* p = apvts.getParameter (deformParamIds()[i]))
        {
            p->beginChangeGesture(); p->setValueNotifyingHost (s[(size_t) i]); p->endChangeGesture();
        }
    lastSeen = takeSnapshot();
}

void DeformProcessor::historyTick()
{
    const auto now = takeSnapshot();
    const auto t = juce::Time::getMillisecondCounter();
    if (now != lastSeen) { lastSeen = now; lastChangeMs = t; }
    else if (now != hist[(size_t) histPos] && t - lastChangeMs > 350)
    {
        hist.resize ((size_t) histPos + 1);
        hist.push_back (now);
        if (hist.size() > 100) hist.erase (hist.begin());
        histPos = (int) hist.size() - 1;
    }
}

void DeformProcessor::undo()
{
    historyTick();
    const auto now = takeSnapshot();
    if (now != hist[(size_t) histPos]) { hist.resize ((size_t) histPos + 1); hist.push_back (now); histPos = (int) hist.size() - 1; }
    if (histPos > 0) { --histPos; applySnapshot (hist[(size_t) histPos]); }
}

void DeformProcessor::redo()
{
    if (histPos < (int) hist.size() - 1) { ++histPos; applySnapshot (hist[(size_t) histPos]); }
}

void DeformProcessor::switchAB (int slot)
{
    if (slot == abSlot) return;
    slots[abSlot] = takeSnapshot();
    abSlot = slot;
    if (! slots[slot].empty()) applySnapshot (slots[slot]);
    slots[slot] = takeSnapshot();
}

void DeformProcessor::copyToOtherSlot() { slots[1 - abSlot] = takeSnapshot(); }

// JUCE plugin entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeformProcessor(); }
