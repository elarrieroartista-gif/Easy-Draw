#include "PluginEditor.h"
EasyDrawAudioProcessorEditor::EasyDrawAudioProcessorEditor(EasyDrawAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(620, 430);
    startTimerHz (30);
    title.setText("EASY DRAW", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(0xfff5f2ff)); addAndMakeVisible(title);
    subtitle.setText("VOCAL FX  /  CREATIVE AUDIO TOOLKIT", juce::dontSendNotification);
    subtitle.setFont(juce::Font(juce::FontOptions(11.0f)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(0xffa9a2bb)); addAndMakeVisible(subtitle);
    effectBox.addItemList({"THROW", "REVERSE", "STUTTER", "TAPE", "DEMON", "DOUBLER", "PHONE", "DELAY"}, 1);
    effectBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff242033));
    effectBox.setColour(juce::ComboBox::textColourId, juce::Colours::white);
    effectBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff574a70)); addAndMakeVisible(effectBox);
    effectAttachment = std::make_unique<ChoiceAttachment>(processor.parameters, "effect", effectBox);
    styleSlider(mix, "MIX"); styleSlider(amount, "AMOUNT"); styleSlider(time, "TIME"); styleSlider(pitch, "PITCH"); styleSlider(feedback, "FEEDBACK");
    mixAttachment = std::make_unique<SliderAttachment>(processor.parameters, "mix", mix);
    amountAttachment = std::make_unique<SliderAttachment>(processor.parameters, "amount", amount);
    timeAttachment = std::make_unique<SliderAttachment>(processor.parameters, "time", time);
    pitchAttachment = std::make_unique<SliderAttachment>(processor.parameters, "pitch", pitch);
    feedbackAttachment = std::make_unique<SliderAttachment>(processor.parameters, "feedback", feedback);
}
void EasyDrawAudioProcessorEditor::styleSlider(juce::Slider& s, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 20);
    s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffc15bff));
    s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff383149));
    s.setColour(juce::Slider::thumbColourId, juce::Colour(0xffff8cdb));
    s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff201c2b));
    s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff514761));
    s.setName(name); addAndMakeVisible(s);
}
void EasyDrawAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff15121e));
    g.setColour(juce::Colour(0xff211b2d)); g.fillRoundedRectangle(18.0f, 18.0f, 584.0f, 394.0f, 16.0f);
    g.setColour(juce::Colour(0xffa94df4)); g.fillRoundedRectangle(34.0f, 96.0f, 552.0f, 5.0f, 2.5f);
    g.setColour(juce::Colour(0xff30283f)); g.fillRoundedRectangle(34.0f, 120.0f, 552.0f, 102.0f, 10.0f);
    const int write = processor.getWaveformWriteIndex();
    for (int i = 0; i < 128; ++i) {
        const int index = (write + i) & 127;
        const float level = juce::jlimit (0.0f, 1.0f, processor.getWaveformSample (index));
        const float h = 3.0f + level * 76.0f;
        const float x = 42.0f + i * 4.25f;
        g.setColour (i % 8 == 0 ? juce::Colour (0xffff75cb) : juce::Colour (0xffa96af2));
        g.drawLine (x, 171.0f - h * 0.5f, x, 171.0f + h * 0.5f, 1.5f);
    }
    g.setColour(juce::Colour(0xffa9a2bb)); g.setFont(11.0f);
    g.drawText("LIVE INPUT LEVEL", 36, 106, 180, 14, juce::Justification::left);
    g.drawText("SELECT AN EFFECT", 36, 238, 180, 18, juce::Justification::left);
    const char* names[] = { "MIX", "AMOUNT", "TIME", "PITCH", "FEEDBACK" };
    for (int i = 0; i < 5; ++i)
        g.drawText (names[i], 34 + i * 112, 232, 104, 16, juce::Justification::centred);
    g.drawText("SHAPE YOUR VOCALS", 36, 388, 200, 16, juce::Justification::left);
}
void EasyDrawAudioProcessorEditor::resized()
{
    title.setBounds(34, 28, 260, 42); subtitle.setBounds(36, 68, 300, 20); effectBox.setBounds(36, 132, 548, 34);
    const int y = 250, w = 104, gap = 8; juce::Slider* sliders[] = {&mix, &amount, &time, &pitch, &feedback};
    for (int i = 0; i < 5; ++i) sliders[i]->setBounds(34 + i * (w + gap), y, w, 124);
}
void EasyDrawAudioProcessorEditor::timerCallback()
{
    repaint (juce::Rectangle<int> (34, 106, 552, 116));
}
