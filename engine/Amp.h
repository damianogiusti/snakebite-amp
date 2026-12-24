// The two-channel amplifier. Plain C++, no framework.
#pragma once
#include "CabModel.h"
#include "Dsp.h"
#include "PowerAmp.h"
#include "Smooth.h"
#include <atomic>
#include <memory>

namespace amp {

// All controls run 0..1 like the dial of an amp, unless noted.
struct LeadParams {
    double gain = 0.5, heat = 0.5, cream = 0.0, tight = 0.3;
    double bass = 0.5, middle = 0.6, treble = 0.4, presence = 0.25, master = 0.5, feel = 0.35;
};

inline double audioTaper(double x) {
    return (std::exp(4.394 * x) - 1.0) / 80.0;
}

// Holds a note as it dies away. It compares the note with how hard you have
// been playing lately, so turning the guitar down still cleans the amp up: only
// a small fixed lift is given to soft playing. In silence it lets go over time,
// never by level, because a level-based release acts as a gate.
class Sustain {
public:
    void prepare(double rate) {
        auto k = [&](double s) {
            return 1 - std::exp(-1 / (s * rate));
        };
        up = k(0.002);
        down = k(0.09);
        glide = k(0.006);
        recent = std::exp(-kStep / (2.5 * rate));
        sleep = 1 - std::exp(-kStep / (0.7 * rate));
        wake = 1 - std::exp(-kStep / (0.01 * rate));
        reset();
    }
    void reset() {
        env = peak = 0;
        gain = target = 1;
        awake = 0;
        count = 0;
    }
    void setAmount(double a) { amount = a; }
    double follow(double v) {
        const double m = std::abs(v);
        env += (m > env ? up : down) * (m - env);
        if (count-- == 0) {
            count = kStep - 1;
            peak = std::max(env, peak * recent);
            const double now = dB(env), playing = dB(peak);
            awake += now > -62 ? wake * (1 - awake) : -sleep * awake;
            const double hold = std::clamp((playing - now) * 1.1 * amount, 0.0, 18.0 * amount);
            const double soft = std::clamp(-playing * 0.3, 0.0, 4.5);
            target = std::pow(10, (hold + soft) * awake / 20);
        }
        gain += glide * (target - gain);
        return v;
    }
    double lift() const { return gain; }

private:
    static constexpr int kStep = 16;
    static double dB(double v) { return 20 * std::log10(v / 0.45 + 1e-9); } // 0: a hard chord
    double up = 1, down = 1, glide = 1, recent = 1, sleep = 1, wake = 1;
    double env = 0, peak = 0, gain = 1, target = 1, awake = 0, amount = 0;
    int count = 0;
};

class LeadChannel {
public:
    void prepare(double rate) {
        fs = rate;
        TriodeStage::Parts s;
        s = {};
        s.rp = 102e3;
        s.rk = 2660;
        s.ck = 680e-9;
        s.supply = 290;
        v5.prepare(s, fs);
        s = {};
        s.rk = 10e3;
        s.ck = 100e-9;
        s.supply = 300;
        v6a34.prepare(s, fs);
        // the schematic lifts this capacitor in AFD mode; half of it keeps the bite
        // without the hiss of a full bypass
        s = {};
        s.rk = 10e3;
        s.ck = 100e-9;
        s.rck = 3.3e3;
        s.supply = 300;
        v6a.prepare(s, fs);
        s = {};
        s.rk = 10e3;
        s.ck = 100e-9;
        s.rck = 10e3;
        s.supply = 300;
        v6b.prepare(s, fs);
        s = {};
        s.rk = 820;
        s.ck = 680e-9;
        s.cp = 1e-9;
        s.supply = 330;
        v7a34.prepare(s, fs);
        v7a.prepare(s, fs);
        cf.prepare(100e3, 330, v7a.plateIdle());

        gainNet(gain34, 120e-12, pot34, 150e3);
        gainNet(gainAfd, 40e-12, potAfd, 4.7e6);
        divider(div34, 470e-12, 110e-12, 110e3);
        // small coupling caps recover fast after an attack: no hollow thump
        divider(divA, 330e-12, 60e-12, 220e3, 4.7e-9);
        divider(divB, 270e-12, 150e-12, 60e3, 4.7e-9);

        // 0 cathode, 1 slope, 2 treble wiper, 3 junction, 4 mid top, 5 mid wiper, 6 treble top
        const int trebleTop = 6;
        tone.reset(7, 2, fs);
        tone.addR(RcNetwork::kInput, 0, 1000);
        tone.addR(0, 1, 33e3);
        tone.addC(0, trebleTop, 470e-12);
        rTrebleHi = tone.addR(trebleTop, 2, 125e3);
        rTrebleLo = tone.addR(2, 3, 125e3);
        tone.addC(1, 3, 22e-9);
        rBass = tone.addR(3, 4, 500e3);
        rMidHi = tone.addR(4, 5, 12e3);
        rMidLo = tone.addR(5, RcNetwork::kGround, 12e3);
        tone.addC(1, 5, 22e-9);
        tone.addR(2, RcNetwork::kGround, 1e6);

        // Pickup, cable and input tube lose the top octave before any gain. Letting
        // it through only feeds hiss and hash to the distortion.
        inputTop = Biquad::lowpass(6500, 0.6, fs);
        sustain.prepare(fs);
        PowerAmp::Parts pw;
        power.prepare(pw, fs);
        apply(LeadParams{});
        reset();
    }
    void reset() {
        for (auto* n : {&gain34, &gainAfd, &div34, &divA, &divB, &tone})
            n->clearState();
        for (auto* t : {&v5, &v6a34, &v6a, &v6b, &v7a34, &v7a})
            t->settle();
        inputTop.z1 = inputTop.z2 = 0;
        sustain.reset();
        power.reset();
        hpState = lpCream34 = lpCreamA = lastCf34 = lastCfA = 0;
    }
    void apply(const LeadParams& p) {
        // More signal into the two cold stages and less into the last one (see
        // divider below): the drive is shared, instead of one stage squaring it off.
        const double w = 0.015 + 0.85 * std::pow(p.gain, 1.7);
        for (auto* q : {&pot34, &potAfd}) {
            auto& net = q == &pot34 ? gain34 : gainAfd;
            net.setR(feedR, 120e3 * std::pow(8.0, p.tight));
            net.setR(q->hi, 1e6 * (1 - w));
            net.setR(q->lo, 1e6 * w);
            net.update();
        }
        // the last stretch of Gain adds a clean boost ahead of the cold stages
        push = 1.0 + 3.0 * std::pow(std::max(0.0, p.gain - 0.55) / 0.45, 1.2);
        tone.setR(rTrebleHi, 250e3 * (1 - p.treble));
        tone.setR(rTrebleLo, 250e3 * p.treble);
        tone.setR(rBass, 1e6 * audioTaper(p.bass));
        tone.setR(rMidHi, 25e3 * (1 - p.middle));
        tone.setR(rMidLo, 25e3 * p.middle);
        tone.update();
        power.setPresence(p.presence);
        power.setFeel(p.feel);
        // Master sets how hard the power amp works. Its level change is made up
        // afterwards, so the knob is heard as feel and colour; Output is volume.
        master = 0.30 * audioTaper(0.1 + 0.9 * p.master);
        makeup = std::sqrt(1.0 + (0.035 / master) * (0.035 / master)) * (1.0 + 0.25 * p.feel);
        heat = p.heat;
        cream = p.cream;
        sustain.setAmount(0.45 + 0.40 * p.cream + 0.12 * p.heat);
        tightK = 1.0 - std::exp(-2 * M_PI * (45.0 * std::pow(16.0, p.tight)) / fs);
        creamK = 1.0 - std::exp(-2 * M_PI * 14000.0 * std::pow(0.13, cream) / fs);
        creamCeiling = 14.0 * std::pow(0.08, cream);
        creamGain = 1.0 + 0.4 * cream * cream + 0.9 * std::pow(cream, 6.0);
    }
    double process(double volts) {
        const double sag = power.supplyScale();
        const double a = v5.process(sustain.follow(inputTop.process(volts)), 68e3, sag) - v5.plateIdle();
        hpState += tightK * (a - hpState);
        const double x = (a - hpState) * push * sustain.lift();

        // #34 path: one cold stage, bright cathode
        double y34 = drive(v6a34, gain34, x, sag);
        y34 = driveCream(v7a34, div34, y34, lpCream34, lastCf34, sag);
        // AFD path: two cold stages. One more inversion, undone in the mix.
        double y = drive(v6a, gainAfd, x, sag);
        y = drive(v6b, divA, y, sag);
        y = driveCream(v7a, divB, y, lpCreamA, lastCfA, sag);

        const double mix = (1 - heat) * y34 - heat * y;
        return makeup * power.process(tone.process(mix) * master);
    }
    const PowerAmp& powerAmp() const { return power; }

private:
    struct Pot {
        int hi, lo;
    };
    void gainNet(RcNetwork& n, double cin, Pot& pot, double load) {
        n.reset(4, 3, fs);
        n.addR(RcNetwork::kInput, 0, v5.sourceResistance() * 0.5);
        n.addC(0, 1, 22e-9);
        feedR = n.addR(1, 2, 470e3);
        n.addC(1, 2, 2.2e-9);
        pot.hi = n.addR(2, 3, 5e5);
        pot.lo = n.addR(3, RcNetwork::kGround, 5e5);
        // 1 nF on the AFD100 schematic; smaller here, tuned by ear against fizz
        n.addC(2, 3, 270e-12);
        n.addR(3, RcNetwork::kGround, load);
        n.addC(3, RcNetwork::kGround, cin);
        n.update();
    }
    // The schematic uses 470k everywhere; the feeds to the last stage are lower here.
    void divider(RcNetwork& n, double bright, double cin, double lower, double couple = 22e-9) {
        n.reset(3, 2, fs);
        n.addR(RcNetwork::kInput, 0, v6a.sourceResistance());
        n.addC(0, 1, couple);
        n.addR(1, 2, 470e3);
        if (bright > 0)
            n.addC(1, 2, bright);
        n.addR(2, RcNetwork::kGround, lower);
        n.addC(2, RcNetwork::kGround, cin);
        n.update();
    }
    static double drive(TriodeStage& t, RcNetwork& net, double x, double sag) {
        const double th = net.open(x);
        const double p = t.process(th, net.outputResistance(), sag);
        net.commit(t.gridCurrent());
        return p - t.plateIdle();
    }
    // Jubilee-style limiter ahead of the last gain stage: unequal diode strings
    // keep the tube away from cut-off, so notes compress instead of tearing.
    double driveCream(TriodeStage& t, RcNetwork& net, double x, double& lp, double& lastCf, double sag) {
        double th = net.open(x);
        // The ceiling comes down exponentially. The limiter always runs and is
        // blended in over the first 2% of the knob, so leaving zero is seamless.
        const double lim = (th > 0 ? 1.0 : 0.8) * creamCeiling, u = std::abs(th) / lim;
        lp += creamK * (th / std::sqrt(1.0 + u * u) - lp);
        th += std::min(1.0, cream * 50.0) * (lp - th);
        double p = t.process(th, net.outputResistance(), sag);
        // The follower's grid conducts on peaks and rounds them off.
        p = t.loadPlate(cf.gridLoad(p, t.plateResistance(), lastCf));
        lastCf = cf.process(p);
        net.commit(t.gridCurrent());
        return lastCf * creamGain;
    }

