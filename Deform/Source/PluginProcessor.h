#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

// Order matters: the first ten are the knobs, used by presets.
inline const juce::StringArray& deformParamIds()
{
    static const juce::StringArray ids { "drive", "tube", "mech", "cutoff", "reso", "comp", "bits", "rate", "mix", "out",
                                         "mode", "os", "phat", "on_dist", "on_filter", "on_comp", "on_crush",
                                         "bypass", "agc", "delta", "limit" };
    return ids;
}

class DeformProcessor : public juce::AudioProcessor
{
public:
    DeformProcessor();
    ~DeformProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Deform"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return curProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- shared with the editor ----
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterPeak { 0.f }, meterRms { 0.f }, meterGr { 1.f };
    static constexpr int scopeSize = 2048;
    std::array<std::atomic<float>, scopeSize> scopeWet {}, scopeDry {};
    std::atomic<int> scopePos { 0 };
    juce::String presetLabel { "INIT" };

    using Snapshot = std::vector<float>;
    Snapshot takeSnapshot() const;
    void applySnapshot (const Snapshot&);
    void historyTick();           // call from the message thread (editor timer)
    void undo();
    void redo();
    void switchAB (int slot);
    void copyToOtherSlot();
    int getABSlot() const { return abSlot; }
    void randomise();
    void setParam (const juce::String& id, float plainValue);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (juce::AudioBuffer<float>&, int start, int n);

    struct Raw
    {
        std::atomic<float> *drive, *tube, *mech, *cutoff, *reso, *comp, *bits, *rate, *mix, *out, *mode, *os, *phat,
            *onDist, *onFilter, *onComp, *onCrush, *bypass, *agc, *delta, *limit;
    } raw {};

    double fs = 44100.0;
    int maxBlock = 512, lastOs = -1, delaySamples = 0, curProgram = 0;
    float dcR = 0.999f;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    std::array<std::vector<float>, 2> dly, dryBuf;
    unsigned dlyW = 0;
    std::vector<float> dBuf, tBuf, mBuf;

    juce::SmoothedValue<float> driveSm, tubeSm, mechSm, cutSm, resoSm, compSm, mixSm, outSm;

    struct Svf { float ic1 = 0.f, ic2 = 0.f; };
    std::array<Svf, 2> svf {};
    std::array<float, 2> dcX {}, dcY {}, held {}, lp {};
    float holdPhase = 0.f, env = 0.f, inMS = 0.f, outMS = 0.f, agcG = 1.f, limG = 1.f;
    unsigned scopeCtr = 0;
    float blkPeak = 0.f, blkSq = 0.f, blkGr = 1.f;
    int blkN = 0;

    // history / A-B (message thread only)
    std::vector<Snapshot> hist;
    int histPos = -1;
    Snapshot lastSeen, slots[2];
    juce::uint32 lastChangeMs = 0;
    int abSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeformProcessor)
};
