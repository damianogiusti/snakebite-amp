// Draws the schematics from their parts. Values are those the engine computes with.
import { decimals, t } from "./language.js";
import { svg } from "./plot.js";

class Sheet {
  constructor(host, width, height, title, top = 0) {
    this.root = svg(host, "svg", { viewBox: `0 ${top} ${width} ${height}`, role: "img", "aria-label": title });
    this.root.style.minWidth = `${width > 500 ? width * .82 : 0}px`; // small sheets fit a phone
  }
  path(d, kind = "wire") { return svg(this.root, "path", { d, class: kind }); }
  wire(...points) { this.path(`M${points.map(p => p.join(" ")).join("L")}`); }
  dot(x, y) { svg(this.root, "circle", { cx: x, cy: y, r: 3, class: "dot" }); }
  text(x, y, words, { kind = "value", anchor = "middle" } = {}) {
    [].concat(words).forEach((line, i) => svg(this.root, "text", { x, y: y + 14 * i, class: kind, "text-anchor": anchor }, decimals(line)));
  }
  // Two-terminal parts are 50 long and start at x, y; "v" goes down, "h" goes right.
  place(x, y, way, shape, value, knob, side, variable) {
    const g = svg(this.root, "g", { class: knob ? "part live" : "part", transform: `translate(${x} ${y})${way === "v" ? " rotate(90)" : ""}` });
    svg(g, "path", { d: shape });
    if (variable) svg(g, "path", { d: "M11 13L38 -13M30 -12.5L38 -13L37 -5" });
    const clear = variable ? 20 : 13; // room for the arrow
    const across = way === "v" ? [x + (side === "left" ? -clear : clear), y + (knob ? 22 : 29)] : [x + 25, y - (knob ? clear + 14 : clear)];
    const anchor = way === "v" ? (side === "left" ? "end" : "start") : "middle";
    if (knob) this.text(...across, knob, { kind: "control", anchor });
    if (value) this.text(across[0], across[1] + (knob ? 14 : 0), value, { anchor });
  }
  R(x, y, way, value, knob, side) { this.place(x, y, way, "M0 0H9L12 -6L18 6L24 -6L30 6L36 -6L39 0H50", value, knob, side); }
  // A resistor set by a knob, with nothing at its wiper: a rheostat.
  variable(x, y, way, value, knob, side) { this.place(x, y, way, "M0 0H9L12 -6L18 6L24 -6L30 6L36 -6L39 0H50", value, knob, side, true); }
  C(x, y, way, value, side) { this.place(x, y, way, "M0 0H21M21 -10V10M29 -10V10M29 0H50", value, null, side); }
  ground(x, y) { this.path(`M${x} ${y}v8M${x - 10} ${y + 8}h20M${x - 6} ${y + 12}h12M${x - 2} ${y + 16}h4`); }
  supply(x, y, volts) { this.path(`M${x - 9} ${y}h18M${x} ${y}v8`); this.text(x, y - 7, volts); }
  wiper(x, y, from) { this.path(`M${from} ${y}H${x}`); this.path(`M${x + (from > x ? 9 : -9)} ${y - 5}L${x} ${y}L${x + (from > x ? 9 : -9)} ${y + 5}`, "arrow"); }
  tube(x, y, name, { pentode, flipped, high } = {}) {
    svg(this.root, "circle", { cx: x, cy: y, r: 26, class: "tube" });
    this.path(`M${x} ${y - 26}V${y - 13}M${x - 13} ${y - 13}h26M${x} ${y + 26}V${y + 13}M${x - 11} ${y + 17}V${y + 13}h22`);
    const side = flipped ? -1 : 1;
    this.path(`M${x - 26 * side} ${y}h${8 * side}`); this.path(`M${x - 16} ${y}h32`, "grid-wire");
    if (pentode) this.path(`M${x - 12} ${y - 6}h24`, "grid-wire");
    this.text(x + 31 * side, y + (high ? -14 : 22), name, { kind: "name", anchor: flipped ? "end" : "start" });
  }
  box(x, y, w, h, knob, lines, plain) {
    svg(this.root, "rect", { x, y, width: w, height: h, class: plain ? "box plain" : "box" });
    if (plain) { this.text(x + w / 2, y + h / 2 + 4 - 7 * (lines.length - 1), lines); return; }
    this.text(x + w / 2, y + 18, knob, { kind: "control" });
    this.text(x + w / 2, y + 33, lines);
  }
  // A gain stage: plate resistor and cathode network around a triode. Its output is the plate, at y - 36.
  stage(x, y, name, { plate, across, cathode, decoupling, series, volts }) {
    this.tube(x, y, name);
    this.supply(x, y - 100, volts); this.R(x, y - 92, "v", plate, null, "left");
    this.wire([x, y - 42], [x, y - 26]); this.dot(x, y - 36);
    if (across) { this.wire([x, y - 92], [x + 26, y - 92]); this.C(x + 26, y - 92, "v", across); this.wire([x + 26, y - 42], [x + 26, y - 36]); this.dot(x + 26, y - 36); this.dot(x, y - 92); }
    this.wire([x, y + 26], [x, y + 36]); this.R(x, y + 36, "v", cathode, null, "left"); this.ground(x, y + 86);
    this.wire([x, y + 36], [x + 30, y + 36]); this.dot(x, y + 36);
    if (series) { this.C(x + 30, y + 36, "v", decoupling); this.R(x + 30, y + 86, "v", series); this.ground(x + 30, y + 136); }
    else { this.C(x + 30, y + 36, "v", decoupling); this.ground(x + 30, y + 86); }
  }
}

