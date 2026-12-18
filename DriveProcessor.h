#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include "DriveEngine.h"

class PsyDriveProcessor : public juce::AudioProcessor
{
public:
    PsyDriveProcessor();
    ~PsyDriveProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PsyDrive"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // level of every band after processing (linear peak, decaying), for the editor display
    std::atomic<float> uiBand[psydrive::kBands];
    std::atomic<float> uiOut { 0.0f };

    juce::AudioProcessorValueTreeState apvts;

    float get (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    psydrive::Params readParams() const;

    psydrive::DriveEngine engine;
    std::vector<float> scratch;
    int lastLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyDriveProcessor)
};