    double fs = 0, push = 1, master = 0, makeup = 1, heat = 0, cream = 0, tightK = 0, creamK = 0, creamCeiling = 14,
           creamGain = 1;
    double hpState = 0, lpCream34 = 0, lpCreamA = 0, lastCf34 = 0, lastCfA = 0;
    int feedR = 0, rTrebleHi = 0, rTrebleLo = 0, rBass = 0, rMidHi = 0, rMidLo = 0;
    Pot pot34{}, potAfd{};
    TriodeStage v5, v6a34, v6a, v6b, v7a34, v7a;
    Biquad inputTop;
    Sustain sustain;
    CathodeFollower cf;
    RcNetwork gain34, gainAfd, div34, divA, divB, tone;
    PowerAmp power;
};

// Everything called set...() may be called from any thread. prepare() and
// reset() must not run at the same time as process().
class Engine {
public:
    Engine() { setLead({}); }
    ~Engine() {
        delete pending.load();
        delete retired.load();
    }
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    void prepare(double sampleRate) {
        if (sampleRate != base) {
            base = sampleRate;
            // 16x at 44.1/48 kHz: at 8x the steep edges of a cranked lead fold
            // back audibly. Higher rates need less to reach the same inner rate.
            stages = base > 150000 ? 2 : base > 75000 ? 3 : 4;
            factor = 1 << stages;
            prepareFilters(up);
            prepareFilters(decim);
            lead.prepare(base * factor);
            for (int i = 0; i < kCabs; ++i)
                leadCabs[i] = std::make_unique<Impulse>(CabModel::build(base, CabModel::Kind(i)), base, base);
            smooth.prepare(base);
            glide = 1.0 - std::exp(-double(kControl) / (0.015 * base));
            ramp = 1.0 / (0.005 * base);
            delete pending.exchange(nullptr); // built for the old rate
            if (! irSource.empty())
                impulse = std::make_unique<Impulse>(irSource, irRate, base);
        }
        reset();
    }
    void reset() {
        for (int i = 0; i < kLead; ++i)
            leadNow.*kLeadFields[i] = leadTarget[i].load();
        lead.apply(leadNow);
        cutNow = hiCut.load();
        smoothNow = smoothTarget.load();
        voice();
        tuneCut();
        smooth.setAmount(smoothNow);
        smooth.reset();
        for (auto* q : {&edge, &bite, &body, &cut})
            q->z1 = q->z2 = 0;
        for (auto& h : decim)
            h.reset();
        lead.reset();
        resetCabinets();
        for (auto& h : up)
            h.reset();
        counter = 0;
        duck = 1.0;
        inNow = inputVolts.load();
        outNow = output.load();
        cabNow = wantedCab();
    }

