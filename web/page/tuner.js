// The tuner's glass: note, needle and how far off it is.
import { element, print, spot } from "./controls.js";

const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

export class Tuner {
  constructor(parent, t, { x, y, w, h, middle, width, referenceX }) {
    Object.assign(this, { middle, width });
    this.t = t;
    this.a4 = 440;
    this.root = element(parent, "div", "tuner", { x, y, w, h, hidden: "" });
    const marks = Array.from({ length: 21 }, (_, i) => {
      const cents = i * 5 - 50, length = cents === 0 ? 38 : cents % 25 === 0 ? 28.5 : 17;
      return `<rect x="${middle + width * cents / 104 - 1}" y="${80 - length}" width="2" height="${length}" opacity="${cents === 0 ? 1 : 0.45}"/>`;
    }).join("");
    this.root.innerHTML = `<svg width="${w - 4}" height="${h - 4}" fill="#efe8da">${marks}<rect class="needle" y="36" width="6" height="50" rx="3"/></svg><div class="note"></div><div class="octave"></div><div class="say"></div>`;
    this.reference = print(this.root, "A 440", referenceX, 54, 20);
    print(this.root, "−", referenceX - 42, 54, 22);
    print(this.root, "+", referenceX + 42, 54, 22);
    spot(this.root, "A −", t("Abbassa il La di riferimento", "Lowers the reference pitch"), { x: referenceX - 42, y: 54, radius: 18, onPress: () => this.shift(-1) });
    spot(this.root, "A +", t("Alza il La di riferimento", "Raises the reference pitch"), { x: referenceX + 42, y: 54, radius: 18, onPress: () => this.shift(1) });
    this.clear();
  }

  shift(by) {
    this.a4 = Math.min(455, Math.max(425, this.a4 + by));
    this.reference.textContent = `A ${this.a4}`;
    this.recent = [];
  }

  clear() {
    this.note = null;
    this.recent = [];
    this.silent = 0;
    this.draw();
  }

  hear(hz) {
    if (hz <= 0) {
      if (++this.silent > 12) this.clear(); // hold through short gaps
      return;
    }
    this.silent = 0;
    const exact = 69 + 12 * Math.log2(hz / this.a4);
    if (this.note === null || Math.abs(exact - this.note) > 0.6) { this.note = Math.round(exact); this.recent = []; }
    this.recent = [...this.recent, (exact - this.note) * 100].slice(-5);
    this.draw();
  }

  draw() {
    const { t, note, root } = this, find = name => root.querySelector(name);
    const cents = [...this.recent].sort((a, b) => a - b)[Math.floor(this.recent.length / 2)] ?? 0;
    const heard = note !== null, tuned = heard && Math.abs(cents) < 3, off = Math.abs(Math.round(cents));
    find(".note").textContent = heard ? NAMES[note % 12] : "-";
    find(".octave").textContent = heard ? Math.floor(note / 12) - 1 : "";
    find(".say").textContent = !heard ? t("Nessun segnale", "No signal") : tuned ? t("Accordata", "In tune")
      : (cents < 0 ? t("Calante di ", "Flat by ") : t("Crescente di ", "Sharp by ")) + off + t(" cent", off === 1 ? " cent" : " cents");
    for (const name of [".note", ".say"]) find(name).classList.toggle("good", tuned);
    const needle = find(".needle");
    needle.style.display = heard ? "" : "none";
    needle.setAttribute("x", this.middle - 3 + this.width * Math.min(50, Math.max(-50, cents)) / 104);
    needle.setAttribute("fill", tuned ? "#8fe08a" : "#e8b25a");
  }
}
