#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "GyratorEQ.h"
#include <array>
#include <memory>

class BarloGE7ProAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kNumBands = GyratorEQChannel::kNumBands;

    BarloGE7ProAudioProcessor();
    ~BarloGE7ProAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.02; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static const std::array<const char*, kNumBands> kBandParamIDs;
    static const std::array<const char*, kNumBands> kBandLabels;

private:
    juce::AudioProcessorValueTreeState apvts;

    std::array<std::atomic<float>*, kNumBands> bandParams {};
    std::atomic<float>* shelfLowParam = nullptr;
    std::atomic<float>* shelfHighParam = nullptr;
    std::atomic<float>* levelParam = nullptr;
    std::atomic<float>* activeParam = nullptr;
    std::atomic<float>* proModeParam = nullptr;

    std::array<juce::SmoothedValue<float>, kNumBands> smoothBandDb;
    juce::SmoothedValue<float> smoothShelfLowDb;
    juce::SmoothedValue<float> smoothShelfHighDb;
    juce::SmoothedValue<float> smoothLevelGain;
    juce::SmoothedValue<float> smoothBypassMix;

    std::array<GyratorEQChannel, 2> eqChannels;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::AudioBuffer<float> dryBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarloGE7ProAudioProcessor)
};
