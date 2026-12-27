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
    reverseBuffer.setSize (2, juce::jmax (block * 8, (int) (sr * 2.0))); reverseBuffer.clear();
    delayWrite = reverseWrite = stutterCounter = 0;\n    segmentPosition = 0; activeSegmentLength = 64; segmentStartWrite = 0;
    lowState[0] = lowState[1] = 0.0f;
}

void EasyDrawAudioProcessor::releaseResources() {}

void EasyDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();

    const int effect = (int) parameters.getRawParameterValue("effect")->load();
    const float mix = parameters.getRawParameterValue("mix")->load();
    const float amount = parameters.getRawParameterValue("amount")->load();
    const float time = parameters.getRawParameterValue("time")->load();
    const float pitch = parameters.getRawParameterValue("pitch")->load();
    const float feedback = parameters.getRawParameterValue("feedback")->load();

    const int delaySize = delayBuffer.getNumSamples();
    const int reverseSize = reverseBuffer.getNumSamples();
    const int delaySamples = juce::jlimit(1, delaySize - 1,
        (int)(time * (float) currentSampleRate));
    const int requestedSegmentLength = juce::jlimit(64, juce::jmax(64, reverseSize / 2 - 1),
        (int)(time * (float) currentSampleRate));
    const float phoneAlpha = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi
        * 900.0f / (float) currentSampleRate);
    const float pitchGain = juce::Decibels::decibelsToGain(pitch * 0.45f);

    for (int i = 0; i < n; ++i)
    {
        // At the start of each segment, freeze its length and write origin.
        // The preceding segment is now available for reverse/stutter playback.
        if (segmentPosition == 0)
        {
            activeSegmentLength = requestedSegmentLength;
            segmentStartWrite = reverseWrite;
        }

        const int reverseRead = (segmentStartWrite + reverseSize - 1
            - segmentPosition) % reverseSize;
        const int stutterRead = (segmentStartWrite + reverseSize
            - activeSegmentLength + segmentPosition) % reverseSize;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float dry = buffer.getSample(ch, i);
            auto* d = delayBuffer.getWritePointer(ch);
            auto* r = reverseBuffer.getWritePointer(ch);

            const int delayRead = (delayWrite + delaySize - delaySamples) % delaySize;
            const float delayed = d[delayRead];
            float y = dry;

            switch (effect)
            {
                case 0: // Throw
                case 7: // Delay
                    y = dry + delayed * amount;
                    d[delayWrite] = dry + delayed * feedback;
                    break;

                case 1: // Reverse: play the previously captured segment backwards
                    y = dry * (1.0f - amount) + r[reverseRead] * amount;
                    d[delayWrite] = dry;
                    break;

                case 2: // Stutter: repeat the previously captured segment in a loop
                    y = dry * (1.0f - amount) + r[stutterRead] * amount;
                    d[delayWrite] = dry;
                    break;

                case 3: // Tape: saturation and subtle wow/flutter
                {
                    const float saturated = std::tanh(dry * (1.0f + amount * 8.0f))
                        / std::tanh(1.0f + amount * 8.0f);
                    const float wobble = 1.0f - 0.025f * amount
                        * std::sin(2.0f * juce::MathConstants<float>::pi * 4.2f
                            * (float) stutterCounter / (float) currentSampleRate);
                    y = saturated * wobble;
                    d[delayWrite] = dry;
                    break;
                }

                case 4: // Demon: distortion; pitch control currently acts as output gain
                    y = std::tanh(dry * (2.0f + amount * 18.0f)) * pitchGain;
                    d[delayWrite] = dry;
                    break;

                case 5: // Doubler: short modulated delay
                {
                    const float lfo = 0.5f + 0.5f * std::sin(
                        2.0f * juce::MathConstants<float>::pi * 0.23f
                        * (float) stutterCounter / (float) currentSampleRate);
                    const int doublerDelay = juce::jlimit(1, delaySize - 1,
                        (int)((0.012f + 0.018f * lfo) * (float) currentSampleRate));
                    const int doublerRead = (delayWrite + delaySize - doublerDelay) % delaySize;
                    y = dry + d[doublerRead] * amount * 0.65f;
                    d[delayWrite] = dry;
                    break;
                }

                case 6: // Phone: band-limited / telephone-like tone
                    lowState[ch] += phoneAlpha * (dry - lowState[ch]);
                    y = std::tanh((dry - lowState[ch]) * 2.2f * (1.0f + amount * 2.0f));
                    d[delayWrite] = dry;
                    break;

                default:
                    d[delayWrite] = dry;
                    break;
            }

            // Store the incoming signal after reading the previous segment.
            r[reverseWrite] = dry;
            buffer.setSample(ch, i, dry * (1.0f - mix) + y * mix);
        }

        delayWrite = (delayWrite + 1) % delaySize;
        reverseWrite = (reverseWrite + 1) % reverseSize;
        ++stutterCounter;

        if (++segmentPosition >= activeSegmentLength)
            segmentPosition = 0;
    }

    for (int ch = channels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);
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
