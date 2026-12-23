# Snakebite (working title)

A hard-rock guitar amp: an engine in plain C++ and a JUCE plugin around it.

- `engine/` the sound: RC networks, tubes, power amp, cabinets, effects (plain C++, header-only)
- `core/` signal chain, parameters, factory presets and preset rules (plain C++)
- `plugin/` JUCE adapters: host, window, preset files, standalone app
- `tests/`, `tools/` checks, bench measurements and offline rendering
- `art/` renderer of the window's pictures

Rules for the code are in [CONTRIBUTING.md](CONTRIBUTING.md).

## Engine and core

    cmake -S . -B build-core -DSNAKEBITE_PLUGIN=OFF
    cmake --build build-core -j 8 && ctest --test-dir build-core

No JUCE needed. The same sources build as WebAssembly with Emscripten (`emcmake cmake ...`).
`build-core/snakebite-render di.wav outdir` renders a recording; `./measure.sh di.wav [start seconds]` measures.
Run the tests after every engine change: they cover defects found in review
(motorboating, NaN, stale state, impulse level and hot loading, latency).

Lead: Marshall AFD100 schematic (AFD100-60-02); Heat blends its #34 and AFD paths.
Gain staging departs from the schematic on purpose (drive shared across stages);
the engine runs at 16x oversampling. Cream (shown as Angry) is modelled on the Silver Jubilee diode limiter, not a copy of it.
Estimated, not from schematics: output transformer,
supply voltages, speaker load, synthetic cabinet.
Pedals (`engine/Effects.h`): swell, wah, boost before the amp; chorus, delay after it.
Not built: talk box, octave fuzz, phaser. Presets and their sources are in `core/Catalog.h`.

Known and left alone: Master 0-3 and Cream 0-3 do little; 
the phase inverter filter is darker than its parts imply (approved tone);
the plugin wrapper must set flush-to-zero.

## Plugin

    git submodule update --init
    cmake -B build-plugin -S . && cmake --build build-plugin -j 6

Builds the standalone app, AU and VST3 (Apple silicon) and installs the last two in
`~/Library/Audio/Plug-Ins` (`-DSNAKEBITE_INSTALL=OFF` leaves them in the build folder).
JUCE 9.0.7 is a submodule in `external/JUCE`.
`tests/plugin.sh` checks the plugin's sound against an approved render.

Input level matters: the amp is voiced for guitar peaks around -10 dBFS (`Set level` in the window).

Window artwork is rendered in 3D by `./art/make.sh 30` (a couple of minutes) into `plugin/images`.
Lettering: Barlow Condensed (embedded) and Mr Dafoe (logo), both SIL Open Font License.

Built-in lead cabinets (`engine/CabModel.h`): Appetite, Illusion, Apocalyptic. The header of that
file says what is documented for each record and what is our estimate.

User presets and the footswitch board live in `~/Library/Application Support/Snakebite`
(`plugin/FilePresetStore.cpp`); `SNAKEBITE_HOME` points them elsewhere, as the tests do.

Every text is a `Text{italian, english}`; `plugin/Language.mm` follows the host application's language
(Italian if it runs in Italian, English otherwise). `SNAKEBITE_LANG=it` forces one.

## Licence

[Apache License 2.0 with the Commons Clause](LICENSE): the source is available, but it is not open source in the strict
sense. In plain words, with the licence itself having the last word:

- You may use Snakebite for free, change it and share it, also changed, keeping the licence and its notices.
- You may make music with it, paid work included. What you record is yours.
- You may not sell it, nor a product or service whose value comes substantially from it.

Not covered by this licence:

- **JUCE 9**, which the plugin is built on. You may build the plugin for yourself under JUCE's own AGPL v3; to distribute
  it you need a [JUCE licence](https://juce.com/get-juce/). Engine, core and web page don't use JUCE.
- **Barlow Condensed and Mr Dafoe**, the lettering, under the SIL Open Font License.

## Trademarks

Snakebite is an independent project, not affiliated with, sponsored or endorsed by Marshall Amplification or any artist. AFD100 is a trademark of Marshall Amplification, mentioned only to identify the amplifier that was studied.

Snakebite è un progetto indipendente, non affiliato, sponsorizzato o approvato da Marshall Amplification o da alcun artista. AFD100 è un marchio di Marshall Amplification, citato solo per indicare l'amplificatore studiato.
