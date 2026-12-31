#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"
using namespace juce;
static const char* ids[NP] = { "soft","hammer","string","sustain","warmth","body","bright","decay","release","room","width","mix","output" };
static const char* names[NP] = { "ATTACK / SOFTNESS","HAMMER CONTROL","STRING RESONANCE","SUSTAIN RESONANCE","WARMTH","BODY","BRIGHTNESS",
                                 "DECAY","NATURAL RELEASE","ROOM","STEREO DEPTH","MIX","OUTPUT" };
struct Preset { const char* name; float v[NP]; };
static const Preset presets[] = {
    { "NATURAL GRAND CHARACTER", { 3,3,3,3,3,3,5,5,3,2,5,10,0 } }, { "WARM ACOUSTIC PIANO", { 4,4,3,4,6,5,4,5,4,3,5,10,0 } },
    { "SOFT WORSHIP PIANO",      { 7,7,3,5,8,4,3,6,6,4,5,10,0 } }, { "DEEP AND WARM",       { 5,5,4,5,8,7,3,6,5,3,5,10,-2 } },
    { "BRIGHT CONCERT PIANO",    { 1,1,3,3,0,2,7,5,3,4,6,10,-1 } },{ "INTIMATE ROOM",       { 5,4,2,3,6,4,4,4,3,2,4,10,0 } },
    { "WIDE PIANO",              { 3,3,3,4,4,3,5,5,4,6,8,10,-1 } },{ "SMOOTH SUSTAIN",      { 6,6,5,8,6,4,4,8,7,4,5,10,-2 } } };

