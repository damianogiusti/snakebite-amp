// Renders a DI through the presets: render di.wav outdir [seconds]
#include "Amp.h"
#include "Wav.h"
#include <cstdlib>
using namespace amp;
int main(int argc, char** argv) {
    if (argc < 3) {
        std::puts("usage: render di.wav outdir [seconds] [preset index]");
        return 1;
    }
    const Wav di = readWav(argv[1]);
    const size_t len = std::min(di.samples.size(), argc > 3 ? size_t(atof(argv[3]) * di.rate) : di.samples.size());
    struct Preset {
        const char* name;
        LeadParams l;
    };
    //                     gain heat cream tight bass mid  treb pres mast feel
    const Preset presets[] = {
        {"2-34-snakepit-ritmica", {0.45, 0.10, 0.20, 0.35, 0.65, 0.55, 0.30, 0.15, 0.70, 0.40}},
        {"3-afd-appetite", {0.45, 0.90, 0.10, 0.40, 0.50, 0.70, 0.35, 0.25, 0.60, 0.30}},
        {"4-snakepit-solo", {0.60, 0.70, 0.60, 0.35, 0.55, 0.85, 0.40, 0.30, 0.60, 0.40}},
        {"5-cream-0", {}},
        {"6-cream-10", {0.5, 0.5, 1.0, 0.3, 0.5, 0.6, 0.4, 0.25, 0.5, 0.35}},
    };
    // IR=path loads a cabinet impulse response in place of the synthetic one
    std::vector<float> ir;
    double irRate = 48000;
    if (const char* path = std::getenv("IR")) {
        const Wav w = readWav(path);
        ir = w.samples;
        irRate = w.rate;
    }
    const int only = argc > 4 ? atoi(argv[4]) : -1;
    int n = 0;
    for (const auto& p : presets) {
        if (only >= 0 && n++ != only)
            continue;
        Engine e;
        e.setCabinet(! std::getenv("NOCAB"));
        e.setLead(p.l);
        if (! ir.empty())
            e.loadImpulse(ir, irRate);
        if (const char* c = std::getenv("CAB")) {
            e.setUseImpulse(false);
            e.setLeadCabinet(CabModel::Kind(atoi(c)));
        }
        e.prepare(di.rate);
        Wav out{di.rate, std::vector<float>(len)};
        for (size_t i = 0; i < len; i += 256)
            e.process(&di.samples[i], &out.samples[i], int(std::min<size_t>(256, len - i)));
        // match loudness so the ear compares tone, not volume
        double r = 0, pk = 0;
        for (float v : out.samples) {
            r += v * v;
            pk = std::max(pk, double(std::abs(v)));
        }
        const double g = std::min(0.126 / std::sqrt(r / double(len)), 0.89 / pk);
        for (float& v : out.samples)
            v = float(v * g);
        writeWav(std::string(argv[2]) + "/" + p.name + ".wav", out);
        std::printf("%-24s gain applied %+.1f dB\n", p.name, 20 * std::log10(g));
    }
}
