import { CONTROLS, STAGES } from "./controls.js";
import { toneStack } from "./filters.js";
import { Knob } from "./knob.js";
import { number, switchLanguage, t } from "./language.js";
import { MEASURED } from "./measured.js";
import { Plot, sampled } from "./plot.js";
import { inputSheet, pathsSheet, powerSheet, toneSheet } from "./schematics.js";

const $ = id => document.getElementById(id);
$("language").textContent = t("English", "Italiano");
$("language").addEventListener("click", switchLanguage);
const between = (list, at) => { // a list read at a position that is not a whole number
  const i = Math.min(list.length - 2, Math.floor(at)), t = at - i;
  return { a: list[i], b: list[i + 1], t };
};

// ---- the amp
const FIRST = 60, LAST = MEASURED.hz.at(-1);
const PRESET = { gain: 4.5, heat: 9, cream: 1, tight: 4, bass: 5, middle: 7, treble: 3.5, presence: 2.5, smooth: 0, master: 6, feel: 3 };
const CABINETS = { appetite: "Appetite", illusion: "Illusion", apocalyptic: "Apocalyptic" };
const CABINET_TEXTS = {
  appetite: t("Celestion G12-65 con due microfoni dinamici ravvicinati. Basse piene e attacco definito, per le ritmiche.",
    "Celestion G12-65s with two close dynamic mics. Full lows and a defined attack, for rhythm parts."),
  illusion: t("Vintage 30 con un microfono dinamico. Medio-alte in primo piano, per restare davanti nel mix.",
    "Vintage 30s with one dynamic mic. Upper mids up front, to sit forward in the mix."),
  apocalyptic: t("Greenback con microfono dinamico e a nastro. Più calda e morbida sulle alte.",
    "Greenbacks with a dynamic and a ribbon mic. Warmer, with a softer top end.")
};
// Only the controls whose name does not say what they do to the sound get a curve.
const DRAWN = { heat: { min: -6, max: 6 }, tight: { min: -6, max: 6 }, smooth: { min: -24, max: 6 } };
const cabinetCurve = id => sampled(MEASURED.cabinets[id], 50, 12800);
const response = new Plot($("response"), { label: t("Effetto sul suono", "Effect on the sound") });
const knobs = {}, pressable = [];
let shown = "", cabinet = "appetite";

function curveOf(id) {
  const { a, b, t } = between(MEASURED.knobs[id], knobs[id].value);
  return sampled(a.map((v, i) => v + (b[i] - v) * t), FIRST, LAST);
}

// On a phone the explanation opens under the row that was touched; elsewhere it stays under the amp.
const narrow = matchMedia("(max-width: 860px)");
function placeReading(from) {
  const reading = $("reading"), row = from?.closest(".knobs, .choices");
  if (!narrow.matches || !row) { $("controlli").append(reading); return; }
  if (row.id !== "panel") { row.after(reading); return; }
  const all = [...row.querySelectorAll(".knob")], level = from.offsetTop;
  all.filter(k => k.offsetTop === level).at(-1).after(reading);
}
// The words change in place and the panel eases to its new height, if that changed.
const still = matchMedia("(prefers-reduced-motion: reduce)");
function settle(reading, from) {
  if (still.matches) return;
  $("words").animate([{ opacity: .15 }, { opacity: 1 }], { duration: 260, easing: "ease-out" });
  const to = reading.offsetHeight;
  if (Math.abs(to - from) > 1) reading.animate([{ height: `${from}px` }, { height: `${to}px` }], { duration: 300, easing: "cubic-bezier(.3, .7, .2, 1)" });
}
function choose(id, from = knobs[id]?.root) {
  if (shown === id) return;
  shown = id;
  const reading = $("reading"), slot = reading.previousElementSibling, height = reading.offsetHeight, had = reading.classList.contains("drawn");
  const before = from?.getBoundingClientRect().top;
  $("name").textContent = id === "cabinet" ? CABINETS[cabinet] : CONTROLS[id].name;
  $("does").textContent = id === "cabinet" ? CABINET_TEXTS[cabinet] : CONTROLS[id].does;
  $("inside").textContent = CONTROLS[id].inside;
  for (const [key, knob] of Object.entries(knobs)) knob.root.classList.toggle("on", key === id);
  for (const { button, on } of pressable) button.setAttribute("aria-pressed", on());
  STAGES.forEach((stage, i) => $("chain").children[i].classList.toggle("on", stage.controls.includes(id)));
  reading.classList.toggle("drawn", id in DRAWN);
  placeReading(from);
  if (id in DRAWN) {
    if (!had) response.rest(); // the curve grows out of the zero line
    response.range(DRAWN[id]);
    response.glide(curveOf(id));
  }
  // what was open above may have closed: keep the control under the finger
  if (from && narrow.matches) scrollBy({ top: from.getBoundingClientRect().top - before, behavior: "instant" });
  settle(reading, reading.previousElementSibling === slot ? height : 0);
}
narrow.addEventListener("change", () => placeReading(knobs[shown]?.root));

