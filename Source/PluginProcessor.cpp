#include "PluginProcessor.h"
#include "PluginEditor.h"

const std::array<const char*, BarloGE7ProAudioProcessor::kNumBands>
BarloGE7ProAudioProcessor::kBandParamIDs = {
    "band100", "band200", "band400", "band800", "band1600", "band3200", "band6400"
};

const std::array<const char*, BarloGE7ProAudioProcessor::kNumBands>
BarloGE7ProAudioProcessor::kBandLabels = {
    "100", "200", "400", "800", "1.6k", "3.2k", "6.4k"
};

BarloGE7ProAudioProcessor::BarloGE7ProAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    for (int i = 0; i < kNumBands; ++i)
        bandParams[static_cast<size_t> (i)] = apvts.getRawParameterValue (kBandParamIDs[static_cast<size_t> (i)]);

    shelfLowParam  = apvts.getRawParameterValue ("shelfLow666");
    shelfHighParam = apvts.getRawParameterValue ("shelfHigh666");
    levelParam     = apvts.getRawParameterValue ("level");
    activeParam    = apvts.getRawParameterValue ("active");
    proModeParam   = apvts.getRawParameterValue ("proMode");
}

juce::AudioProcessorValueTreeState::ParameterLayout BarloGE7ProAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto dbRange = juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f);

    for (int i = 0; i < kNumBands; ++i)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (kBandParamIDs[static_cast<size_t> (i)], 1),
            juce::String (kBandLabels[static_cast<size_t> (i)]) + " Hz",
            dbRange,
            0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));
    }

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("shelfLow666", 1),
        "Low Shelf <666 Hz",
        dbRange,
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("shelfHigh666", 1),
        "High Shelf >666 Hz",
        dbRange,
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("level", 1),
        "Level",
        dbRange,
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("active", 1),
        "Active",
        true));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("proMode", 1),
        "Pro 18V Mode",
        true));

    return { params.begin(), params.end() };
}

bool BarloGE7ProAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainOut == mainIn;
}

void BarloGE7ProAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChInt = juce::jlimit (1, 2, getTotalNumInputChannels());
    const auto numCh = static_cast<size_t> (numChInt);
    const int maxBlock = std::max (1, samplesPerBlock);

    dryBuffer.setSize (numChInt, maxBlock, false, true, true);

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        numCh,
        1, // 2x oversampling: de-cramps 6.4 kHz gyrator & prevents op-amp saturation aliasing
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
        true);

    oversampling->initProcessing (static_cast<size_t> (maxBlock));
    setLatencySamples (static_cast<int> (std::round (oversampling->getLatencyInSamples())));

    const double oversampledRate = sampleRate * static_cast<double> (oversampling->getOversamplingFactor());

    for (auto& ch : eqChannels)
        ch.prepare (oversampledRate);

    for (int i = 0; i < kNumBands; ++i)
    {
        auto& sm = smoothBandDb[static_cast<size_t> (i)];
        sm.reset (oversampledRate, 0.015);
        sm.setCurrentAndTargetValue (bandParams[static_cast<size_t> (i)]->load());
    }

    smoothShelfLowDb.reset (oversampledRate, 0.015);
    smoothShelfLowDb.setCurrentAndTargetValue (shelfLowParam->load());

    smoothShelfHighDb.reset (oversampledRate, 0.015);
    smoothShelfHighDb.setCurrentAndTargetValue (shelfHighParam->load());

    smoothLevelGain.reset (oversampledRate, 0.015);
    smoothLevelGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (levelParam->load()));

    smoothBypassMix.reset (sampleRate, 0.010);
    smoothBypassMix.setCurrentAndTargetValue (activeParam->load() > 0.5f ? 1.0f : 0.0f);
}

void BarloGE7ProAudioProcessor::releaseResources()
{
    for (auto& ch : eqChannels)
        ch.reset();

    if (oversampling != nullptr)
        oversampling->reset();
}