    void setLead(const LeadParams& p) {
        for (int i = 0; i < kLead; ++i)
            store(leadTarget[i], p.*kLeadFields[i], 1.0);
    }
    void setInputVolts(double fullScale) { store(inputVolts, fullScale, 20.0); }
    void setOutput(double g) { store(output, g, 10.0); }
    // Closing low-pass, in Hz: the output transformer's job, and the fizz control.
    void setHiCut(double hz) { store(hiCut, std::max(hz, 1000.0), 20000.0); }
    // Tames bright guitars, 0..1. At 0 the signal goes through untouched.
    void setSmooth(double amount) { store(smoothTarget, amount, 1.0); }
    void setCabinet(bool on) { cabOn = on; }
    // Falls back to the built-in cabinet without forgetting the loaded impulse.
    void setUseImpulse(bool on) { useImpulse = on; }
    // Which built-in lead cabinet plays when no impulse is in use.
    void setLeadCabinet(CabModel::Kind k) { cabModel = int(k); }
    // Call from one non-audio thread: does the heavy work here, then hands the
    // result over; the audio thread swaps it in during a 5 ms dip.
    void loadImpulse(const std::vector<float>& samples, double rate) {
        irSource = samples;
        irRate = rate;
        delete retired.exchange(nullptr);
        if (base > 0 && ! samples.empty())
            delete pending.exchange(new Impulse(samples, rate, base));
    }
    // Delay added by the oversampling filters, for the host to compensate.
    double latencySamples() const {
        double d = 0;
        for (int i = 0; i < stages; ++i)
            d += (2.0 * (2 * kHalfLength[i] - 1) - 1.0) / double(2 << i);
        return d;
    }