struct Processor : AudioProcessor {
    AudioProcessorValueTreeState apvts { *this, nullptr, "P", layout() };
    PianoDsp dsp;
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, trans { 0 }, res { 0 };
    float active = 1;
    int program = 2;
    static AudioProcessorValueTreeState::ParameterLayout layout() {
        AudioProcessorValueTreeState::ParameterLayout l;
        for (int i = 0; i < NP; ++i)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids[i], 1 }, names[i],
                   NormalisableRange<float> (i == OUTPUT ? -24.f : 0.f, i == OUTPUT ? 12.f : 10.f, 0.1f), presets[2].v[i]));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "power", 1 }, "Power", true));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
        return l;
    }
    Processor() : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo(), true).withOutput ("Out", AudioChannelSet::stereo(), true)) {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override {
        const auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet() && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo());
    }
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void read() { for (int i = 0; i < NP; ++i) dsp.target[i] = raw (ids[i]); }
    void prepareToPlay (double sr, int) override { read(); dsp.prepare (sr); }
    void releaseResources() override {}
    void processBlock (AudioBuffer<float>& b, MidiBuffer&) override {
        ScopedNoDenormals none;
        read();
        const bool stereo = b.getNumChannels() > 1;
        const float want = raw ("power") > 0.5f && raw ("bypass") < 0.5f ? 1.f : 0.f;
        float in = 0, out = 0, t = 0, r = 0;
        for (int n = 0; n < b.getNumSamples(); ++n) {
            const float dl = b.getSample (0, n), dr = stereo ? b.getSample (1, n) : dl;
            float L = dl, R = dr;
            dsp.process (L, R);
            active += (want-active) * 0.003f;                 // cambio sin clics
            L = dl + (L-dl)*active; R = dr + (R-dr)*active;
            b.setSample (0, n, stereo ? L : (L+R)*0.5f);
            if (stereo) b.setSample (1, n, R);
            in = jmax (in, std::abs (dl), std::abs (dr)); out = jmax (out, std::abs (L), std::abs (R));
            t = jmax (t, dsp.transient*active); r = jmax (r, dsp.resonance*active);
        }
        inPeak = in; outPeak = out; trans = t; res = r;
    }
    int getNumPrograms() override { return numElementsInArray (presets); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int i) override {
        if (! isPositiveAndBelow (i, getNumPrograms())) return;
        program = i;
        for (int k = 0; k < NP; ++k) {
            auto* q = apvts.getParameter (ids[k]);
            q->setValueNotifyingHost (q->convertTo0to1 (presets[i].v[k]));
        }
    }
    const String getProgramName (int i) override { return presets[i].name; }
    void changeProgramName (int, const String&) override {}
    const String getName() const override { return "MASTER PIANO R.R."; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3; }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    void getStateInformation (MemoryBlock& m) override {
        auto s = apvts.copyState(); s.setProperty ("program", program, nullptr);
        if (auto x = s.createXml()) copyXmlToBinary (*x, m);
    }
    void setStateInformation (const void* d, int n) override {
        if (auto x = getXmlFromBinary (d, n)) { apvts.replaceState (ValueTree::fromXml (*x)); program = apvts.state.getProperty ("program", 2); }
    }
};
static const Colour gold { 0xffc9a45c }, ink { 0xffe8e2d4 }, back { 0xff17181a };
struct Look : LookAndFeel_V4 {
    Look() {
        setColour (Slider::textBoxTextColourId, ink); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextButton::buttonColourId, back.brighter (0.15f)); setColour (TextButton::buttonOnColourId, gold.darker (0.5f));
        setColour (ComboBox::backgroundColourId, back); setColour (ComboBox::outlineColourId, gold);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override {
        auto r = Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre ((float) jmin (w, h) - 6, (float) jmin (w, h) - 6);
        const float a = a0 + pos*(a1-a0), rad = r.getWidth()/2;
        const auto c = r.getCentre();
        Path arc; arc.addCentredArc (c.x, c.y, rad, rad, 0, a0, a, true);
        g.setColour (gold); g.strokePath (arc, PathStrokeType (2.5f));
        g.setGradientFill (ColourGradient (Colour (0xff4a4b4e), c.x, r.getY(), Colours::black, c.x, r.getBottom(), false));
        g.fillEllipse (r.reduced (5));
        g.setColour (ink); g.drawLine ({ c.getPointOnCircumference (rad*0.35f, a), c.getPointOnCircumference (rad-8, a) }, 2.5f);
    }
};
struct Panel : Component, Timer {     // diseño base 800 x 400
    Processor& p;
    Slider knob[NP];
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sa[NP];
    TextButton power { "POWER" }, bypass { "BYPASS" };
    AudioProcessorValueTreeState::ButtonAttachment pa { p.apvts, "power", power }, ba { p.apvts, "bypass", bypass };
    ComboBox preset;
    float in = 0, out = 0;
    Rectangle<int> spot[NP];
    Panel (Processor& pr) : p (pr) {
        const int xy[NP][2] = { {0,0},{0,1},{1,0},{1,1},{2,0},{2,1},{2,2},{3,0},{3,1},{4,0},{4,1},{5,0},{5,1} };
        for (int i = 0; i < NP; ++i) {
            const int col = 12 + xy[i][0]*112, row = xy[i][0] == 2 ? 130 + xy[i][1]*68 : 134 + xy[i][1]*102;
            spot[i] = { col, row, 106, xy[i][0] == 2 ? 68 : 102 };
            knob[i].setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            knob[i].setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            knob[i].setPopupDisplayEnabled (true, true, this);
            addAndMakeVisible (knob[i]);
            knob[i].setBounds (spot[i].withTrimmedBottom (16));
            sa[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ids[i], knob[i]);
        }
        for (int i = 0; i < p.getNumPrograms(); ++i) preset.addItem (p.getProgramName (i), i+1);
        preset.setSelectedId (p.program+1, dontSendNotification);
        preset.onChange = [this] { p.setCurrentProgram (preset.getSelectedId()-1); };
        power.setClickingTogglesState (true); bypass.setClickingTogglesState (true);
        addAndMakeVisible (preset); addAndMakeVisible (power); addAndMakeVisible (bypass);
        preset.setBounds (540, 30, 244, 28); power.setBounds (16, 362, 90, 28); bypass.setBounds (114, 362, 90, 28);
        setSize (800, 400);
        startTimerHz (24);
    }
    void timerCallback() override {
        in = jmax (p.inPeak.load(), in*0.85f); out = jmax (p.outPeak.load(), out*0.85f);
        repaint();
    }
    void text (Graphics& g, const String& s, Rectangle<int> r, float h, Colour c = ink) {
        g.setColour (c); g.setFont (FontOptions (h, Font::bold)); g.drawFittedText (s, r, Justification::centred, 1);
    }
    void paint (Graphics& g) override {
        g.fillAll (back);
        text (g, "MASTER PIANO R.R.", { 16, 16, 330, 36 }, 32, gold);
        text (g, "Professional Piano Audio Processing Suite", { 16, 52, 330, 18 }, 13, gold);
        g.setColour (gold); g.fillRect (12, 80, 776, 1); g.fillRect (12, 354, 776, 1);
        const char* mod[] = { "1 - ATTACK", "2 - RESONANCE", "3 - TONE", "4 - RELEASE", "5 - SPACE", "6 - MIX & OUTPUT" };
        for (int m = 0; m < 6; ++m) {
            Rectangle<int> r (12 + m*112, 88, 106, 260);
            g.setColour (back.brighter (0.08f)); g.fillRoundedRectangle (r.toFloat(), 5);
            g.setColour (gold.withAlpha (0.5f)); g.drawRoundedRectangle (r.toFloat(), 5, 1);
            text (g, mod[m], r.removeFromTop (36), 12, gold);
        }
        for (int i = 0; i < NP; ++i) text (g, names[i], spot[i].withTop (spot[i].getBottom()-16), 11);
        const float level[] = { in, out };
        for (int c = 0; c < 2; ++c) {
            const int x = 700 + c*46;
            text (g, c ? "OUTPUT" : "INPUT", { x-8, 90, 50, 16 }, 11);
            const float h = 150 * jlimit (0.f, 1.f, (Decibels::gainToDecibels (level[c], -60.f) + 60) / 60);
            g.setColour (Colours::black); g.fillRect (x+8, 110, 18, 150);
            g.setColour (level[c] > 0.95f ? Colours::red : gold); g.fillRect (x+8.0f, 260-h, 18.0f, h);
        }
        const bool led[] = { p.trans > 0.05f, p.res > 0.002f, p.inPeak > 0.001f };
        const char* lbl[] = { "TRANSIENT", "RESONANCE", "SIGNAL" };
        for (int i = 0; i < 3; ++i) {
            g.setColour (led[i] ? gold : Colours::black); g.fillEllipse (694, 278 + i*22.0f, 9, 9);
            text (g, lbl[i], { 706, 274 + i*22, 84, 16 }, 11);
        }
    }
};
struct Editor : AudioProcessorEditor {
    Look look; Panel panel;
    Editor (Processor& p) : AudioProcessorEditor (p), panel (p) {
        setLookAndFeel (&look); addAndMakeVisible (panel);
        setResizable (true, true); setResizeLimits (640, 320, 1600, 800);
        getConstrainer()->setFixedAspectRatio (2.0);
        setSize (800, 400);
    }
    ~Editor() override { setLookAndFeel (nullptr); }
    void resized() override { panel.setTransform (AffineTransform::scale (getWidth()/800.0f)); }
};
AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