export function inputSheet(host) {
  const s = new Sheet(host, 880, 250, t("Schema del primo stadio: triodo V1, filtro Tight, rete di Gain con condensatore di brillantezza", "First stage: V1 triode, Tight filter, Gain network with its bright cap"), 40);
  s.text(20, 156, t("Ingresso", "Input"), { anchor: "start", kind: "name" }); s.dot(40, 170); s.wire([40, 170], [40, 180]); s.R(40, 180, "v", ""); s.ground(40, 230);
  s.wire([20, 170], [80, 170]); s.R(80, 170, "h", "68k"); s.wire([130, 170], [144, 170]);
  s.stage(170, 170, "V1", { plate: "102k", cathode: "2,66k", decoupling: "680n", volts: "+290 V" });
  s.wire([170, 134], [262, 134]);
  s.box(262, 104, 128, 60, "Tight", t(["taglia i bassi sotto", "45–720 Hz"], ["cuts lows below", "45–720 Hz"]));
  s.wire([390, 134], [408, 134]); s.C(408, 134, "h", "22n"); s.wire([458, 134], [486, 134]); s.dot(474, 134);
  s.variable(486, 134, "h", "120k–960k", "Tight"); s.wire([536, 134], [660, 134]);
  s.wire([474, 134], [474, 172], [486, 172]); s.C(486, 172, "h", ""); s.text(511, 200, "2,2n"); s.wire([536, 172], [548, 172], [548, 134]); s.dot(548, 134);
  s.dot(610, 134); s.wire([610, 134], [610, 160]); s.R(610, 160, "v", "1M", "Gain", "left"); s.ground(610, 210);
  s.wiper(610, 185, 700); s.wire([660, 134], [660, 135]); s.C(660, 135, "v", "270p"); s.dot(660, 185);
  s.wire([700, 185], [770, 185]); s.path("M762 179l9 6l-9 6", "arrow");
  s.text(778, 182, t(["ai due percorsi,", "foglio 2"], ["to both paths,", "sheet 2"]), { anchor: "start" });
}

