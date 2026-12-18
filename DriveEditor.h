#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DriveProcessor.h"
#include "PsyUI.h"

class PsyDriveEditor : public juce::AudioProcessorEditor
{
public:
    explicit PsyDriveEditor (PsyDriveProcessor&);
    ~PsyDriveEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    PsyDriveProcessor& proc;
    psyui::PsyLookAndFeel laf;           // must outlive the child components
    juce::Image background;
    std::unique_ptr<juce::Component> display, global;
    juce::OwnedArray<juce::Component> cards;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyDriveEditor)
};
