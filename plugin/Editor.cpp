#include "Editor.h"
#include "BinaryData.h"
#include "FilePresetStore.h"
#include "Marker.h"

namespace {
const juce::Colour kInk(0xff17110a), kCream(0xffefe8da), kAmber(0xffe8b25a), kMarker(0xee14100c);
// The pictures are rendered at twice this size by art/make.sh; positions below
// match the scenes in art/render.cpp.
constexpr int kKnob = 84, kFrames = 101, kColumns = 10, kWidth = 1120, kHeight = 724;
constexpr float kTapeAngle[] = {2.33f, -2.34f, 1.98f, 1.82f, -1.94f, 1.86f, 1.51f, 1.8f, -1.6f, 1.63f};
constexpr int kCabParam[] = {0, 1, 3, 4, 2};
constexpr float kCabAngle[] = {-110, -55, 0, 55, 110};
const char* const kCabName[] = {"OFF", "APPETITE", "ILLUSION", "APOCALYPTIC", "IR"};
juce::Point<int> slotCentre(int i) {
    return {176 + 192 * (i % 5), i < 5 ? 340 : 586};
}

juce::Image picture(const char* data, int size) {
    return juce::ImageCache::getFromMemory(data, size);
}
#define PICTURE(name) picture(BinaryData::name, BinaryData::name##Size)
void draw(juce::Graphics& g, const juce::Image& i, juce::Rectangle<float> to) {
    g.setOpacity(1.0f);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(i, to);
}
// Text for the help line, looked up from whatever the mouse is on.
void describe(juce::Component& c, const juce::String& s) {
    c.getProperties().set("help", s);
    c.setHelpText(s);
}
void describe(juce::Component& c, const BilingualText& help) {
    describe(c, juce::String(Text(help)));
}
// Barlow Condensed, embedded (plugin/fonts, SIL Open Font License).
juce::Font lettering(float size) {
    static const auto semi = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf,
                                                                     BinaryData::BarlowCondensedSemiBold_ttfSize);
    return juce::Font(juce::FontOptions(semi).withHeight(size));
}
void print(juce::Graphics& g, const juce::String& s, float x, float y, float size,
           juce::Justification j = juce::Justification::centred) {
    g.setFont(lettering(size));
    const juce::Rectangle<float> r = j == juce::Justification::centredLeft ? juce::Rectangle<float>(x, y - 12, 160, 24)
                                     : j == juce::Justification::centredRight
                                         ? juce::Rectangle<float>(x - 160, y - 12, 160, 24)
                                         : juce::Rectangle<float>(x - 80, y - 12, 160, 24);
    g.drawText(s, r, j, false);
}
void glow(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour) {
    g.setGradientFill(juce::ColourGradient(colour, c, colour.withAlpha(0.0f), c.translated(r, 0), true));
    g.fillEllipse(juce::Rectangle<float>(2 * r, 2 * r).withCentre(c));
}
void focusRing(juce::Graphics& g, const juce::Component& c, float corner = 6) {
    if (c.hasKeyboardFocus(false)) {
        g.setColour(kAmber);
        g.drawRoundedRectangle(c.getLocalBounds().toFloat().reduced(1), corner, 1.5f);
    }
}
} // namespace

// ---- knobs

AmpLook::AmpLook() {
    setDefaultSansSerifTypeface(lettering(16).getTypefacePtr());
}
juce::Label* AmpLook::createSliderTextBox(juce::Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(lettering(16.5f));
    return l;
}

void AmpLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                               juce::Slider& s) {
    const auto c = juce::Rectangle<int>(x, y, w, h).toFloat().getCentre();
    const float k = float(s.getProperties().getWithDefault("scale", 1.0));
    // the scale is silk-screened on the panel, under the knob and its shadow
    g.setColour(s.findColour(juce::Slider::textBoxTextColourId).withAlpha(0.85f));
    for (int i = 0; i <= 10; ++i) {
        const float a = start + (end - start) * float(i) / 10.0f;
        const bool main = i % 5 == 0;
        g.drawLine({c.getPointOnCircumference(30.5f * k, a), c.getPointOnCircumference((main ? 36.5f : 34.5f) * k, a)},
                   main ? 1.6f : 1.0f);
    }
    if (s.hasKeyboardFocus(true)) {
        g.setColour(kAmber);
        g.drawEllipse(juce::Rectangle<float>(78 * k, 78 * k).withCentre(c), 1.5f);
    }
    const int f = juce::jlimit(0, kFrames - 1, juce::roundToInt(pos * float(kFrames - 1))), n = kKnob * 2;
    const auto to = juce::Rectangle<float>(kKnob * k, kKnob * k).withCentre({std::round(c.x), std::round(c.y)});
    draw(g, PICTURE(knob_png).getClippedImage({f % kColumns * n, f / kColumns * n, n, n}), to);
}

KnobView::KnobView(SnakebiteProcessor& p, const Knob& knob, juce::Colour ink, float scale) {
    const juce::String id = knob.id, label = knob.label;
    describe(*this, knob.help);
    slider.setHelpText(juce::String(Text(knob.help)));
    slider.getProperties().set("scale", scale);
    title.setText(label.toUpperCase(), juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(lettering(15.8f));
    title.setBorderSize({});
    title.setColour(juce::Label::textColourId, ink);
    addAndMakeVisible(title);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 18);
    slider.setColour(juce::Slider::textBoxTextColourId, ink);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setMouseDragSensitivity(180);
    slider.setTitle(label);
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, id, slider);
    if (auto* a = p.state.getParameter(id))
        slider.setDoubleClickReturnValue(true, a->convertFrom0to1(a->getDefaultValue()));
}
void KnobView::resized() {
    auto b = getLocalBounds();
    title.setBounds(b.removeFromTop(16));
    slider.setBounds(b);
}