export function pathsSheet(host) {
  const s = new Sheet(host, 1080, 585, t("Schema dei due percorsi: #34 con uno stadio freddo, AFD100 con due, limitatore Angry e miscela Heat", "The two paths: #34 with one cold stage, AFD100 with two, Angry limiter and Heat blend"));
  const coupling = (x, y, to, c, r, bright, shunt) => {
    s.wire([x, y - 36], [x + 52, y - 36]); s.C(x + 52, y - 36, "h", c); s.wire([x + 102, y - 36], [x + 112, y - 36]);
    s.R(x + 112, y - 36, "h", ""); s.dot(x + 107, y - 36); s.wire([x + 107, y - 36], [x + 107, y - 66], [x + 112, y - 66]);
    s.C(x + 112, y - 66, "h", bright); s.wire([x + 162, y - 66], [x + 167, y - 66], [x + 167, y - 36]); s.dot(x + 167, y - 36);
    s.text(x + 137, y - 18, r); s.wire([x + 162, y - 36], [x + 172, y - 36], [x + 172, y - 20]); s.dot(x + 172, y);
    s.wire([x + 172, y - 20], [x + 172, y]); s.R(x + 172, y, "v", shunt, null, "left"); s.ground(x + 172, y + 50); s.wire([x + 172, y], [to, y]);
  };
  const ending = (y, sum, [gain, follower], flip) => {
    s.box(516, y - 24, 104, 64, "Angry", t(["limitatore", "a diodi"], ["diode", "limiter"])); s.wire([620, y], [644, y]);
    s.stage(670, y, gain, { plate: "100k", across: "1n", cathode: "820", decoupling: "680n", volts: "+330 V" });
    s.wire([670, y - 36], [780, y - 36]); s.tube(806, y - 36, follower, { high: true }); s.supply(806, y - 82, "+330 V"); s.wire([806, y - 74], [806, y - 62]);
    s.wire([806, y - 10], [806, y + 10]); s.dot(806, y); s.R(806, y + 10, "v", "100k", null, "left"); s.ground(806, y + 60);
    if (flip) { s.wire([806, y], [842, y]); s.box(842, y - 20, 78, 40, null, t(["inversione", "di fase"], ["phase", "inversion"]), true); s.wire([920, y], [940, y], [940, sum]); }
    else s.wire([806, y], [940, y], [940, sum]);
  };
  s.text(20, 40, t("Percorso #34", "#34 path"), { kind: "name", anchor: "start" }); s.text(400, 562, t("Percorso AFD100", "AFD100 path"), { kind: "name", anchor: "start" });
  s.wire([12, 270], [36, 270]); s.dot(36, 270); s.wire([36, 270], [36, 140], [294, 140]); s.wire([36, 270], [36, 420], [64, 420]);
  s.text(44, 264, t("da Gain", "from Gain"), { anchor: "start" });
  const cold = { plate: "100k", cathode: "10k", decoupling: "100n", volts: "+300 V" };
  s.stage(320, 140, "V2", cold); coupling(320, 140, 516, "22n", "470k", "470p", "110k"); ending(140, 245, ["V3a", "V3b"], false);
  s.stage(90, 420, "V4a", { ...cold, series: "3,3k" }); coupling(90, 420, 294, "4,7n", "470k", "330p", "220k");
  s.stage(320, 420, "V4b", { ...cold, series: "10k" }); coupling(320, 420, 516, "4,7n", "470k", "270p", "60k"); ending(420, 295, ["V5a", "V5b"], true);
  s.R(940, 245, "v", "0 = #34, 10 = AFD100", "Heat", "left"); s.wiper(940, 270, 1000); s.wire([1000, 270], [1030, 270]); s.path("M1022 264l9 6l-9 6", "arrow");
  s.text(1036, 258, t("ai toni", "to tone stack")); 
}

export function toneSheet(host) {
  const s = new Sheet(host, 460, 360, t("Schema dei controlli di tono: Treble 250k, Bass 1M, Middle 25k, resistenza 33k, condensatori 470p, 22n, 22n", "Tone stack: Treble 250k, Bass 1M, Middle 25k, 33k resistor, 470p, 22n and 22n caps"));
  s.text(20, 82, t("da Heat", "from Heat"), { anchor: "start" }); s.wire([20, 60], [40, 60]); s.R(40, 60, "h", "1k"); s.wire([90, 60], [170, 60]); s.dot(120, 60);
  s.C(170, 60, "h", "470p"); s.wire([220, 60], [280, 60], [280, 72]); s.R(280, 72, "v", "250k", "Treble", "left");
  s.wiper(280, 97, 390); s.path("M382 91l9 6l-9 6", "arrow"); s.text(398, 94, t(["a Master,", "foglio 4"], ["to Master,", "sheet 4"]), { anchor: "start" });
  s.wire([120, 60], [120, 84]); s.R(120, 84, "v", "33k", null, "left"); s.wire([120, 134], [120, 170]); s.dot(120, 160);
  s.wire([120, 160], [170, 160]); s.C(170, 160, "h", "22n"); s.wire([220, 160], [280, 160]); s.dot(280, 160);
  s.wire([280, 122], [280, 176]); s.variable(280, 176, "v", "1M log", "Bass"); s.wire([280, 226], [280, 246]);
  s.R(280, 246, "v", "25k", "Middle"); s.ground(280, 296); s.wire([120, 170], [120, 271], [170, 271]); s.C(170, 271, "h", "22n"); s.wiper(280, 271, 220);
}