void BarloGE7ProAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, numSamples);

    if (numSamples == 0 || oversampling == nullptr)
        return;

    const int numChannels = juce::jlimit (1, 2, totalNumInputChannels);

    // Update parameter targets
    for (int b = 0; b < kNumBands; ++b)
        smoothBandDb[static_cast<size_t> (b)].setTargetValue (bandParams[static_cast<size_t> (b)]->load());

    smoothShelfLowDb.setTargetValue (shelfLowParam->load());
    smoothShelfHighDb.setTargetValue (shelfHighParam->load());
    smoothLevelGain.setTargetValue (juce::Decibels::decibelsToGain (levelParam->load()));

    const bool isActive = (activeParam->load() > 0.5f);
    smoothBypassMix.setTargetValue (isActive ? 1.0f : 0.0f);
    const bool proHeadroom = (proModeParam->load() > 0.5f);

    // Copy dry signal into pre-allocated buffer (zero audio-thread allocations)
    const bool needsDryMix = (! isActive) || smoothBypassMix.isSmoothing();
    if (needsDryMix && dryBuffer.getNumSamples() >= numSamples && dryBuffer.getNumChannels() >= numChannels)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);
    }

    // Upsample block to 2x rate
    juce::dsp::AudioBlock<float> baseBlock (buffer.getArrayOfWritePointers(),
                                            static_cast<size_t> (numChannels),
                                            static_cast<size_t> (numSamples));
    auto osBlock = oversampling->processSamplesUp (baseBlock);
    const auto osNumSamples = static_cast<int> (osBlock.getNumSamples());

    std::array<float, kNumBands> wPos {};
    std::array<float, kNumBands> wNeg {};

    for (int s = 0; s < osNumSamples; ++s)
    {
        for (int b = 0; b < kNumBands; ++b)
        {
            const auto idx = static_cast<size_t> (b);
            const float db = smoothBandDb[idx].getNextValue();
            if (db > 0.0f)
            {
                wPos[idx] = std::pow (10.0f, db * 0.05f) - 1.0f;
                wNeg[idx] = 0.0f;
            }
            else if (db < 0.0f)
            {
                wPos[idx] = 0.0f;
                wNeg[idx] = std::pow (10.0f, -db * 0.05f) - 1.0f;
            }
            else
            {
                wPos[idx] = 0.0f;
                wNeg[idx] = 0.0f;
            }
        }

        const float shLow  = smoothShelfLowDb.getNextValue();
        const float shHigh = smoothShelfHighDb.getNextValue();
        const float lvl    = smoothLevelGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* ptr = osBlock.getChannelPointer (static_cast<size_t> (ch));
            ptr[s] = eqChannels[static_cast<size_t> (ch)].processSample (
                ptr[s], wPos, wNeg, shLow, shHigh, lvl, proHeadroom);
        }
    }

    // Downsample back to host rate
    oversampling->processSamplesDown (baseBlock);

    // Clickless wet/dry bypass blend
    if (needsDryMix && dryBuffer.getNumSamples() >= numSamples && dryBuffer.getNumChannels() >= numChannels)
    {
        for (int s = 0; s < numSamples; ++s)
        {
            const float wet = smoothBypassMix.getNextValue();
            const float dry = 1.0f - wet;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* outPtr = buffer.getWritePointer (ch);
                const float* dryPtr = dryBuffer.getReadPointer (ch);
                outPtr[s] = outPtr[s] * wet + dryPtr[s] * dry;
            }
        }
    }
    else
    {
        smoothBypassMix.skip (numSamples);
    }
}

juce::AudioProcessorEditor* BarloGE7ProAudioProcessor::createEditor()
{
    return new BarloGE7ProAudioProcessorEditor (*this);
}

void BarloGE7ProAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void BarloGE7ProAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BarloGE7ProAudioProcessor();
}
