#pragma once
#include "Presets.h"

class AmpLook final : public juce::LookAndFeel_V4 {
public:
    AmpLook();
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider&) override;
};

// A labelled knob bound to a parameter. Double-click resets, shift is fine.
class KnobView final : public juce::Component {
public:
    KnobView(SnakebiteProcessor&, const Knob&, juce::Colour ink, float scale = 1);
    void resized() override;

private:
    juce::Label title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Marker writing on a strip of tape that is part of the picture behind it.
class Tape final : public juce::Button {
public:
    Tape(const juce::String& what, float degrees, int seed, float capHeight);
    void write(const juce::String&);
    juce::String written() const { return words; }
    void paintButton(juce::Graphics&, bool over, bool down) override;

private:
    juce::String words;
    float degrees, cap;
    int seed;
};

// A mini toggle switch.
class Toggle final : public juce::Button {
public:
    explicit Toggle(const juce::String& name) : juce::Button(name) { setClickingTogglesState(true); }
    void paintButton(juce::Graphics&, bool over, bool down) override;
};

// Something already drawn in the picture that can be pressed: SET, the jacks,
// the footswitches. Those act the moment they are pressed, like the real thing.
class HotSpot final : public juce::Button {
public:
    HotSpot(const juce::String& name, float radius) : juce::Button(name), radius(radius) {}
    void paintButton(juce::Graphics&, bool over, bool down) override;
    bool hitTest(int, int) override;

private:
    float radius;
};

// A signal or status lamp: 0 off (as in the picture), 1 amber, 2 red.
class Lamp final : public juce::Component {
public:
    explicit Lamp(bool big) : big(big) { setInterceptsMouseClicks(false, false); }
    void light(int s) {
        if (s != state) {
            state = s;
            repaint();
        }
    }
    int lit() const { return state; }
    void paint(juce::Graphics&) override;

private:
    bool big;
    int state = 0;
};

// The cabinet selector: click a name, or turn it with the wheel or arrow keys.
class CabSelector final : public juce::Component {
public:
    explicit CabSelector(SnakebiteProcessor&);
    std::function<void()> onNeedsImpulse; // IR chosen with nothing loaded
    void choose(int position);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    static constexpr int kPositions = 5;

private:
    SnakebiteProcessor& amp;
    int position = 0;
    float wheel = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// A lamp with its printed name; click to switch it.
class LampButton final : public juce::Button {
public:
    explicit LampButton(const juce::String& name) : juce::Button(name) { setClickingTogglesState(true); }
    void paintButton(juce::Graphics&, bool over, bool down) override;
};

// A folded sheet of paper with choices in marker, instead of a menu. It can also
// ask for a name.
class Sheet final : public juce::Component {
public:
    struct Row {
        juce::String text;
        std::function<void()> act;
        bool marked = false;
        bool gap = false;
    };
    Sheet();
    void show(const juce::String& title, std::vector<Row>, juce::Point<int> near);
    void ask(const juce::String& title, const juce::String& start, std::function<void(juce::String)> done,
             juce::Point<int> near);
    void close();
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::vector<Row> rows; // read by the tests
    juce::String typed;
    bool typing = false;

private:
    int rowAt(juce::Point<int>) const;
    juce::Rectangle<int> rowBounds(int) const;
    void place(juce::Point<int> near);
    void pick(int);
    juce::String title;
    std::function<void(juce::String)> done;
    juce::Rectangle<int> paper;
    int hot = -1, scroll = 0, content = 0;
};

// Note, needle and cents, on a glass display set into the cloth.
class TunerView final : public juce::Component, private juce::Timer {
public:
    explicit TunerView(SnakebiteProcessor&);
    ~TunerView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void update(); // one reading; the timer calls it
private:
    void timerCallback() override { update(); }
    void shift(int hz);
    SnakebiteProcessor& amp;
    LampButton mute{"Mute amp"};
    HotSpot lower{"Lower reference pitch", 14}, higher{"Raise reference pitch", 14};
    int a4 = 440;
    std::array<double, 5> recent{};
    int filled = 0, silent = 0, note = -1;
    double cents = 0;
};

class SnakebiteEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SnakebiteEditor(SnakebiteProcessor&);
    ~SnakebiteEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void refreshPedals();
    enum class View { Amp, Board, Pedals };
    void show(View);
    TunerView& showTuner();
    PresetBank bank;
    Sheet sheet;
    juce::OwnedArray<HotSpot> switches;
    juce::OwnedArray<Tape> strips;
    juce::OwnedArray<Lamp> lamps;
    juce::OwnedArray<HotSpot> pedals;
    juce::OwnedArray<Lamp> pedalLamps;
    Tape presetTape, impulseTape;
    CabSelector cabinet;

private:
    void timerCallback() override;
    void chooseImpulse();
    void openPresets();
    void openSlot(int);
    void saveAs(juce::Point<int> near, std::function<void(juce::String)> then = {});
    void loadPreset(const juce::String&);
    void say(const juce::String& message, int seconds = 6);
    void finishLevel();
    void updateHelp();
    void updateVisibility();
    SnakebiteProcessor& amp;
    AmpLook look;
    juce::OwnedArray<KnobView> lead, side, fx;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> pedalAttachments;
    Toggle tunerSwitch{"Tuner"};
    HotSpot setButton{"Set level", 9}, toBoard{"Go to the footswitches", 26}, toPedals{"Go to the pedals", 26},
        toAmp{"Back to the amp", 26};
    Lamp inLamp{false}, outLamp{false};
    TunerView tuner;
    juce::Label help;
    std::unique_ptr<juce::FileChooser> chooser;
    int levelTicks = 0, noticeTicks = 0, tick = 0;
    float levelPeak = 0, inLevel = 0, outLevel = 0;
    juce::String notice;
    View view = View::Amp;
};