// ---- hardware

Tape::Tape(const juce::String& what, float d, int s, float c) : juce::Button(what), degrees(d), cap(c), seed(s) {
    setBufferedToImage(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}
void Tape::write(const juce::String& s) {
    if (s != words) {
        words = s;
        setTitle(getName() + ": " + s);
        repaint();
    }
}
void Tape::paintButton(juce::Graphics& g, bool over, bool down) {
    const auto r = getLocalBounds().toFloat();
    if (over || down) {
        juce::Path p;
        p.addRectangle(r.reduced(5, 6));
        p.applyTransform(
            juce::AffineTransform::rotation(juce::degreesToRadians(degrees), r.getCentreX(), r.getCentreY()));
        g.setColour(juce::Colours::white.withAlpha(down ? 0.10f : 0.18f));
        g.fillPath(p);
    }
    if (words.isNotEmpty()) {
        g.setColour(kMarker);
        g.fillPath(marker::write(words, r.getCentre(), r.getWidth() - 20, cap, degrees, seed));
    }
    focusRing(g, *this);
}

void Toggle::paintButton(juce::Graphics& g, bool, bool) {
    draw(g, getToggleState() ? PICTURE(toggleon_png) : PICTURE(toggleoff_png),
         juce::Rectangle<float>(44.4f, 71.0f).withCentre(getLocalBounds().toFloat().getCentre()));
    focusRing(g, *this);
}

bool HotSpot::hitTest(int x, int y) {
    return getLocalBounds().toFloat().getCentre().getDistanceFrom({float(x), float(y)}) <= radius + 3;
}
void HotSpot::paintButton(juce::Graphics& g, bool over, bool down) {
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto disc = juce::Rectangle<float>(2 * radius, 2 * radius).withCentre(c);
    if (down) {
        g.setColour(juce::Colours::black.withAlpha(0.32f));
        g.fillEllipse(disc);
    } else if (over)
        glow(g, c, radius, juce::Colours::white.withAlpha(0.16f));
    if (hasKeyboardFocus(false)) {
        g.setColour(kAmber);
        g.drawEllipse(disc.reduced(1), 1.5f);
    }
}
void Lamp::paint(juce::Graphics& g) {
    if (state == 0)
        return;
    const auto c = getLocalBounds().toFloat().getCentre();
    glow(g, c, float(getWidth()) * 0.5f,
         (state == 1 ? juce::Colour(0xffffa020) : juce::Colour(0xffff3010)).withAlpha(big ? 0.55f : 0.42f));
    draw(g,
         big          ? PICTURE(lampboard_png)
         : state == 1 ? PICTURE(lampamber_png)
                      : PICTURE(lampred_png),
         juce::Rectangle<float>(20, 20).withCentre(c));
}

CabSelector::CabSelector(SnakebiteProcessor& p) : amp(p) {
    setWantsKeyboardFocus(true);
    setTitle("Cabinet");
    attachment = std::make_unique<juce::ParameterAttachment>(*p.state.getParameter("cabinet"), [this](float v) {
        for (int i = 0; i < kPositions; ++i)
            if (kCabParam[i] == juce::roundToInt(v))
                position = i;
        setDescription(kCabName[position]);
        repaint();
    });
    attachment->sendInitialUpdate();
}
void CabSelector::choose(int i) {
    i = juce::jlimit(0, kPositions - 1, i);
    if (i == 4 && amp.impulseName().isEmpty() && onNeedsImpulse) {
        onNeedsImpulse();
        return;
    }
    if (i != position)
        attachment->setValueAsCompleteGesture(float(kCabParam[i]));
}
void CabSelector::paint(juce::Graphics& g) { // knob centre at (80, 81)
    const juce::Point<float> c(80, 81);
    for (int i = 0; i < kPositions; ++i) {
        const float a = juce::degreesToRadians(kCabAngle[i]), s = std::sin(a), k = std::cos(a);
        g.setColour(i == position ? kCream : kCream.withAlpha(0.72f));
        g.drawLine({c.translated(37 * s, -37 * k), c.translated(42 * s, -42 * k)}, 1.5f);
        print(g, kCabName[i],
              c.x + 46 * s +
                  (i < 2   ? -2.0f
                   : i > 2 ? 2.0f
                           : 0.0f),
              c.y - (i == 2 ? 50.0f : 46 * k), 13.5f,
              i < 2   ? juce::Justification::centredRight
              : i > 2 ? juce::Justification::centredLeft
                      : juce::Justification::centred);
    }
    draw(g, PICTURE(selector_png).getClippedImage({position * 168, 0, 168, 168}),
         juce::Rectangle<float>(84, 84).withCentre(c));
    if (hasKeyboardFocus(false)) {
        g.setColour(kAmber);
        g.drawEllipse(juce::Rectangle<float>(52, 52).withCentre(c), 1.5f);
    }
}
void CabSelector::mouseDown(const juce::MouseEvent& e) {
    const auto d = e.position - juce::Point<float>(80, 81);
    if (d.getDistanceFromOrigin() < 24) {
        choose((position + 1) % kPositions);
        return;
    }
    const float a = juce::radiansToDegrees(std::atan2(d.x, -d.y));
    int best = 0;
    for (int i = 1; i < kPositions; ++i)
        if (std::abs(a - kCabAngle[i]) < std::abs(a - kCabAngle[best]))
            best = i;
    choose(best);
}
void CabSelector::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    wheel += w.deltaY;
    if (std::abs(wheel) > 0.15f) {
        choose(position + (wheel > 0 ? 1 : -1));
        wheel = 0;
    }
}
bool CabSelector::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey) {
        choose(position + 1);
        return true;
    }
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey) {
        choose(position - 1);
        return true;
    }
    return false;
}