    void process(const float* in, float* outBuf, int count) {
        for (int n = 0; n < count; ++n) {
            if (counter == 0)
                control();
            counter = (counter + 1) % kControl;
            // cabinet changes happen at the bottom of a short dip
            const bool swap = pending.load(std::memory_order_relaxed) != nullptr || cabNow != wantedCab();
            duck = std::clamp(duck + (swap ? -ramp : ramp), 0.0, 1.0);
            if (swap && duck == 0.0)
                swapCabinet();
            inNow += 0.005 * (inputVolts.load(std::memory_order_relaxed) - inNow);
            outNow += 0.005 * (output.load(std::memory_order_relaxed) - outNow);

            double x[kMaxFactor];
            const double dry = std::isfinite(in[n]) ? std::clamp(double(in[n]), -8.0, 8.0) : 0.0;
            x[0] = smooth.beforeDistortion(dry * inNow);
            for (int st = 0, hop = factor; st < stages; ++st, hop /= 2)
                for (int i = 0; i < factor; i += hop) {
                    double a, b;
                    up[st].upsample(x[i], a, b);
                    x[i] = a;
                    x[i + hop / 2] = b;
                }
            for (int i = 0; i < factor; ++i)
                x[i] = lead.process(x[i]);
            double y = body.process(bite.process(edge.process(cabinet(down(x)))));
            y = smooth.afterCabinet(cut.process(y));
            y *= duck * outNow / 40.0;
            if (! std::isfinite(y)) {
                reset();
                y = 0;
            }
            outBuf[n] = float(y);
        }
    }
    const LeadChannel& leadChannel() const { return lead; }

private:
    static constexpr int kCabs = 3;
    static constexpr int kMaxStages = 4, kMaxFactor = 1 << kMaxStages, kControl = 8;
    static constexpr int kHalfLength[kMaxStages] = {24, 8, 6, 6};
    static constexpr double LeadParams::* kLeadFields[] = {
        &LeadParams::gain,   &LeadParams::heat,   &LeadParams::cream,    &LeadParams::tight,  &LeadParams::bass,
        &LeadParams::middle, &LeadParams::treble, &LeadParams::presence, &LeadParams::master, &LeadParams::feel};
    static constexpr int kLead = int(std::size(kLeadFields));

