# Snakebite

A hard-rock tube guitar amp for the Mac: Audio Unit, VST3 and standalone app. It also runs in the browser:
**[try it here](https://www.damianogiusti.com/snakebite-amp/play/)**, with ready-made riffs, a recording or your own guitar.
[The presentation](https://www.damianogiusti.com/snakebite-amp/) shows the schematics and what each knob does.

![The amp](docs/amp.jpg)

- Two lead circuits blended by one knob, a power amp that sags, and three modelled 4x12 cabinets
- Smooth, one knob that tames bright guitars before and after the distortion
- Swell, wah and boost before the amp; chorus and delay after it; room reverb, noise gate and tuner
- Factory presets, your own presets, and a board of ten footswitches to recall them
- Loads your impulse responses (WAV or AIFF)
- Interface in Italian and English, following the host

**Status: early.** No signed release yet, so it has to be built from source. Tried by hand in one DAW
(SoundCraft, VST3); the Audio Unit passes Apple's validator. It uses about a third of one core on Apple silicon.

## Build the plugin

Needs an Apple silicon Mac with macOS 11 or later, Xcode and CMake 3.22 or later.

    git clone --recurse-submodules --shallow-submodules https://github.com/damianogiusti/snakebite-amp.git
    cd snakebite-amp
    cmake -S . -B build-plugin
    cmake --build build-plugin -j 8

The Audio Unit and the VST3 are installed in `~/Library/Audio/Plug-Ins`; add `-DSNAKEBITE_INSTALL=OFF` to leave them
in the build folder. The app is `build-plugin/Snakebite_artefacts/Release/Standalone/Snakebite.app`.

## Run it in the browser

The [public page](https://www.damianogiusti.com/snakebite-amp/play/) follows `main`; `web/site.sh` lays it out with the presentation. To build it yourself you need
[Emscripten](https://emscripten.org) (CI uses 7.0.5) and any static web server.

    emcmake cmake -S . -B build-wasm -DSNAKEBITE_PLUGIN=OFF
    cmake --build build-wasm -j 8
    python3 -m http.server 8765 --bind 127.0.0.1 --directory build-wasm/page

Then open <http://localhost:8765>. Pick a riff, play a recording of a clean guitar, or plug in with headphones on.
The *Riff* tape lists the guitar recordings of [TONE3000's open library](https://github.com/tone-3000/neural-amp-modeler-wasm/tree/main/library/inputs)
(MIT licence) and plays them from there, so it needs a connection.
On a phone the amp gets an upright layout of its own. To open the page from another device it has to be served over
HTTPS, or browsers leave out the audio engine and the guitar input. Tried by hand in Chrome on a Mac only.
Presets stay in the browser; an impulse response has to be loaded again at each visit.

## Playing

- **Set the input level first.** The amp is voiced for peaks around -10 dBFS. Press *Set* and play hard for five seconds.
- The tapes are menus: click one to load, save or assign a preset. An asterisk marks unsaved changes.
- The cables open the pedals and the footswitch board. Pedals start switched off in nearly every preset.
- Drag a knob up or right to turn it, double-click it to reset it. The line at the bottom explains what the mouse is on.
- *Preset volume* is saved with the preset; *Output* and *Input* are not.

![The footswitch board](docs/board.jpg)

Presets and the board are kept in `~/Library/Application Support/Snakebite`.

## The code

| Folder | |
|---|---|
| `engine/` | The sound: circuits, tubes, power amp, cabinets, effects (plain C++) |
| `core/` | Signal chain, parameters, factory presets and preset rules (plain C++) |
| `plugin/` | JUCE adapters: host, window, preset files, standalone app |
| `web/` | Browser adapters: audio worklet, page, preset storage |
| `tests/`, `tools/` | Checks; bench measurements and offline rendering |
| `landing/` | Presentation page in plain HTML and JavaScript, in Italian and English: schematics, signal chain, measured curves |
| `art/` | Renderer of the window's pictures: `./art/make.sh 30` rebuilds `plugin/images` and `web/images` |

Architecture, rules and tests are in [CONTRIBUTING.md](CONTRIBUTING.md). Engine and core build and test without JUCE:

    cmake -S . -B build-core -DSNAKEBITE_PLUGIN=OFF
    cmake --build build-core -j 8 && ctest --test-dir build-core

`build-core/snakebite-render di.wav folder` renders a recording; `./measure.sh di.wav [start seconds]` measures the engine.
`build-core/snakebite-cabinets folder` writes the three cabinets as impulse responses (48 kHz, 2048 samples), for use in
other gear.

## How the sound is made

- Heat blends two circuits: #34, a JCM800 2203 with the S.I.R. #34 modification, and AFD, which adds a gain stage. The AFD100
  schematic (AFD100-60-02) holds both; the 2203 schematic was used alongside it. Gain staging departs from the schematic
  on purpose: drive is shared across the stages.
- Smooth works in two places: a shelf before the distortion, where fizz is born, and narrow cuts after the cabinet. At 0 the
  signal goes through untouched. Hi Cut is a 12 dB per octave low-pass; its default, 6.5 kHz, is part of the amp's voice.
- Angry is modelled on the Silver Jubilee's diode limiter; it is not a copy of it.
- The output transformer, supply voltages, speaker load and cabinets are estimates. The headers of `engine/CabModel.h` and
  `core/Catalog.h` say what is documented and what is ours.
- The distortion runs at 16 times the sample rate, which is where most of the processor time goes.

Known limits: Master and Angry do little below 3; opening the plugin takes about a second, spent solving the tubes;
no talk box, octave fuzz or phaser.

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
- **The riffs of the web page**, by TONE3000 and its contributors, under the MIT licence. They are not copied here.

## Trademarks

Snakebite is an independent project, not affiliated with, sponsored or endorsed by Marshall Amplification or any artist. AFD100, JCM800 and Silver Jubilee are names of Marshall Amplification products, mentioned only to identify the amplifiers that were studied.

Snakebite è un progetto indipendente, non affiliato, sponsorizzato o approvato da Marshall Amplification o da alcun artista. AFD100, JCM800 e Silver Jubilee sono nomi di prodotti Marshall Amplification, citati solo per indicare gli amplificatori studiati.
