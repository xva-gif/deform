#pragma once
#include "PluginProcessor.h"

class DeformEditor : public juce::AudioProcessorEditor
{
public:
    explicit DeformEditor (DeformProcessor&);
    ~DeformEditor() override;
    void resized() override;

    static constexpr int baseW = 820, baseH = 735;

private:
    class Content;
    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeformEditor)
};