    static void store(std::atomic<double>& a, double v, double top) {
        if (std::isfinite(v))
            a = std::clamp(v, 0.0, top);
    }
    static void prepareFilters(HalfBand* h) {
        for (int i = 0; i < kMaxStages; ++i)
            h[i].prepare(kHalfLength[i], i == 0 ? 8.0 : 7.0);
    }

    void resetCabinets() {
        for (auto& c : leadCabs)
            if (c)
                c->reset();
        if (impulse)
            impulse->reset();
    }
    // 0 none, 1 Appetite, 2 impulse response when there is one, 3 Illusion, 4 Apocalyptic
    int wantedCab() const {
        return ! cabOn.load(std::memory_order_relaxed)         ? 0
               : useImpulse.load(std::memory_order_relaxed)    ? 2
               : cabModel.load(std::memory_order_relaxed) == 0 ? 1
                                                               : 2 + cabModel.load(std::memory_order_relaxed);
    }
    void swapCabinet() {
        cabNow = wantedCab();
        // only when the previous one has been collected, so nothing is freed here
        if (retired.load() == nullptr)
            if (Impulse* fresh = pending.exchange(nullptr)) {
                retired = impulse.release();
                impulse.reset(fresh);
            }
        resetCabinets();
    }
    double cabinet(double x) {
        if (cabNow == 0)
            return x;
        if (cabNow == 2 && impulse)
            return impulse->process(x);
        return leadCabs[cabNow > 2 ? cabNow - 2 : 0]->process(x);
    }
    double down(double* v) {
        for (int st = stages - 1, len = factor / 2; st >= 0; --st, len /= 2)
            for (int i = 0; i < len; ++i)
                v[i] = decim[st].downsample(v[2 * i], v[2 * i + 1]);
        return v[0];
    }
    bool approach(double& now, double target) const {
        if (now == target)
            return false;
        now += glide * (target - now);
        if (std::abs(now - target) < 1e-5)
            now = target;
        return true;
    }
    // A saturated power amp flattens whatever Middle, Treble and Presence do before it, so
    // part of their work is done after it. Neutral at the Appetite preset.
    void voice() {
        edge.retune(Biquad::highShelf(1800, 8.0 * (leadNow.treble - 0.35), base));
        body.retune(Biquad::peak(750, 0.6, 10.0 * (leadNow.middle - 0.7), base));
        bite.retune(Biquad::peak(3000, 0.7, 8.0 * (leadNow.presence - 0.25), base));
    }
    void tuneCut() { // 12 dB per octave
        cut.retune(Biquad::lowpass(std::min(cutNow, 0.45 * base), M_SQRT1_2, base));
    }
    void control() {
        bool moved = false;
        for (int i = 0; i < kLead; ++i)
            moved |= approach(leadNow.*kLeadFields[i], leadTarget[i].load(std::memory_order_relaxed));
        if (approach(cutNow, hiCut.load(std::memory_order_relaxed)))
            tuneCut();
        if (approach(smoothNow, smoothTarget.load(std::memory_order_relaxed)))
            smooth.setAmount(smoothNow);
        if (moved) {
            lead.apply(leadNow);
            voice();
        }
    }

    std::atomic<double> leadTarget[kLead], inputVolts{2.5}, output{0.25}, hiCut{6500.0};
    std::atomic<double> smoothTarget{0.0};
    std::atomic<bool> cabOn{true}, useImpulse{true};
    std::atomic<int> cabModel{0};
    std::atomic<Impulse*> pending{nullptr}, retired{nullptr};
    std::unique_ptr<Impulse> impulse;
    std::vector<float> irSource;
    double irRate = 48000;
    double base = 0, glide = 1, ramp = 1, duck = 1, inNow = 2.5, outNow = 0.25, cutNow = 6500;
    double smoothNow = 0;
    Smooth smooth;
    Biquad edge, bite, body, cut;
    int counter = 0, stages = kMaxStages, factor = kMaxFactor;
    int cabNow = 2;
    LeadParams leadNow;
    LeadChannel lead;
    std::unique_ptr<Impulse> leadCabs[kCabs];
    HalfBand up[kMaxStages], decim[kMaxStages];
};

} // namespace amp
