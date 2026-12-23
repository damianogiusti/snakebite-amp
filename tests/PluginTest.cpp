// SnakebiteTest di.wav impulse.wav reference.wav window.png
// Drives the real plugin without a host. Presets go to a scratch folder.
#include "BinaryData.h"
#include "Editor.h"
#include "FilePresetStore.h"
#include "Fingerprint.h"
#include "RoomComparison.h"
#include "Wav.h"
#include <iostream>
// The preset bank as the plugin window makes it.
struct FileBank : PresetBank {
    explicit FileBank(SnakebiteProcessor& p)
        : PresetBank(p, std::make_unique<FilePresetStore>(FilePresetStore::defaultFolder())) {}
};

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 5)
        return 2;
    const auto home = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("snakebite-test");
    home.deleteRecursively();
    setenv("SNAKEBITE_HOME", home.getFullPathName().toRawUTF8(), 1);
    if (std::getenv("FINGERPRINT") != nullptr) {
        Fingerprint::print([](SnakebiteProcessor& p) { return std::make_unique<FileBank>(p); });
        std::cout << "room, largest difference " << roomDifference(1) << " " << roomDifference(2) << "\n";
        return 0;
    }
    int bad = 0;
    auto check = [&](bool ok, const juce::String& what) {
        std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
        bad += ! ok;
    };
    const juce::File impulse(argv[2]);
    juce::MidiBuffer midi;
    SnakebiteProcessor p;
    FileBank bank(p);
    p.setPlayConfigDetails(1, 2, 48000, 128);
    p.prepareToPlay(48000, 128);
    const auto raw = [&](const juce::String& id) {
        return p.state.getRawParameterValue(id)->load();
    };
    const auto set = [&](const juce::String& id, float v) {
        auto* a = p.state.getParameter(id);
        a->setValueNotifyingHost(a->convertTo0to1(v));
    };
    check(bank.current() == "Appetite" && ! bank.modified(), "a new instance opens on Appetite, unmodified");
    {
        bool right = true, quiet = true;
        for (auto& f : kPresets) {
            bank.load(f.name);
            right = right && juce::roundToInt(raw("cabinet")) == f.cabinet &&
                    std::abs(raw("heat") - f.values[1]) < 0.02f && ! bank.modified();
            for (auto& d : kPedals)
                quiet = quiet &&
                        (raw(d.id) < 0.5f || (juce::String(f.tape) == "Estranged" && juce::String(d.id) == "swell"));
        }
        check(right, "factory presets load with their cabinet");
        check(quiet, "factory presets leave the pedals off");
    }
    if (const char* dir = std::getenv("RENDERS"))
        for (auto& f : kPresets) { // every preset, left channel, levels matched
            SnakebiteProcessor r;
            FileBank b(r);
            r.setPlayConfigDetails(1, 2, 48000, 256);
            b.load(f.name);
            r.prepareToPlay(48000, 256);
            Wav in = readWav(argv[1]);
            double e2 = 0, top = 0;
            for (size_t k = 0; k + 256 <= in.samples.size(); k += 256) {
                juce::AudioBuffer<float> x(2, 256);
                x.clear();
                x.copyFrom(0, 0, &in.samples[k], 256);
                r.processBlock(x, midi);
                std::copy_n(x.getReadPointer(0), 256, &in.samples[k]);
            }
            for (float v : in.samples) {
                e2 += double(v) * v;
                top = std::max(top, double(std::abs(v)));
            }
            const double g = std::min(0.126 / std::sqrt(e2 / double(in.samples.size())), 0.89 / top);
            for (float& v : in.samples)
                v = float(v * g);
            writeWav(std::string(dir) + "/" + f.tape + ".wav", in);
        }
    // loudness as heard (ITU-R BS.1770, gated), every preset through the whole plugin
    const auto loudness = [&](const Preset& f, const char* di, bool levelled) {
        SnakebiteProcessor r;
        FileBank b(r);
        r.setPlayConfigDetails(1, 2, 48000, 256);
        b.load(f.name);
        for (const char* id : {"swell"})
            r.state.getParameter(id)->setValueNotifyingHost(0);
        if (! levelled)
            r.state.getParameter("pvol")->setValueNotifyingHost(0.5f);
        r.prepareToPlay(48000, 256);
        const Wav in = readWav(di);
        const size_t from = 48000 * 4, len = 48000 * 12;
        std::vector<double> blocks;
        double acc = 0, top = 0;
        size_t count = 0;
        amp::Biquad shelf, high;
        shelf.b0 = 1.53512485958697;
        shelf.b1 = -2.69169618940638;
        shelf.b2 = 1.19839281085285;
        shelf.a1 = -1.69065929318241;
        shelf.a2 = 0.73248077421585;
        high.b0 = 1;
        high.b1 = -2;
        high.b2 = 1;
        high.a1 = -1.99004745483398;
        high.a2 = 0.99007225036621;
        for (size_t k = from; k + 256 <= std::min(in.samples.size(), from + len); k += 256) {
            juce::AudioBuffer<float> x(2, 256);
            x.clear();
            x.copyFrom(0, 0, &in.samples[k], 256);
            r.processBlock(x, midi);
            top = std::max(top, double(x.getMagnitude(0, 256)));
            for (int i = 0; i < 256; ++i) {
                const double y = high.process(shelf.process(double(x.getSample(0, i))));
                acc += y * y;
                if (++count == 19200) {
                    blocks.push_back(2 * acc / 19200);
                    acc = 0;
                    count = 0;
                }
            }
        }
        double mean = 0;
        int m = 0;
        for (double v : blocks)
            if (v > 1e-7) {
                mean += v;
                ++m;
            }
        mean /= std::max(1, m);
        double s2 = 0;
        int n2 = 0;
        for (double v : blocks)
            if (v > mean * 0.1) {
                s2 += v;
                ++n2;
            }
        return std::pair<double, double>(-0.691 + 10 * std::log10(s2 / std::max(1, n2)), top);
    };
    if (argc > 5) {
        double lo = 99, hi = -99, top = 0;
        for (auto& f : kPresets) {
            double a = 0;
            for (const char* di : {argv[1], argv[5]}) {
                const auto [l, t] = loudness(f, di, true);
                a += l / 2;
                top = std::max(top, t);
            }
            if (std::getenv("LEVELS")) {
                double raw0 = 0;
                std::cout << "      " << f.tape;
                for (const char* di : {argv[1], argv[5]}) {
                    const auto l = loudness(f, di, false).first;
                    raw0 += l / 2;
                    std::cout << "  " << juce::String(l, 1);
                }
                std::cout << "  mean at 5: " << juce::String(raw0, 2) << "  now " << juce::String(a, 2) << std::endl;
            }
            lo = std::min(lo, a);
            hi = std::max(hi, a);
        }
        check(hi - lo < 0.5, "factory presets are equally loud, LUFS apart " + juce::String(hi - lo, 2));
        check(top < 1, "and none clips, peak " + juce::String(top, 2));
    }
    const auto neutral = [&] {
        bank.load("Appetite");
        set("cabinet", 2);
        set("room", 0);
        set("pvol", 5);
    };
    check(roomDifference(2) == 0 && roomDifference(1) < 1.0e-6f, "the room sounds like the one it was approved with");
    neutral();
    const auto err = p.loadImpulse(impulse);
    check(err.isEmpty(), "impulse loads " + err);
    p.prepareToPlay(48000, 128); // start from rest with everything in place
    const Wav di = readWav(argv[1]), ref = readWav(argv[3]);
    const size_t n = std::min<size_t>(di.samples.size(), 480000);
    std::vector<float> out;
    const size_t sizes[] = {128, 64, 333, 17, 128};
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (size_t i = 0, k = 0; i < n; ++k) {
        const size_t c = std::min(sizes[k % 5], n - i);
        juce::AudioBuffer<float> b(2, int(c));
        b.clear();
        b.copyFrom(0, 0, &di.samples[i], int(c));
        p.processBlock(b, midi);
        out.insert(out.end(), b.getReadPointer(1), b.getReadPointer(1) + c);
        i += c;
    }
    std::cout << "      cpu "
              << juce::String((juce::Time::getMillisecondCounterHiRes() - t0) / (double(n) / 48.0) * 100, 1)
              << "% of one core\n";
    double ab = 0, aa = 0, bb = 0, pk = 0;
    for (size_t i = 0; i < n; ++i) {
        ab += double(out[i]) * ref.samples[i];
        aa += double(out[i]) * out[i];
        bb += double(ref.samples[i]) * ref.samples[i];
        pk = std::max(pk, double(std::abs(out[i])));
    }
    const double residual = 10 * std::log10(1 - ab * ab / (aa * bb) + 1e-12);
    check(residual < -60, "same sound as the approved render, residual dB " + juce::String(residual, 1));
    check(pk < 1, "no clipping, peak " + juce::String(pk, 2));

    // the player's own presets
    set("gain", 8.3f);
    set("delay", 1);
    set("input", 6);
    set("output", -4);
    check(bank.modified(), "turning a knob marks the preset as modified");
    check(bank.save("Blues").isEmpty() && bank.current() == "Blues" && ! bank.modified() &&
              bank.userNames().contains("Blues"),
          "saves a preset");
    set("input", 1);
    set("output", 2);
    bank.load("UYI");
    bank.load("Blues");
    check(std::abs(raw("gain") - 8.3f) < 0.02f && raw("delay") > 0.5f && juce::roundToInt(raw("cabinet")) == 2 &&
              p.impulseName() == impulse.getFileNameWithoutExtension(),
          "recalls knobs, pedals, cabinet and impulse");
    check(std::abs(raw("input") - 1) < 0.1f && std::abs(raw("output") - 2) < 0.1f, "leaves Input and Output alone");
    check(bank.save("appetite").isNotEmpty() && bank.save("  ").isNotEmpty() && bank.remove("UYI").isNotEmpty(),
          "factory presets are protected");
    bank.setSlot(6, "Blues");
    check(bank.rename("Blues", juce::String::fromUTF8("Perché / no")).isEmpty() &&
              bank.slot(6) == juce::String::fromUTF8("Perché / no") && FileBank(p).slot(6) == bank.slot(6) &&
              bank.current() == bank.slot(6),
          "renames, and the footswitch follows, on disk too");
    {
        juce::MemoryBlock m;
        p.getStateInformation(m);
        SnakebiteProcessor q;
        q.setStateInformation(m.getData(), int(m.getSize()));
        FileBank b(q);
        check(std::abs(q.state.getRawParameterValue("gain")->load() - 8.3f) < 0.02f &&
                  q.impulseName() == p.impulseName() && b.current() == bank.current() && ! b.modified(),
              "session restores knobs, impulse and preset name");
    }
    {
        juce::XmlElement old("Snakebite");
        for (auto [id, v] : {std::pair{"channel", 0.0}, {"cVolume", 9.0}, {"gain", 6.0}}) {
            auto* e = old.createNewChildElement("PARAM");
            e->setAttribute("id", id);
            e->setAttribute("value", v);
        }
        juce::MemoryBlock m;
        juce::AudioProcessor::copyXmlToBinary(old, m);
        SnakebiteProcessor q;
        q.setStateInformation(m.getData(), int(m.getSize()));
        check(std::abs(q.state.getRawParameterValue("gain")->load() - 6) < 0.02f,
              "sessions from before the clean channel went still open");
    }
    {
        set("pvol", 8);
        auto f = home.getChildFile("Presets/BLUES OLD.xml");
        f.replaceWithText("<preset name=\"BLUES OLD\" version=\"1\"><v id=\"gain\" value=\"6\"/></preset>");
        bank.load("BLUES OLD");
        check(std::abs(raw("pvol") - 5) < 0.02f, "presets saved before Preset volume play at the neutral level");
        f.deleteFile();
    }
    check(p.loadImpulse(juce::File("/nonexistent.wav")).isNotEmpty(), "a missing impulse gives an error");

    { // every text in both languages, short enough for the help line
        const juce::Font font(
            juce::FontOptions(juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf,
                                                                      BinaryData::BarlowCondensedSemiBold_ttfSize))
                .withHeight(19));
        std::vector<Text> all;
        for (auto& k : kLeadKnobs)
            all.push_back(k.help);
        for (auto& k : kSideKnobs)
            all.push_back(k.help);
        for (auto& k : kFxKnobs)
            all.push_back(k.help);
        for (auto& k : kPedals)
            all.push_back(k.help);
        all.push_back(kPresetVolume.help);
        float widest = 0;
        bool both = true;
        for (auto& t : all)
            for (auto* c : {t.it, t.en}) {
                both = both && c != nullptr && *c != 0;
                widest = juce::jmax(widest, juce::GlyphArrangement::getStringWidth(font, juce::String::fromUTF8(c)));
            }
        check(both && widest < 800, "every text exists in both languages and fits, widest " + juce::String(widest, 0));
    }
    for (const char* l : {"en", "it"}) {
        setenv("SNAKEBITE_LANG", l, 1);
        lang::forget();
        std::unique_ptr<SnakebiteEditor> x(static_cast<SnakebiteEditor*>(p.createEditor()));
        x->presetTape.onClick();
        const bool it = juce::String(l) == "it";
        check(x->sheet.rows.back().text == (it ? "+ Salva come nuovo" : "+ Save as new") ||
                  x->sheet.rows.back().text == (it ? "Elimina" : "Delete"),
              "the window speaks " + juce::String(l));
        const auto img = x->createComponentSnapshot(x->getLocalBounds(), true, 1.0f);
        juce::File g(juce::String(argv[4]).replace(".png", juce::String("-") + l + ".png"));
        g.deleteFile();
        juce::FileOutputStream o(g);
        juce::PNGImageFormat().writeImageToStream(img, o);
    }
    for (auto [l, it] :
         {std::pair{"it-IT", true}, {"it_CH", true}, {"fr", false}, {"ita-x", false}, {"en-GB", false}}) {
        setenv("SNAKEBITE_LANG", l, 1);
        lang::forget();
        if (lang::italian() != it)
            check(false, juce::String("language code ") + l);
    }
    std::unique_ptr<SnakebiteEditor> e(static_cast<SnakebiteEditor*>(p.createEditor()));
    const auto shot = [&](const juce::String& suffix) {
        const auto img = e->createComponentSnapshot(e->getLocalBounds(), true, 2.0f);
        juce::File g(juce::String(argv[4]).replace(".png", suffix + ".png"));
        g.deleteFile();
        juce::FileOutputStream o(g);
        return juce::PNGImageFormat().writeImageToStream(img, o);
    };
    {
        bool ok = true;
        for (auto* q : p.getParameters()) {
            const auto unit = q->getLabel();
            for (float v : {0.0f, 0.5f, 1.0f}) {
                if (q->isBoolean() && v == 0.5f)
                    continue;
                const auto t = q->getText(v, 64);
                const bool good =
                    (unit.isEmpty() || (t != "Off" && ! t.endsWithIgnoreCase(unit) && ! t.endsWith("k"))) &&
                    std::abs(q->getValueForText(t) - v) < 0.03f;
                if (! good)
                    std::cout << "      " << q->getName(64) << " " << v << " -> '" << t << "' [" << unit << "] -> "
                              << q->getValueForText(t) << "\n";
                ok = ok && good;
            }
        }
        auto* gate = p.state.getParameter("gate");
        check(ok && gate->getText(0, 64) == "Off" && gate->getText(1, 64) == "-30.0 dB",
              "hosts show one unit per value, and read it back");
    }
    bank.load("Appetite");
    e->refresh();
    check(shot({}), "window drawn");
    {
        std::function<int(juce::Component&)> missing = [&](juce::Component& c) {
            int k = 0;
            for (auto* x : c.getChildren())
                if ((dynamic_cast<KnobView*>(x) || dynamic_cast<juce::Button*>(x) || dynamic_cast<CabSelector*>(x)) &&
                    x->getProperties()["help"].toString().isEmpty())
                    ++k;
            return k;
        };
        check(missing(*e) == 0, "every control has a description");
    }
    e->presetTape.onClick();
    shot("-presets");
    {
        bool found = false;
        for (auto& r : e->sheet.rows)
            if (r.text == "UYI") {
                auto act = r.act;
                e->sheet.close();
                act();
                found = true;
                break;
            }
        check(found && bank.current() == "UYI" && e->presetTape.written() == "UYI",
              "the tape opens the list and picks a preset");
    }
    {
        int at = 0;
        for (int target : {0, 1, 3, 4}) {
            e->cabinet.choose(at++);
            if (juce::roundToInt(raw("cabinet")) != target)
                at = 99;
        }
        check(at < 90, "the selector sets each cabinet");
    }
    e->show(SnakebiteEditor::View::Pedals);
    e->pedals[2]->triggerClick();
    e->pedals[4]->setToggleState(true, juce::sendNotificationSync);
    check(raw("delay") > 0.5f && raw("wah") < 0.5f && e->pedalLamps[4]->lit() == 2 && e->pedalLamps[1]->lit() == 0,
          "each pedal switches on its own");
    shot("-fx");
    {
        const auto small = e->getBounds();
        const auto a = e->createComponentSnapshot(small.withZeroOrigin(), true, 1.0f);
        e->setSize(small.getWidth(), small.getHeight() + 30);
        const auto b = e->createComponentSnapshot(small.withZeroOrigin(), true, 1.0f);
        e->setSize(small.getWidth(), small.getHeight());
        int off = 0;
        for (int y = 0; y < a.getHeight(); y += 5)
            for (int x = 0; x < a.getWidth(); x += 5)
                off += a.getPixelAt(x, y) != b.getPixelAt(x, y);
        check(off == 0, "a taller window does not stretch the picture");
    }
    e->show(SnakebiteEditor::View::Board);
    e->switches[2]->onClick();
    check(bank.current() == "Apocalyptic" && e->lamps[2]->lit() == 2 && e->lamps[1]->lit() == 0,
          "a footswitch recalls its preset and lights its lamp");
    shot("-board");
    {
        auto& b = *e->switches[1];
        const auto now = juce::Time::getCurrentTime();
        const juce::Point<float> at(38, 38);
        const juce::MouseEvent press(juce::Desktop::getInstance().getMainMouseSource(), at,
                                     juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &b, &b, now, at, now, 1,
                                     false);
        static_cast<juce::Component&>(b).mouseDown(press);
        check(bank.current() == "UYI", "a footswitch acts on the press, not the release");
        static_cast<juce::Component&>(b).mouseUp(press);
        check(bank.current() == "UYI", "and does nothing more on release");
    }
    e->switches[8]->onClick();
    check(e->sheet.isVisible(), "an empty footswitch asks what to put there");
    e->sheet.rows[0].act();
    for (char c : {'L', 'e', 'a', 'd', '2'})
        e->sheet.keyPressed(juce::KeyPress(c, {}, juce::juce_wchar(c)));
    shot("-name");
    e->sheet.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
    {
        FileBank fresh(p);
        check(fresh.slot(8) == "LEAD2" && fresh.userNames().contains("LEAD2") && ! e->sheet.isVisible(),
              "typing a name saves to that footswitch");
    }
    e->show(SnakebiteEditor::View::Amp);
    neutral();
    // tuner: a slightly flat low E, heard while the amp is muted
    auto& view = e->showTuner();
    p.setPlayConfigDetails(1, 2, 48000, 128);
    p.prepareToPlay(48000, 128);
    const double low = 82.407 * std::pow(2.0, -12.0 / 1200.0);
    float loud = 0;
    for (int i = 0; i < 48000; i += 128) {
        juce::AudioBuffer<float> b(2, 128);
        for (int k = 0; k < 128; ++k) {
            const double t = double(i + k) / 48000;
            b.setSample(0, k, float(0.1 * std::sin(2 * M_PI * low * t) + 0.08 * std::sin(4 * M_PI * low * t)));
        }
        p.processBlock(b, midi);
        loud = std::max(loud, b.getMagnitude(0, 128));
        if (i % 1920 == 0)
            view.update();
    }
    const double cents = 1200 * std::log2(p.chain.tuner.pitch() / 82.407);
    check(std::abs(cents + 12) < 1, "tuner reads a flat low E, cents " + juce::String(cents, 2));
    check(loud < 1.0e-6f, "amp muted while tuning");
    shot("-tuner");
    e.reset();
    check(! p.chain.muted, "closing the window unmutes the amp");
    home.deleteRecursively();
    return bad != 0;
}
