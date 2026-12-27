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
    p.add (std::make_unique<juce::AudioParameterFloat>("amount", "Amount", juce::NormalisableRange<float>(0, 1, 0.001f), 0.65f));
    p.add (std::make_unique<juce::AudioParameterFloat>("time", "Time", juce::NormalisableRange<float>(0.02f, 1.0f, 0.001f, 0.5f), 0.25f));
    p.add (std::make_unique<juce::AudioParameterFloat>("pitch", "Pitch", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.01f), 0));
    p.add (std::make_unique<juce::AudioParameterFloat>("feedback", "Feedback", juce::NormalisableRange<float>(0, 0.9f, 0.001f), 0.35f));
    return p;
}

void EasyDrawAudioProcessor::prepareToPlay (double sr, int block)
{
    currentSampleRate = juce::jmax (1.0, sr);
    const int capacity = juce::jmax (block * 4, (int) std::ceil (currentSampleRate * 2.5));
    delayBuffer.setSize (2, capacity);
    delayBuffer.clear();
    reverseBuffer.setSize (2, juce::jmax (block * 8, (int) std::ceil (currentSampleRate * 2.5)));
    reverseBuffer.clear();

    delayWrite = reverseWrite = stutterCounter = 0;
    segmentPosition = 0;
    activeSegmentLength = 64;
    segmentStartWrite = 0;
    lowState[0] = lowState[1] = 0.0f;
    highState[0] = highState[1] = 0.0f;
    lfoPhase = 0.0;
}

void EasyDrawAudioProcessor::releaseResources() {}

void EasyDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (channels == 0 || delayBuffer.getNumSamples() < 2 || reverseBuffer.getNumSamples() < 128)
        return;

    const int effect = juce::jlimit (0, 7, (int) parameters.getRawParameterValue ("effect")->load());
    const float mix = juce::jlimit (0.0f, 1.0f, parameters.getRawParameterValue ("mix")->load());
    const float amount = juce::jlimit (0.0f, 1.0f, parameters.getRawParameterValue ("amount")->load());
    const float time = juce::jlimit (0.02f, 1.0f, parameters.getRawParameterValue ("time")->load());
    const float pitch = juce::jlimit (-12.0f, 12.0f, parameters.getRawParameterValue ("pitch")->load());
    const float feedback = juce::jlimit (0.0f, 0.9f, parameters.getRawParameterValue ("feedback")->load());

    const int delaySize = delayBuffer.getNumSamples();
    const int reverseSize = reverseBuffer.getNumSamples();
    const int delaySamples = juce::jlimit (1, delaySize - 1, (int) (time * (float) currentSampleRate));
    const int segmentLength = juce::jlimit (64, reverseSize / 2 - 1,
                                             (int) (time * (float) currentSampleRate));
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float phoneLowAlpha = 1.0f - std::exp (-twoPi * 2800.0f / (float) currentSampleRate);
    const float phoneHighAlpha = 1.0f - std::exp (-twoPi * 250.0f / (float) currentSampleRate);
    const float tapeDrive = 1.0f + amount * 12.0f;
    const float demonDrive = 1.0f + amount * 28.0f;
    const float demonOutput = juce::Decibels::decibelsToGain (pitch * 0.35f);

    for (int i = 0; i < numSamples; ++i)
    {
        if (segmentPosition == 0)
        {
            activeSegmentLength = segmentLength;
            segmentStartWrite = reverseWrite;
        }

        const int reverseRead = (segmentStartWrite + reverseSize - 1 - segmentPosition + reverseSize) % reverseSize;
        const int stutterRead = (segmentStartWrite + reverseSize - activeSegmentLength
                                  + segmentPosition + reverseSize) % reverseSize;

        const float lfo = 0.5f + 0.5f * std::sin ((float) lfoPhase);
        const int doublerDelay = juce::jlimit (1, delaySize - 1,
            (int) ((0.012f + 0.018f * lfo) * (float) currentSampleRate));
        const int wowDelay = juce::jlimit (1, delaySize - 1,
            (int) ((0.006f + 0.004f * lfo) * (float) currentSampleRate));
        const int delayRead = (delayWrite + delaySize - delaySamples) % delaySize;
        const int doublerRead = (delayWrite + delaySize - doublerDelay) % delaySize;
        const int wowRead = (delayWrite + delaySize - wowDelay) % delaySize;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float dry = buffer.getSample (ch, i);
            float* d = delayBuffer.getWritePointer (ch);
            float* r = reverseBuffer.getWritePointer (ch);
            const float delayed = d[delayRead];
            float wet = dry;
            float delayInput = dry;

            switch (effect)
            {
                case 0: // THROW: pronounced echo throw with feedback
                    wet = dry + delayed * (0.35f + amount * 0.9f);
                    delayInput = dry + delayed * feedback;
                    break;

                case 1: // REVERSE: replay the preceding captured phrase backwards
                    wet = dry * (1.0f - amount) + r[reverseRead] * amount;
                    break;

                case 2: // STUTTER: repeat the preceding captured phrase rhythmically
                    wet = dry * (1.0f - amount) + r[stutterRead] * amount;
                    break;

                case 3: // TAPE: saturation, wow and flutter
                {
                    const float saturated = std::tanh (dry * tapeDrive) / std::tanh (tapeDrive);
                    const float wow = d[wowRead];
                    wet = saturated * (1.0f - 0.12f * amount) + wow * (0.12f * amount);
                    break;
                }

                case 4: // DEMON: hard, aggressive saturation
                    wet = std::tanh (dry * demonDrive) * demonOutput;
                    break;

                case 5: // DOUBLER: short modulated stereo-friendly slap
                    wet = dry + d[doublerRead] * (0.35f + amount * 0.9f);
                    break;

                case 6: // PHONE: band-pass voice tone (high-pass then low-pass)
                {
                    lowState[ch] += phoneLowAlpha * (dry - lowState[ch]);
                    const float highPassed = dry - (highState[ch] += phoneHighAlpha * (dry - highState[ch]));
                    wet = lowState[ch] - highState[ch];
                    // Blend a little high-passed edge so consonants remain clear.
                    wet = 0.75f * wet + 0.25f * highPassed;
                    break;
                }

                case 7: // DELAY: conventional tempo-independent echo
                    wet = dry * (1.0f - amount) + delayed * amount;
                    delayInput = dry + delayed * feedback;
                    break;

                default:
                    break;
            }

            d[delayWrite] = delayInput;
            r[reverseWrite] = dry;
            buffer.setSample (ch, i, dry * (1.0f - mix) + wet * mix);
        }

        delayWrite = (delayWrite + 1) % delaySize;
        reverseWrite = (reverseWrite + 1) % reverseSize;
        ++stutterCounter;
        lfoPhase += twoPi * 0.31 / currentSampleRate;
        if (lfoPhase >= twoPi)
            lfoPhase -= twoPi;

        if (++segmentPosition >= activeSegmentLength)
            segmentPosition = 0;
    }

    for (int ch = channels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

juce::AudioProcessorEditor* EasyDrawAudioProcessor::createEditor()
{
    return new EasyDrawAudioProcessorEditor (*this);
}

void EasyDrawAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void EasyDrawAudioProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EasyDrawAudioProcessor();
}