export function powerSheet(host) {
  const s = new Sheet(host, 1130, 480, t("Schema del finale: invertitore di fase, quattro 6550 in push-pull, trasformatore, controreazione con Presence, alimentazione con Feel", "Power amp: phase inverter, four 6550s in push-pull, transformer, feedback with Presence, power supply with Feel"));
  s.text(20, 96, t("dai toni", "from tone stack"), { anchor: "start" }); s.wire([20, 112], [60, 112], [60, 126]); s.R(60, 126, "v", "1M", "Master", "left"); s.ground(60, 176);
  s.wiper(60, 151, 80); s.C(80, 151, "h", ""); s.wire([130, 151], [140, 151], [140, 180]); s.dot(140, 170); s.wire([140, 170], [154, 170]);
  // long-tail pair: both grids lean on the junction under the shared cathode resistor
  s.tube(180, 170, "V6a"); s.tube(330, 170, "V6b", { flipped: true });
  for (const [x, r] of [[180, "82k"], [330, "100k"]]) { s.supply(x, 62, "+330 V"); s.R(x, 70, "v", r, null, "left"); s.wire([x, 120], [x, 144]); s.dot(x, 134); s.wire([x, 196], [x, 240]); }
  s.wire([180, 240], [330, 240]); s.dot(255, 240); s.R(255, 240, "v", "470"); s.dot(255, 290); s.R(255, 290, "v", "22k"); s.wire([255, 340], [255, 360]); s.dot(255, 350);
  s.R(255, 360, "v", "4,7k", null, "left"); s.ground(255, 410);
  s.R(140, 180, "v", ""); s.wire([140, 230], [140, 290], [372, 290]); s.wire([356, 170], [405, 170], [405, 180]); s.dot(372, 170);
  s.wire([372, 170], [372, 180]); s.R(372, 180, "v", ""); s.wire([372, 230], [372, 290]); s.C(405, 180, "v", ""); s.wire([405, 230], [405, 350], [255, 350]);
  s.dot(220, 134); s.C(232, 134, "h", "470p"); s.wire([220, 134], [232, 134]); s.wire([282, 134], [330, 134]);
  s.wire([180, 134], [220, 134], [220, 40], [400, 40]); s.C(400, 40, "h", "22n"); s.wire([450, 40], [470, 40], [470, 110], [564, 110]);
  s.wire([330, 134], [436, 134], [436, 250]); s.C(436, 250, "h", "22n"); s.wire([486, 250], [564, 250]);
  for (const y of [110, 250]) { s.dot(510, y); s.R(510, y, "v", "110k"); s.path(`M501 ${y + 50}h18`); s.text(510, y + 64, "−bias"); s.tube(590, y, "2 × 6550", { pentode: true }); s.path(`M602 ${y - 6}H640V${y - 14}M631 ${y - 14}h18`); s.text(656, y - 10, t("+B", "B+"), { anchor: "start" }); s.wire([590, y + 26], [590, y + 36]); s.ground(590, y + 36); }
  s.wire([590, 84], [590, 66], [720, 66]); s.wire([590, 224], [590, 206], [720, 206], [720, 206]);
  s.path("M720 66c14 0 14 16 0 16c14 0 14 16 0 16c14 0 14 16 0 16c14 0 14 16 0 16h0c14 0 14 16 0 16c14 0 14 16 0 16c14 0 14 16 0 16c14 0 14 16 0 16v12");
  s.path("M740 70V190M746 70V190");
  s.path("M768 90c-14 0-14 16 0 16c-14 0-14 16 0 16c-14 0-14 16 0 16c-14 0-14 16 0 16"); s.text(744, 58, t("Raa 3 kΩ, uscita 4 Ω", "Raa 3 kΩ, 4 Ω output")); for (const x of [712, 776]) svg(s.root, "circle", { cx: x, cy: x === 712 ? 74 : 98, r: 2.6, class: "phase" });
  s.wire([768, 90], [900, 90]); s.wire([768, 154], [780, 154], [780, 160]); s.ground(780, 160); s.dot(840, 90);
  s.path("M900 84h12v40h-12zM912 88l18-14v60l-18-14"); s.wire([900, 124], [880, 124], [880, 134]); s.ground(880, 134); s.text(944, 100, t(["Cassa: risonanza a 110 Hz", "e induttanza della bobina"], ["Cabinet: 110 Hz resonance", "and voice coil inductance"]), { anchor: "start" });
  s.wire([720, 130], [700, 130]); s.dot(720, 130); s.wire([700, 130], [700, 280], [760, 280]); s.dot(780, 280); s.wire([760, 280], [800, 280]);
  s.wire([780, 280], [780, 300]); s.C(780, 300, "v", "100µ", "left"); s.ground(780, 350);
  s.variable(800, 280, "h", "30–870 Ω", "Feel"); s.wire([850, 280], [890, 280]); s.text(896, 277, t(["dal", "raddrizzatore"], ["from the", "rectifier"]), { anchor: "start" }); s.text(798, 318, t(["+B", "480 V a riposo"], ["B+", "480 V at idle"]), { anchor: "start" });
  s.wire([840, 90], [840, 220]); s.wire([840, 220], [980, 220], [980, 446], [470, 446]); s.R(420, 446, "h", "110k"); s.wire([420, 446], [330, 446], [330, 350]);
  s.dot(330, 350); s.dot(330, 406); s.wire([330, 406], [380, 406]); s.variable(380, 406, "h", "25k", "Presence"); s.C(430, 406, "h", "100n"); s.wire([480, 406], [490, 406]); s.ground(490, 406);
  s.text(700, 464, t("controreazione dall'altoparlante all'invertitore di fase", "negative feedback from the speaker to the phase inverter"));
}
