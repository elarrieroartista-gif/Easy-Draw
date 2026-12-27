#include "PluginProcessor.h"
#include "PluginEditor.h"

EasyDrawAudioProcessor::EasyDrawAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout()) {}

EasyDrawAudioProcessor::APVTS::ParameterLayout EasyDrawAudioProcessor::createParameterLayout()
{
    APVTS::ParameterLayout p;
    p.add (std::make_unique<juce::AudioParameterChoice>("effect", "Effect",
        juce::StringArray { "Throw", "Reverse", "Stutter", "Tape", "Demon", "Doubler", "Phone", "Delay" }, 0));
    p.add (std::make_unique<juce::AudioParameterFloat>("mix", "Mix", juce::NormalisableRange<float>(0, 1, 0.001f), 1));
    p.add (std::make_unique<juce::AudioParameterFloat>("amount", "Amount", juce::NormalisableRange<float>(0, 1, 0.001f), 0.5f));
    p.add (std::make_unique<juce::AudioParameterFloat>("time", "Time", juce::NormalisableRange<float>(0.02f, 1.0f, 0.001f, 0.5f), 0.25f));
    p.add (std::make_unique<juce::AudioParameterFloat>("pitch", "Pitch", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.01f), 0));
    p.add (std::make_unique<juce::AudioParameterFloat>("feedback", "Feedback", juce::NormalisableRange<float>(0, 0.9f, 0.001f), 0.25f));
    return p;
}

void EasyDrawAudioProcessor::prepareToPlay (double sr, int block)
{
    currentSampleRate = sr;
    const int maxDelay = juce::jmax (block * 4, (int) (sr * 2.0));
    delayBuffer.setSize (2, maxDelay); delayBuffer.clear();
    reverseBuffer.setSize (2, juce::jmax (block * 8, (int) (sr * 0.5))); reverseBuffer.clear();
    delayWrite = reverseWrite = stutterCounter = 0;
    lowState[0] = lowState[1] = 0.0f;
}

void EasyDrawAudioProcessor::releaseResources() {}

void EasyDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels()), n = buffer.getNumSamples();
    const int effect = (int) parameters.getRawParameterValue("effect")->load();
    const float mix = parameters.getRawParameterValue("mix")->load();
    const float amount = parameters.getRawParameterValue("amount")->load();
    const float time = parameters.getRawParameterValue("time")->load();
    const float pitch = parameters.getRawParameterValue("pitch")->load();
    const float feedback = parameters.getRawParameterValue("feedback")->load();
    const int delaySize = delayBuffer.getNumSamples();
    const int delaySamples = juce::jlimit(1, delaySize - 1, (int)(time * (float)currentSampleRate));
    const int stutterLength = juce::jmax(64, (int)(time * (float)currentSampleRate));
    const float phoneAlpha = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 900.0f / (float)currentSampleRate);
    const float pitchGain = juce::Decibels::decibelsToGain(pitch * 0.45f);

    for (int ch = 0; ch < channels; ++ch)
    {
        auto* x = buffer.getWritePointer(ch);
        auto* d = delayBuffer.getWritePointer(ch);
        auto* r = reverseBuffer.getWritePointer(ch);
        for (int i = 0; i < n; ++i)
        {
            const float dry = x[i];
            const int readIndex = (delayWrite + delaySize - delaySamples) % delaySize;
            const float delayed = d[readIndex];
            const int reverseIndex = (reverseWrite + reverseBuffer.getNumSamples()
                - (stutterCounter % reverseBuffer.getNumSamples())) % reverseBuffer.getNumSamples();
            const float reversed = r[reverseIndex];
            r[reverseWrite] = dry;
            float y = dry;
            switch (effect)
            {
                case 0: y = dry + delayed * amount; d[delayWrite] = dry + delayed * feedback; break;
                case 1: y = dry * (1.0f - amount) + reversed * amount; d[delayWrite] = dry; break;
                case 2: y = ((stutterCounter % stutterLength) < stutterLength / 2) ? dry : dry * (1.0f - amount); d[delayWrite] = dry; break;
                case 3: y = std::tanh(dry * (1.0f + amount * 8.0f)) / std::tanh(1.0f + amount * 8.0f);
                        y *= 1.0f - 0.025f * amount * std::sin(2.0f * juce::MathConstants<float>::pi * 4.2f * (float)stutterCounter / (float)currentSampleRate); d[delayWrite] = dry; break;
                case 4: y = std::tanh(dry * (2.0f + amount * 18.0f)) * pitchGain; d[delayWrite] = dry; break;
                case 5:
                    {
                        const float lfo = 0.5f + 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi
                            * 0.23f * (float) stutterCounter / (float) currentSampleRate);
                        const int doublerDelay = juce::jlimit(1, delaySize - 1,
                            (int) ((0.012f + 0.018f * lfo) * (float) currentSampleRate));
                        const int doublerRead = (delayWrite + delaySize - doublerDelay) % delaySize;
                        y = dry + d[doublerRead] * amount * 0.65f;
                        d[delayWrite] = dry;
                        break;
                    }
                case 6: lowState[ch] += phoneAlpha * (dry - lowState[ch]); y = std::tanh((dry - lowState[ch]) * 2.2f * (1.0f + amount * 2.0f)); d[delayWrite] = dry; break;
                case 7: y = dry + delayed * amount; d[delayWrite] = dry + delayed * feedback; break;
                default: d[delayWrite] = dry; break;
            }
            x[i] = dry * (1.0f - mix) + y * mix;
            if (ch == channels - 1) { delayWrite = (delayWrite + 1) % delaySize; reverseWrite = (reverseWrite + 1) % reverseBuffer.getNumSamples(); ++stutterCounter; }
        }
    }
    for (int ch = channels; ch < buffer.getNumChannels(); ++ch) buffer.clear(ch, 0, n);
}

juce::AudioProcessorEditor* EasyDrawAudioProcessor::createEditor() { return new EasyDrawAudioProcessorEditor(*this); }
void EasyDrawAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState(); std::unique_ptr<juce::XmlElement> xml(state.createXml()); copyXmlToBinary(*xml, dest);
}
void EasyDrawAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(parameters.state.getType())) parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EasyDrawAudioProcessor(); }