void LampButton::paintButton(juce::Graphics& g, bool over, bool) {
    const auto text = getName().toUpperCase();
    const float w = juce::GlyphArrangement::getStringWidth(lettering(17.0f), text),
                x = (float(getWidth()) - w - 18) * 0.5f, y = float(getHeight()) * 0.5f;
    const juce::Point<float> c(x + 5, y);
    const bool on = getToggleState();
    if (on) {
        glow(g, c, 13, juce::Colour(0x66ff3010));
        draw(g, PICTURE(lampred_png), juce::Rectangle<float>(20, 20).withCentre(c));
    } else {
        g.setColour(juce::Colour(0xffa59c8e));
        g.fillEllipse(juce::Rectangle<float>(12, 12).withCentre(c));
        g.setColour(juce::Colour(0xff4a0f0b));
        g.fillEllipse(juce::Rectangle<float>(7.6f, 7.6f).withCentre(c));
    }
    g.setColour(on || over ? kCream : kCream.withAlpha(0.72f));
    g.setFont(lettering(17.0f));
    g.drawText(text, juce::Rectangle<float>(x + 18, 0, w + 4, float(getHeight())), juce::Justification::centredLeft,
               false);
    focusRing(g, *this);
}

// ---- the sheet of paper

Sheet::Sheet() {
    setWantsKeyboardFocus(true);
    setTitle("Menu");
}
void Sheet::show(const juce::String& t, std::vector<Row> r, juce::Point<int> near) {
    title = t;
    rows = std::move(r);
    typing = false;
    done = {};
    place(near);
}
void Sheet::ask(const juce::String& t, const juce::String& start, std::function<void(juce::String)> f,
                juce::Point<int> near) {
    title = t;
    typed = start;
    done = std::move(f);
    typing = true;
    rows = {{Text{"Salva", "Save"},
             [this] {
                 const auto f2 = done;
                 const auto name = typed.trim();
                 close();
                 if (f2)
                     f2(name);
             }},
            {Text{"Annulla", "Cancel"}, [] {}}};
    place(near);
}
void Sheet::place(juce::Point<int> near) {
    content = 0;
    for (auto& r : rows)
        content += 34 + (r.gap ? 14 : 0);
    const int h = juce::jmin(640, 62 + (typing ? 86 : 0) + content + 20);
    paper = juce::Rectangle<int>(360, h).withCentre(near).constrainedWithin(getLocalBounds().reduced(24));
    hot = -1;
    scroll = 0;
    setVisible(true);
    toFront(true);
    repaint();
}
void Sheet::close() {
    setVisible(false);
    typing = false;
    if (auto* p = getParentComponent())
        p->grabKeyboardFocus();
}
juce::Rectangle<int> Sheet::rowBounds(int i) const {
    int y = paper.getY() + 62 + (typing ? 86 : 0) - scroll;
    for (int k = 0; k < i; ++k)
        y += 34 + (rows[size_t(k)].gap ? 14 : 0);
    return {paper.getX() + 18, y + (rows[size_t(i)].gap ? 14 : 0), paper.getWidth() - 36, 34};
}
int Sheet::rowAt(juce::Point<int> p) const {
    if (p.y < paper.getY() + 56 || p.y > paper.getBottom() - 8)
        return -1;
    for (int i = 0; i < int(rows.size()); ++i)
        if (rows[size_t(i)].act && rowBounds(i).contains(p))
            return i;
    return -1;
}
void Sheet::pick(int i) {
    if (i < 0 || i >= int(rows.size()) || ! rows[size_t(i)].act)
        return;
    const auto act = rows[size_t(i)].act;
    if (! (typing && i == 0))
        close();
    act();
}
void Sheet::mouseMove(const juce::MouseEvent& e) {
    const int i = rowAt(e.getPosition());
    setMouseCursor(i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (i != hot) {
        hot = i;
        repaint(paper);
    }
}
void Sheet::mouseUp(const juce::MouseEvent& e) {
    if (! paper.contains(e.getPosition()))
        close();
    else
        pick(rowAt(e.getPosition()));
}
void Sheet::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    const int room = content + 82 + (typing ? 86 : 0) - paper.getHeight();
    if (room > 0) {
        scroll = juce::jlimit(0, room, scroll - juce::roundToInt(w.deltaY * 200));
        repaint(paper);
    }
}
bool Sheet::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::escapeKey) {
        close();
        return true;
    }
    if (k == juce::KeyPress::returnKey) {
        pick(typing && hot < 0 ? 0 : hot);
        return true;
    }
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::upKey) {
        const int n = int(rows.size()), d = k == juce::KeyPress::downKey ? 1 : -1;
        int i = hot;
        for (int t = 0; t < n; ++t) {
            i = (i + d + n) % n;
            if (rows[size_t(i)].act)
                break;
        }
        hot = i;
        const auto r = rowBounds(i);
        if (r.getBottom() > paper.getBottom() - 12)
            scroll += r.getBottom() - paper.getBottom() + 12;
        if (r.getY() < paper.getY() + 60)
            scroll = juce::jmax(0, scroll - (paper.getY() + 60 - r.getY()));
        repaint(paper);
        return true;
    }
    if (! typing)
        return false;
    if (k == juce::KeyPress::backspaceKey)
        typed = typed.dropLastCharacters(1);
    else if (k == juce::KeyPress('v', juce::ModifierKeys::commandModifier, 0))
        typed = (typed + juce::SystemClipboard::getTextFromClipboard().upToFirstOccurrenceOf("\n", false, false))
                    .substring(0, 16);
    else if (const auto c = k.getTextCharacter(); c >= ' ' && c != 127 && ! k.getModifiers().isCommandDown()) {
        if (typed.length() < 16)
            typed += juce::String::charToString(c);
    } else
        return false;
    typed = typed.toUpperCase();
    hot = -1;
    repaint(paper);
    return true;
}
void Sheet::paint(juce::Graphics& g) {
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillAll();
    juce::Graphics::ScopedSaveState outer(g);
    const auto r = paper.toFloat();
    g.addTransform(juce::AffineTransform::rotation(-0.007f, r.getCentreX(), r.getCentreY()));
    juce::Path edge;
    edge.addRectangle(r);
    juce::DropShadow(juce::Colours::black.withAlpha(0.65f), 26, {4, 12}).drawForPath(g, edge);
    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(edge);
        draw(g, PICTURE(paper_jpg), {r.getX(), r.getY(), 460, 640});
        g.setColour(juce::Colours::black.withAlpha(0.18f));
        g.drawRect(r, 1.0f);
    }
    const juce::Colour red(0xe0a3231a);
    const float left = r.getX() + 24;
    auto hand = [&](const juce::String& s, float y, float cap, juce::Colour c, float maxW) { // left aligned
        const auto p = marker::write(s, {0, 0}, maxW, cap, 0, 3);
        const auto b = p.getBounds();
        g.setColour(c);
        g.fillPath(p, juce::AffineTransform::translation(left - b.getX(), y));
        return b.getWidth();
    };
    const float w = hand(title, r.getY() + 32, 22, red, r.getWidth() - 48);
    {
        juce::Path line;
        line.startNewSubPath(left, r.getY() + 49);
        line.quadraticTo(left + w * 0.5f, r.getY() + 52, left + w, r.getY() + 47);
        g.setColour(red);
        g.strokePath(line, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (typing) {
        const float y = r.getY() + 92, tw = typed.isEmpty() ? 0 : hand(typed, y, 30, kMarker, r.getWidth() - 60);
        g.setColour(kMarker);
        g.fillRect(left + tw + 5, y - 15, 2.5f, 30.0f);
        g.setColour(kInk.withAlpha(0.35f));
        g.fillRect(left, y + 24, r.getWidth() - 48, 1.2f);
    }
    g.reduceClipRegion(paper.withTrimmedTop(56 + (typing ? 74 : 0)).withTrimmedBottom(8));
    for (int i = 0; i < int(rows.size()); ++i) {
        const auto& row = rows[size_t(i)];
        const auto b = rowBounds(i).toFloat();
        if (b.getBottom() < r.getY() || b.getY() > r.getBottom())
            continue;
        if (i == hot) {
            g.setColour(juce::Colour(0x50ffd23a));
            g.fillRect(b.reduced(2, 4));
        } // highlighter
        const float rw =
            hand(row.text, b.getCentreY(), 17, row.act ? kMarker : kMarker.withAlpha(0.4f), r.getWidth() - 80);
        if (row.marked) {
            juce::Path tickMark;
            const float x = left + rw + 14, y = b.getCentreY();
            tickMark.startNewSubPath(x, y);
            tickMark.lineTo(x + 5, y + 7);
            tickMark.lineTo(x + 17, y - 9);
            g.setColour(red);
            g.strokePath(tickMark,
                         juce::PathStrokeType(3.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
    }
}

// ---- tuner

TunerView::TunerView(SnakebiteProcessor& p) : amp(p), a4(int(p.state.state.getProperty("tunerA", 440))) {
    mute.setToggleState(true, juce::dontSendNotification);
    mute.onClick = [this] {
        amp.chain.muted = mute.getToggleState();
    };
    lower.onClick = [this] {
        shift(-1);
    };
    higher.onClick = [this] {
        shift(1);
    };
    describe(mute, Text{"Silenzia l'uscita durante l'accordatura", "Mutes the output while tuning"});
    describe(lower, Text{"Abbassa il La di riferimento", "Lowers the reference pitch"});
    describe(higher, Text{"Alza il La di riferimento", "Raises the reference pitch"});
    for (auto* b : std::initializer_list<juce::Component*>{&mute, &lower, &higher})
        addAndMakeVisible(b);
}
TunerView::~TunerView() {
    amp.chain.muted = false;
} // closing the window must never leave the amp silent
void TunerView::shift(int d) {
    a4 = juce::jlimit(425, 455, a4 + d);
    amp.state.state.setProperty("tunerA", a4, nullptr);
    filled = 0;
    repaint();
}
void TunerView::visibilityChanged() {
    amp.chain.muted = isVisible() && mute.getToggleState();
    filled = 0;
    note = -1;
    if (isVisible())
        startTimerHz(30);
    else
        stopTimer();
}
void TunerView::resized() {
    const int x = getWidth() - 84;
    lower.setBounds(x - 62, 40, 30, 30);
    higher.setBounds(x + 32, 40, 30, 30);
    mute.setBounds(x - 62, 88, 124, 26);
}
void TunerView::update() {
    const double hz = amp.chain.tuner.pitch();
    if (hz <= 0) {
        if (++silent > 12) {
            note = -1;
            filled = 0;
        }
        repaint();
        return;
    } // hold through short gaps
    silent = 0;
    const double exact = 69.0 + 12.0 * std::log2(hz / a4);
    const int heard = juce::roundToInt(exact);
    if (heard != note && std::abs(exact - note) > 0.6) {
        note = heard;
        filled = 0;
    }
    recent[size_t(filled++ % 5)] = (exact - note) * 100.0;
    auto sorted = recent;
    const int n = std::min(filled, 5);
    std::sort(sorted.begin(), sorted.begin() + n);
    cents = sorted[size_t(n / 2)];
    repaint();
}
void TunerView::paint(juce::Graphics& g) {
    const auto glass = getLocalBounds().toFloat().reduced(1);
    g.setGradientFill(
        juce::ColourGradient(juce::Colour(0xff1b1917), 0, 0, juce::Colour(0xff080706), 0, glass.getHeight(), false));
    g.fillRoundedRectangle(glass, 4);
    g.setColour(juce::Colour(0xff050404));
    g.drawRoundedRectangle(glass, 4, 2);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawLine(glass.getX() + 6, glass.getBottom(), glass.getRight() - 6, glass.getBottom(), 1);
    auto b = getLocalBounds().reduced(24, 30);
    b.removeFromRight(150);
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const bool heard = note >= 0, tuned = heard && std::abs(cents) < 3.0;
    const auto good = juce::Colour(0xff8fe08a);
    auto left = b.removeFromLeft(130);
    g.setColour(! heard ? kCream.withAlpha(0.35f) : tuned ? good : kCream);
    g.setFont(lettering(85.0f));
    g.drawText(heard ? names[note % 12] : "-", left.removeFromLeft(90), juce::Justification::centredRight);
    if (heard) {
        g.setFont(lettering(27.0f));
        g.drawText(juce::String(note / 12 - 1), left.withTrimmedTop(left.getHeight() / 2).withTrimmedLeft(6),
                   juce::Justification::topLeft);
    }
    auto scale = b.withTrimmedLeft(24).withTrimmedRight(16).toFloat();
    const float mid = scale.getCentreX(), y = scale.getY() + 12, h = 38;
    for (int c = -50; c <= 50; c += 5) {
        const float x = mid + scale.getWidth() * float(c) / 104.0f, len = c == 0        ? h
                                                                          : c % 25 == 0 ? h * 0.75f
                                                                                        : h * 0.45f;
        g.setColour(c == 0 ? kCream : kCream.withAlpha(0.45f));
        g.fillRect(juce::Rectangle<float>(x - 1, y + h - len, 2, len));
    }
    if (heard) {
        const float x = mid + scale.getWidth() * float(juce::jlimit(-50.0, 50.0, cents)) / 104.0f;
        g.setColour(tuned ? good : kAmber);
        g.fillRoundedRectangle(x - 3, y - 6, 6, h + 12, 3);
    }
    const juce::String say = ! heard ? juce::String(Text{"Nessun segnale", "No signal"})
                             : tuned
                                 ? juce::String(Text{"Accordata", "In tune"})
                                 : (cents < 0 ? Text{"Calante di ", "Flat by "} : Text{"Crescente di ", "Sharp by "}) +
                                       juce::String(std::abs(juce::roundToInt(cents))) + " cent" +
                                       (lang::italian() || std::abs(juce::roundToInt(cents)) == 1 ? "" : "s");
    g.setColour(tuned ? good : kCream);
    g.setFont(lettering(23.0f));
    g.drawText(say, scale.withTrimmedTop(h + 20), juce::Justification::centredTop);
    const float x = float(getWidth()) - 84;
    g.setColour(kCream);
    print(g, "A " + juce::String(a4), x, 55, 20);
    print(g, juce::String::fromUTF8("−"), x - 47, 55, 22);
    print(g, "+", x + 47, 55, 22);
}

// ---- the window

SnakebiteEditor::SnakebiteEditor(SnakebiteProcessor& p)
    : AudioProcessorEditor(p),
      bank(p, std::make_unique<FilePresetStore>(FilePresetStore::defaultFolder())),
      presetTape("Preset", -2.2f, 5, 26),
      impulseTape("Impulse response", 1.6f, 8, 23),
      cabinet(p),
      amp(p),
      tuner(p) {
    setLookAndFeel(&look);
    setWantsKeyboardFocus(true);
    setOpaque(true);
    for (auto& k : kLeadKnobs)
        addChildComponent(lead.add(new KnobView(p, k, kInk)));
    addChildComponent(lead.add(new KnobView(p, kPresetVolume, kInk)));
    for (auto& k : kSideKnobs)
        addChildComponent(side.add(new KnobView(p, k, kCream)));
    for (auto& k : kFxKnobs)
        addChildComponent(fx.add(new KnobView(p, k, kCream, 0.86f)));
    for (auto& d : kPedals) {
        addChildComponent(pedalLamps.add(new Lamp(true)));
        auto* b = pedals.add(new HotSpot(d.label, 33));
        b->setClickingTogglesState(true);
        b->setTriggeredOnMouseDown(true);
        describe(*b, d.help);
        addChildComponent(b);
        pedalAttachments.add(new juce::AudioProcessorValueTreeState::ButtonAttachment(p.state, d.id, *b));
        b->onStateChange = [this] {
            refreshPedals();
        };
    }
    for (int i = 0; i < PresetBank::kSlots; ++i) {
        addChildComponent(lamps.add(new Lamp(true)));
        auto* s = switches.add(new HotSpot("Footswitch " + juce::String(i + 1), 33));
        addChildComponent(s);
        s->onClick = [this, i] {
            if (const auto n = bank.slot(i); n.isNotEmpty())
                loadPreset(n);
            else
                openSlot(i);
        };
        s->setTriggeredOnMouseDown(true);
        auto* t = strips.add(new Tape("Footswitch " + juce::String(i + 1), kTapeAngle[i], i + 3, 27));
        addChildComponent(t);
        t->onClick = [this, i] {
            openSlot(i);
        };
        describe(*s, Text{"Richiama il preset assegnato", "Recalls the assigned preset"});
        describe(
            *t, Text{"Assegna o salva un preset su questo footswitch", "Assigns or saves a preset to this footswitch"});
    }
    for (auto* c :
         std::initializer_list<juce::Component*>{&presetTape, &impulseTape, &cabinet, &tunerSwitch, &setButton,
                                                 &toBoard, &toPedals, &toAmp, &inLamp, &outLamp, &tuner})
        addChildComponent(c);
    presetTape.onClick = [this] {
        openPresets();
    };
    impulseTape.onClick = [this] {
        chooseImpulse();
    };
    cabinet.onNeedsImpulse = [this] {
        chooseImpulse();
    };
    tunerSwitch.onClick = [this] {
        updateVisibility();
    };
    setButton.onClick = [this] {
        levelTicks = 150;
        levelPeak = 0;
    };
    toBoard.onClick = [this] {
        show(View::Board);
    };
    toPedals.onClick = [this] {
        show(View::Pedals);
    };
    toAmp.onClick = [this] {
        show(View::Amp);
    };
    describe(presetTape, Text{"Gestione dei preset. L'asterisco indica modifiche non salvate",
                              "Preset management. The asterisk marks unsaved changes"});
    describe(impulseTape,
             Text{"Carica una risposta all'impulso (WAV o AIFF)", "Loads an impulse response (WAV or AIFF)"});
    describe(cabinet, Text{"Appetite, Illusion e Apocalyptic ricreano le casse dei dischi. IR usa il file caricato",
                           "Appetite, Illusion and Apocalyptic recreate the album cabinets. IR uses the loaded file"});
    describe(toPedals, Text{"Apre i pedali", "Opens the pedals"});
    describe(tunerSwitch, Text{"Accordatore", "Tuner"});
    describe(setButton, Text{"Regola il livello di ingresso: suonare forte per 5 secondi",
                             "Sets the input level: play hard for 5 seconds"});
    describe(toBoard, Text{"Apre i footswitch", "Opens the footswitches"});
    describe(toAmp, Text{"Torna all'ampli", "Back to the amp"});
    help.setFont(lettering(19.0f));
    help.setJustificationType(juce::Justification::centred);
    help.setColour(juce::Label::textColourId, kCream);
    help.setBorderSize({});
    help.setMinimumHorizontalScale(0.85f);
    help.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(help);
    addChildComponent(sheet);
    sendLookAndFeelChange();
    setSize(kWidth, kHeight);
    updateVisibility();
    refresh();
    updateHelp();
    startTimerHz(30);
}
SnakebiteEditor::~SnakebiteEditor() {
    setLookAndFeel(nullptr);
}

TunerView& SnakebiteEditor::showTuner() {
    tunerSwitch.setToggleState(true, juce::dontSendNotification);
    updateVisibility();
    return tuner;
}
void SnakebiteEditor::show(View v) {
    view = v;
    updateVisibility();
    refresh();
    grabKeyboardFocus();
}
void SnakebiteEditor::updateVisibility() {
    const bool amplifier = view == View::Amp, board = view == View::Board, effects = view == View::Pedals;
    for (auto* k : lead)
        k->setVisible(amplifier);
    for (auto* k : side)
        k->setVisible(amplifier);
    for (auto* c : std::initializer_list<juce::Component*>{&presetTape, &impulseTape, &cabinet, &setButton, &inLamp,
                                                           &outLamp, &tunerSwitch, &toBoard, &toPedals})
        c->setVisible(amplifier);
    for (auto* c : switches)
        c->setVisible(board);
    for (auto* c : strips)
        c->setVisible(board);
    for (auto* c : lamps)
        c->setVisible(board);
    for (auto* k : fx)
        k->setVisible(effects);
    for (auto* c : pedals)
        c->setVisible(effects);
    for (auto* c : pedalLamps)
        c->setVisible(effects);
    toAmp.setVisible(! amplifier);
    tuner.setVisible(amplifier && tunerSwitch.getToggleState());
    help.setBounds(amplifier ? juce::Rectangle<int>(62, 683, 800, 28)
                             : juce::Rectangle<int>(62, 701, kWidth - 124, 21));
    repaint();
}

void SnakebiteEditor::resized() {
    auto centred = [](juce::Component& c, int x, int y, int w, int h) {
        c.setBounds(juce::Rectangle<int>(w, h).withCentre({x, y}));
    };
    for (int i = 0; i < lead.size(); ++i)
        lead[i]->setBounds(130 + 84 * i - 46, 322, 92, 122);
    for (int i = 0; i < side.size(); ++i)
        side[i]->setBounds(84 + 82 * i, 530, 82, 122);
    for (int i = 0, k = 0; i < pedals.size();
         ++i) { // two knobs side by side, a third below, or one alone in the middle
        const int x = slotCentre(i).x, n = kPedals[i].knobs;
        const juce::Point<int> at[3][3] = {{{0, 332}}, {{-38, 332}, {38, 332}}, {{-38, 280}, {38, 280}, {0, 398}}};
        for (int j = 0; j < n; ++j)
            centred(*fx[k++], x + at[n - 1][j].x, at[n - 1][j].y, 74, 114);
        centred(*pedals[i], x, 592, 76, 76);
        centred(*pedalLamps[i], x, 536, 60, 60);
    }
    centred(presetTape, 962, 282, 160, 44);
    centred(impulseTape, 787, 600, 128, 42);
    cabinet.setBounds(530, 526, 190, 134);
    centred(toPedals, 884, 596, 60, 60);
    centred(tunerSwitch, 946, 600, 46, 74);
    centred(setButton, 166, 643, 26, 26);
    centred(toBoard, 1008, 596, 60, 60);
    centred(toAmp, 985, 126, 60, 60);
    centred(inLamp, 161, 538, 34, 34);
    centred(outLamp, 489, 538, 34, 34);
    tuner.setBounds(88, 128, 794, 166);
    sheet.setBounds(getLocalBounds());
    for (int i = 0; i < switches.size(); ++i) {
        const auto c = slotCentre(i);
        centred(*switches[i], c.x, c.y, 76, 76);
        centred(*strips[i], c.x, c.y - 104, 172, 46);
        centred(*lamps[i], c.x, c.y - 56, 60, 60);
    }
}

void SnakebiteEditor::paint(juce::Graphics& g) {
    // never stretched to the window: the controls are placed in points
    draw(g,
         view == View::Board    ? PICTURE(board_jpg)
         : view == View::Pedals ? PICTURE(pedals_jpg)
                                : PICTURE(amp_jpg),
         {0, 0, float(kWidth), float(kHeight)});
    if (view != View::Amp) {
        g.setColour(kInk);
        print(g, "AMP", 948, 134, 17, juce::Justification::centredRight);
        return;
    }
    g.setColour(kCream);
    print(g, "CABINET", 610, 536, 15.8f);
    print(g, "SET", 166, 657, 12);
    print(g, "IMPULSE", 787, 538, 15.8f);
    print(g, "EFFECTS", 884, 538, 15.8f);
    print(g, "TUNER", 946, 538, 15.8f);
    print(g, "BOARD", 1008, 538, 15.8f);
    print(g, "ON", 946, 556, 12);
    print(g, "OFF", 946, 643, 12);
}

void SnakebiteEditor::say(const juce::String& m, int seconds) {
    notice = m;
    noticeTicks = seconds * 30;
    updateHelp();
}
void SnakebiteEditor::loadPreset(const juce::String& name) {
    if (const auto e = bank.load(name); e.isNotEmpty())
        say(e);
    refresh();
}

void SnakebiteEditor::refresh() {
    const auto name = bank.current();
    presetTape.write(name.isEmpty() ? juce::String(Text{"Senza nome", "Untitled"})
                                    : PresetBank::shortName(name) + (bank.modified() ? "*" : ""));
    const auto ir = amp.impulseName();
    impulseTape.write(ir.isEmpty()       ? juce::String("No IR")
                      : ir.length() > 14 ? ir.fromLastOccurrenceOf(" ", false, false).substring(0, 14)
                                         : ir);
    for (int i = 0; i < strips.size(); ++i) {
        const auto s = bank.slot(i);
        strips[i]->write(PresetBank::shortName(s));
        lamps[i]->light(s.isNotEmpty() && s == name ? 2 : 0);
    }
    refreshPedals();
}
void SnakebiteEditor::refreshPedals() {
    for (int i = 0; i < juce::jmin(pedals.size(), pedalLamps.size()); ++i)
        pedalLamps[i]->light(pedals[i]->getToggleState() ? 2 : 0);
}

void SnakebiteEditor::saveAs(juce::Point<int> near, std::function<void(juce::String)> then) {
    const auto start = PresetBank::isFactory(bank.current()) ? juce::String() : bank.current().toUpperCase();
    sheet.ask(
        Text{"Nome del preset", "Preset name"}, start,
        [this, near, then](juce::String name) {
            auto store = [this, name, then] {
                const auto e = bank.save(name);
                if (e.isNotEmpty())
                    say(e);
                else {
                    if (then)
                        then(name);
                    say(Text{"Preset salvato", "Preset saved"});
                }
                refresh();
            };
            if (name.isNotEmpty() && ! PresetBank::isFactory(name) && bank.exists(name))
                sheet.show(Text{"Sostituire ", "Replace "} + name + "?",
                           {{Text{"Sostituisci", "Replace"}, store}, {Text{"Annulla", "Cancel"}, [] {}}}, near);
            else
                store();
        },
        near);
}

void SnakebiteEditor::openPresets() {
    std::vector<Sheet::Row> r;
    const auto now = bank.current();
    const juce::Point<int> at(900, 330);
    for (auto& n : bank.factoryNames())
        r.push_back({n, [this, n] { loadPreset(n); }, n == now});
    bool first = true;
    for (auto& n : bank.userNames()) {
        r.push_back({n, [this, n] { loadPreset(n); }, n == now, first});
        first = false;
    }
    r.push_back({Text{"+ Salva come nuovo", "+ Save as new"}, [this, at] { saveAs(at); }, false, true});
    if (now.isNotEmpty() && ! PresetBank::isFactory(now)) {
        r.push_back({Text{"Aggiorna ", "Update "} + now, [this, now] {
                         const auto e = bank.save(now);
                         say(e.isEmpty() ? juce::String(Text{"Preset salvato", "Preset saved"}) : e);
                         refresh();
                     }});
        r.push_back({Text{"Rinomina", "Rename"}, [this, now, at] {
                         sheet.ask(
                             Text{"Nuovo nome", "New name"}, now,
                             [this, now](juce::String to) {
                                 const auto e = bank.rename(now, to);
                                 if (e.isNotEmpty())
                                     say(e);
                                 refresh();
                             },
                             at);
                     }});
        r.push_back({Text{"Elimina", "Delete"}, [this, now, at] {
                         sheet.show(Text{"Eliminare ", "Delete "} + now + "?",
                                    {{Text{"Sposta nel cestino", "Move to trash"},
                                      [this, now] {
                                          const auto e = bank.remove(now);
                                          say(e.isEmpty() ? juce::String(Text{"Preset eliminato", "Preset deleted"})
                                                          : e);
                                          refresh();
                                      }},
                                     {Text{"Annulla", "Cancel"}, [] {}}},
                                    at);
                     }});
    }
    sheet.show("Preset", std::move(r), at);
}

void SnakebiteEditor::openSlot(int i) {
    const auto c = slotCentre(i);
    const auto now = bank.slot(i);
    std::vector<Sheet::Row> r;
    r.push_back({Text{"+ Salva come nuovo", "+ Save as new"},
                 [this, i, c] { saveAs(c, [this, i](juce::String n) { bank.setSlot(i, n); }); }});
    if (now.isNotEmpty())
        r.push_back({Text{"Rimuovi", "Remove"}, [this, i] {
                         bank.setSlot(i, {});
                         refresh();
                     }});
    bool first = true;
    for (auto list : {bank.factoryNames(), bank.userNames()})
        for (auto& n : list) {
            r.push_back({n,
                         [this, i, n] {
                             bank.setSlot(i, n);
                             refresh();
                         },
                         n == now, first});
            first = false;
        }
    sheet.show("Footswitch " + juce::String(i + 1), std::move(r), c);
}

void SnakebiteEditor::chooseImpulse() {
    const auto last = juce::File(
        amp.state.state
            .getProperty("impulse", juce::File::getSpecialLocation(juce::File::userHomeDirectory).getFullPathName())
            .toString());
    chooser = std::make_unique<juce::FileChooser>(Text{"Carica una risposta all'impulso", "Load an impulse response"},
                                                  last, "*.wav;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& c) {
                             if (const auto f = c.getResult(); f != juce::File()) {
                                 if (const auto e = amp.loadImpulse(f); e.isNotEmpty())
                                     say(e);
                                 else {
                                     cabinet.choose(4);
                                     say(Text{"IR caricata: ", "IR loaded: "} + amp.impulseName());
                                 }
                                 refresh();
                             }
                         });
}

void SnakebiteEditor::updateHelp() {
    auto find = [this](juce::Component* c) -> juce::String {
        for (; c != nullptr && c != this; c = c->getParentComponent())
            if (c->getProperties().contains("help"))
                return c->getProperties()["help"].toString();
        return {};
    };
    juce::String t =
        levelTicks > 0 ? Text{"Suonare forte: ", "Play hard: "} + juce::String((levelTicks + 29) / 30) : notice;
    if (t.isEmpty()) {
        auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
        if (under != nullptr && isParentOf(under))
            t = find(under);
    }
    if (auto* f = getCurrentlyFocusedComponent(); t.isEmpty() && f != nullptr && isParentOf(f))
        t = find(f); // keyboard users
    if (t != help.getText())
        help.setText(t, juce::dontSendNotification);
}

void SnakebiteEditor::finishLevel() {
    const float peak = juce::Decibels::gainToDecibels(levelPeak, -100.0f);
    if (peak < -60.0f) {
        say(Text{"Nessun segnale in ingresso", "No input signal"});
        return;
    }
    if (peak > -0.3f) {
        say(Text{"Segnale in clipping: ridurre il gain dell'interfaccia", "Signal clipping: lower the interface gain"},
            8);
        return;
    }
    const float gain = juce::jlimit(-24.0f, 36.0f, amp::SignalChain::kTargetPeak - peak);
    if (auto* a = amp.state.getParameter("input")) {
        a->beginChangeGesture();
        a->setValueNotifyingHost(a->convertTo0to1(gain));
        a->endChangeGesture();
    }
    if (peak < -30.0f)
        say(Text{"Livello regolato. Segnale basso: aumentare il gain dell'interfaccia",
                 "Level set. Low signal: raise the interface gain"},
            8);
    else
        say(Text{"Livello di ingresso regolato", "Input level set"});
}

void SnakebiteEditor::timerCallback() {
    const float raw = amp.chain.inputPeak.exchange(0);
    if (levelTicks > 0) {
        levelPeak = juce::jmax(levelPeak, raw);
        if (--levelTicks == 0)
            finishLevel();
    }
    if (noticeTicks > 0 && --noticeTicks == 0)
        notice.clear();
    inLevel = juce::jmax(raw * juce::Decibels::decibelsToGain(amp.state.getRawParameterValue("input")->load()),
                         inLevel * 0.9f);
    outLevel = juce::jmax(amp.chain.outputPeak.exchange(0), outLevel * 0.9f);
    auto colour = [](float level) {
        return level >= 0.95f ? 2 : level > 0.02f ? 1 : 0;
    }; // amber from about -34 dBFS
    inLamp.light(colour(inLevel));
    outLamp.light(colour(outLevel));
    updateHelp();
    if (++tick % 6 == 0)
        refresh();
}
