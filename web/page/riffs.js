// Direct guitar recordings to try the amp with: TONE3000's open library, MIT licence.
// They are read from its repository when picked, always from the same commit; no copy is kept here.
const LIBRARY = "https://raw.githubusercontent.com/tone-3000/neural-amp-modeler-wasm/2e5c6e23be653bddaf1b9241a19d7e602207670c/library/inputs/";

const named = (name, file = `${name} - Guitar.wav`) => ({ name, url: LIBRARY + encodeURIComponent(file) });

export const RIFFS = [
  named("Brit"), named("Celestial"), named("Cream"), named("Decapitated"), named("Fast Thrash"), named("Fear"),
  named("Groove Thrash"), named("Hammer Lead"), named("Harmonics"), named("Honky"), named("Hotrod"), named("Jazz Hop"),
  named("Jazz Trot"), named("John"), named("Lunar"), named("Mayer"), named("Metalcore"), named("Pluck"), named("Pop Punk"),
  named("Power"), named("Power Thrash"), named("Progression", "Progression -  Guitar.wav"), named("Raid"), named("Rotary"),
  named("Slide Lead"), named("Smooth"), named("Stroke"), named("Tomb")
];

const loaded = new Map(); // url -> the file, for this visit

export async function loadRiff({ url }) {
  if (!loaded.has(url)) {
    const answer = await fetch(url);
    if (!answer.ok) throw new Error(`${answer.status} for ${url}`);
    loaded.set(url, await answer.arrayBuffer());
  }
  return loaded.get(url).slice(0); // decoding uses the buffer up
}