const turned = id => () => { choose(id); if (id in DRAWN) response.follow(curveOf(id)); };
const add = (host, id, options) => { knobs[id] = new Knob(host, { label: CONTROLS[id].name, onTurn: turned(id), onTouch: () => choose(id), ...options }); };
for (const id of ["gain", "heat", "cream", "tight", "bass", "middle", "treble", "presence", "smooth", "master", "feel"]) add($("panel"), id, { value: PRESET[id] });
add($("panel"), "pvol", { value: 5 });
add($("side"), "input", { min: -24, max: 36, value: 0, step: .5 });
add($("side"), "gate", { min: -90, max: -30, value: -90, step: 1, format: v => v <= -90 ? "Off" : number(v, 0) });
add($("side"), "hicut", { min: 3000, max: 16000, value: 6500, step: 100, format: v => `${number(v / 1000)}k` });
add($("side"), "room", { value: 2.5 });
add($("side"), "output", { min: -36, max: 18, value: 0, step: .5 });

function button(host, words, on, press) {
  const b = Object.assign(document.createElement("button"), { type: "button", textContent: words });
  b.addEventListener("click", () => press(b));
  b.setAttribute("aria-pressed", on());
  host.append(b);
  pressable.push({ button: b, on });
}
STAGES.forEach(stage => $("chain").append(Object.assign(document.createElement("li"), { textContent: stage.name })));
for (const [id, name] of Object.entries(CABINETS))
  button($("cabinets"), name, () => shown === "cabinet" && cabinet === id, b => { cabinet = id; shown = ""; choose("cabinet", b); });
for (const id of ["swell", "wah", "boost", "chorus", "delay"]) button($("pedals"), CONTROLS[id].name, () => shown === id, b => choose(id, b));
choose("smooth");
new IntersectionObserver((seen, observer) => {
  if (!seen[0].isIntersecting) return;
  observer.disconnect();
  if (shown === "smooth" && !knobs.smooth.touched) knobs.smooth.sweep(7, 1.8);
}, { rootMargin: "0px 0px -30% 0px" }).observe(knobs.smooth.root);

// ---- the sheets
inputSheet($("sheet-input"));
pathsSheet($("sheet-paths"));
toneSheet($("sheet-tone"));
powerSheet($("sheet-power"));
const tones = { bass: 5, middle: 7, treble: 3.5 };
const tonePlot = new Plot($("tone-curve"), { label: t("Risposta del tone stack", "Tone stack response"), min: -30, max: 0 });
const drawTones = () => tonePlot.follow(hz => toneStack(tones, hz));
for (const id of Object.keys(tones)) new Knob($("tone-knobs"), { label: CONTROLS[id].name, value: tones[id], onTurn: v => { tones[id] = v; drawTones(); } });
drawTones();

// ---- cabinets
const cabPlot = new Plot($("cab-curve"), { label: t("Risposta della cassa", "Cabinet response"), from: 50, to: 12000, min: -36, max: 12 });
function showCabinet(id, at = "glide") {
  for (const b of $("cab-names").children) b.setAttribute("aria-pressed", b.dataset.id === id);
  $("cab-text").textContent = CABINET_TEXTS[id];
  cabPlot[at](cabinetCurve(id));
}
for (const [id, name] of Object.entries(CABINETS)) {
  const b = Object.assign(document.createElement("button"), { type: "button", textContent: name });
  b.dataset.id = id;
  b.addEventListener("click", () => showCabinet(id));
  $("cab-names").append(b);
}
showCabinet("appetite", "follow");
