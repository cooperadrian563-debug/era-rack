#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"

// knob parameters, in the same order as Preset::v
struct Info { const char* id; const char* label; float lo, hi; };
static const Info info[14] = {
    {"tune","Tune",0,1}, {"speed","Speed",0,1}, {"drive","Drive",0,1}, {"crush","Crush",0,1},
    {"lowcut","Low Cut",40,500}, {"air","Air",-12,12}, {"mid","Bite",-12,12}, {"highcut","High Cut",3000,20000},
    {"comp","Comp",0,1}, {"width","Width",0,1}, {"echo","Echo",0,1}, {"space","Space",0,1},
    {"mix","Mix",0,1}, {"out","Output",-24,12} };

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < 14; ++i)
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { info[i].id, 1 }, info[i].label,
               juce::NormalisableRange<float> (info[i].lo, info[i].hi), era::presets[0].v[i]));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "key", 1 }, "Key",
           juce::StringArray { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "scale", 1 }, "Scale",
           juce::StringArray { "Chromatic","Minor","Major" }, 1));
    return l;
}

class EraProcessor : public juce::AudioProcessor
{
public:
    EraProcessor() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                      .withOutput ("Out", juce::AudioChannelSet::stereo())),
                     state (*this, nullptr, "ERA", layout()) {}
    juce::AudioProcessorValueTreeState state;
    int program = 0;

    void prepareToPlay (double sr, int) override { chain.prepare (sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override
    {
        const auto o = b.getMainOutputChannelSet();
        return b.getMainInputChannelSet() == o && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        auto get = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
        float v[14];
        for (int i = 0; i < 14; ++i) v[i] = get (info[i].id);
        era::Settings s { v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],
                          (int) get ("key"), (int) get ("scale") };
        double bpm = 140;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm()) bpm = *b;
        chain.update (s, bpm);
        const bool stereo = buffer.getNumChannels() > 1;
        auto* l = buffer.getWritePointer (0);
        auto* r = stereo ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float L = l[i], R = stereo ? r[i] : l[i];
            chain.process (L, R);
            if (stereo) { l[i] = L; r[i] = R; } else l[i] = (L + R) * .5f;
        }
    }

    // Loading a preset sets every knob but leaves the song's key and scale alone.
    void setCurrentProgram (int p) override
    {
        program = juce::jlimit (0, era::numPresets - 1, p);
        for (int i = 0; i < 14; ++i)
        {
            auto* param = state.getParameter (info[i].id);
            param->setValueNotifyingHost (param->convertTo0to1 (era::presets[program].v[i]));
        }
    }
    int getNumPrograms() override { return era::numPresets; }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName (int p) override { return era::presets[juce::jlimit (0, era::numPresets - 1, p)].name; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto tree = state.copyState();
        tree.setProperty ("program", program, nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName ("ERA"))
            {
                auto tree = juce::ValueTree::fromXml (*xml);
                program = juce::jlimit (0, era::numPresets - 1, (int) tree.getProperty ("program", 0));
                state.replaceState (tree);
            }
    }

    const juce::String getName() const override { return "Era Rack"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
private:
    era::Chain chain;
};

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffb9b2c6));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1d1a26));
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1d1a26));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffc8ff4d));
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = (float) juce::jmin (w, h) / 2 - 5, a = a0 + pos * (a1 - a0);
        juce::Path back, value;
        back.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
        value.addCentredArc (c.x, c.y, r, r, 0, a0, a, true);
        g.setColour (juce::Colour (0xff332e42)); g.strokePath (back, juce::PathStrokeType (5));
        g.setColour (juce::Colour (0xffc8ff4d)); g.strokePath (value, juce::PathStrokeType (5));
        g.drawLine ({ c, c.getPointOnCircumference (r - 8, a) }, 3);
    }
};

class EraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EraEditor (EraProcessor& p) : AudioProcessorEditor (p), proc (p)
    {
        setLookAndFeel (&look);
        for (int i = 0; i < era::numPresets; ++i)
        {
            auto& b = buttons[i];
            b.setButtonText (era::presets[i].name);
            b.onClick = [this, i] { proc.setCurrentProgram (i); timerCallback(); };
            addAndMakeVisible (b);
        }
        for (int i = 0; i < 14; ++i)
        {
            auto& k = knobs[i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
            addAndMakeVisible (k);
            attach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, info[i].id, k);
            k.textFromValueFunction = [i] (double v) {
                return i == 4 || i == 7 ? juce::String (juce::roundToInt (v)) + " Hz"
                     : i == 5 || i == 6 || i == 13 ? juce::String (v, 1) + " dB"
                     : juce::String (juce::roundToInt (v * 100)) + "%"; };
            k.updateText();
            labels[i].setText (info[i].label, juce::dontSendNotification);
            labels[i].setJustificationType (juce::Justification::centred);
            addAndMakeVisible (labels[i]);
        }
        key.addItemList (p.state.getParameter ("key")->getAllValueStrings(), 1);
        scale.addItemList (p.state.getParameter ("scale")->getAllValueStrings(), 1);
        addAndMakeVisible (key); addAndMakeVisible (scale);
        keyAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, "key", key);
        scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, "scale", scale);
        setSize (760, 370);
        timerCallback();
        startTimerHz (10);
    }
    ~EraEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff121017));
        g.setColour (juce::Colour (0xffc8ff4d));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText ("ERA RACK", 20, 12, 300, 32, juce::Justification::centredLeft);
    }
    void resized() override
    {
        key.setBounds (510, 16, 80, 26); scale.setBounds (600, 16, 140, 26);
        for (int i = 0; i < era::numPresets; ++i) buttons[i].setBounds (20 + i * 145, 58, 140, 34);
        for (int i = 0; i < 14; ++i)
        {
            const int x = 16 + (i % 7) * 104, y = 108 + (i / 7) * 128;
            labels[i].setBounds (x, y, 100, 20);
            knobs[i].setBounds (x, y + 20, 100, 100);
        }
    }
private:
    void timerCallback() override
    {
        for (int i = 0; i < era::numPresets; ++i) buttons[i].setToggleState (i == proc.program, juce::dontSendNotification);
    }
    EraProcessor& proc;
    Look look;
    juce::TextButton buttons[era::numPresets];
    juce::Slider knobs[14];
    juce::Label labels[14];
    juce::ComboBox key, scale;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[14];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach, scaleAttach;
};

juce::AudioProcessorEditor* EraProcessor::createEditor() { return new EraEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EraProcessor(); }
