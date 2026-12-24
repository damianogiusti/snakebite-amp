// A knob to turn. Six pictures cover the travel from one flute to the next; the white line turns by itself.
import { number } from "./language.js";

const SWEEP = 270, FLUTE = 15, STEPS = 6, DRAG = 180;

const scale = Array.from({ length: 11 }, (_, i) => {
  const a = (i / 10 - .5) * SWEEP * Math.PI / 180, main = i % 5 === 0, r = main ? 37 : 35;
  return `<path d="M${30.5 * Math.sin(a)} ${-30.5 * Math.cos(a)}L${r * Math.sin(a)} ${-r * Math.cos(a)}" stroke-width="${main ? 1.5 : .9}"/>`;
}).join("");

export class Knob {
  // Turns by dragging up or right, as in the plugin.
  constructor(host, { label, value = 0, min = 0, max = 10, step = .1, format = v => number(v), onTurn = () => {}, onTouch = () => {} }) {
    Object.assign(this, { min, max, step, format, onTurn, onTouch });
    this.root = document.createElement("div");
    this.root.className = "knob";
    for (const [name, v] of Object.entries({ role: "slider", tabindex: 0, "aria-label": label, "aria-valuemin": min, "aria-valuemax": max })) this.root.setAttribute(name, v);
    this.root.innerHTML = `<span class="label"></span><span class="dial"><svg viewBox="-42 -42 84 84" stroke="currentColor" aria-hidden="true">${scale}</svg><i class="body"></i><i class="line"></i></span><span class="value"></span>`;
    [this.body, this.line, this.readout] = [".body", ".line", ".value"].map(q => this.root.querySelector(q));
    this.root.querySelector(".label").textContent = label;
    host.append(this.root);
    this.listen();
    this.show(value);
  }
  get position() { return (this.value - this.min) / (this.max - this.min); }

  listen() {
    const { root } = this;
    let last = null, travel = 0;
    root.addEventListener("pointerdown", e => {
      root.setPointerCapture(e.pointerId);
      root.focus({ preventScroll: true });
      last = { x: e.clientX, y: e.clientY };
      travel = this.position;
      this.halt();
      this.onTouch();
    });
    root.addEventListener("pointermove", e => {
      if (!last) return;
      travel = Math.min(1.05, Math.max(-.05, travel + (e.clientX - last.x + last.y - e.clientY) / DRAG));
      last = { x: e.clientX, y: e.clientY };
      this.turn(this.min + travel * (this.max - this.min));
    });
    for (const type of ["pointerup", "pointercancel"]) root.addEventListener(type, () => { last = null; });
    root.addEventListener("focus", () => { if (root.matches(":focus-visible")) this.onTouch(); });
    root.addEventListener("keydown", e => {
      const by = { ArrowUp: .02, ArrowRight: .02, ArrowDown: -.02, ArrowLeft: -.02, PageUp: .1, PageDown: -.1 }[e.key];
      const to = { Home: this.min, End: this.max }[e.key] ?? (by && this.value + by * (this.max - this.min));
      if (to === undefined) return;
      e.preventDefault();
      this.halt();
      this.turn(to);
    });
  }
  turn(value) {
    const next = Math.min(this.max, Math.max(this.min, Math.round(value / this.step) * this.step));
    if (next === this.value) return;
    this.show(next);
    this.onTurn(next);
  }
  show(value) {
    this.value = value;
    const angle = (this.position - .5) * SWEEP, flute = ((angle % FLUTE) + FLUTE) % FLUTE;
    this.body.style.backgroundPosition = `${Math.floor(flute / FLUTE * STEPS) * 100 / (STEPS - 1)}% 0`;
    this.line.style.transform = `rotate(${angle}deg)`;
    this.readout.textContent = this.format(value);
    this.root.setAttribute("aria-valuenow", value);
    this.root.setAttribute("aria-valuetext", this.format(value));
  }
  // Turns by itself, to show that it can. Any touch stops it.
  sweep(to, seconds) {
    if (matchMedia("(prefers-reduced-motion: reduce)").matches) { this.turn(to); return; }
    const from = this.value, start = performance.now();
    const step = now => {
      const t = Math.min(1, (now - start) / 1000 / seconds), eased = t < .5 ? 4 * t ** 3 : 1 - (2 - 2 * t) ** 3 / 2;
      this.turn(from + (to - from) * eased);
      this.frame = t < 1 ? requestAnimationFrame(step) : 0;
    };
    this.frame = requestAnimationFrame(step);
  }
  halt() { cancelAnimationFrame(this.frame); this.touched = true; }
}
