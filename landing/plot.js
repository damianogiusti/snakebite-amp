// One curve over a logarithmic frequency axis. When it moves it leaves a trail that fades.
import { number } from "./language.js";

const NS = "http://www.w3.org/2000/svg", TICKS = [50, 100, 200, 500, 1000, 2000, 5000, 10000], POINTS = 140, TRAIL = 16;

export function svg(parent, name, attributes = {}, text) {
  const node = document.createElementNS(NS, name);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
  if (text !== undefined) node.textContent = text;
  parent.append(node);
  return node;
}
export const hertz = f => f >= 1000 ? `${number(f / 1000, f % 1000 ? 1 : 0)} kHz` : `${Math.round(f)} Hz`;

export class Plot {
  constructor(host, { from = 60, to = 7600, min = -24, max = 9, label = "" }) {
    Object.assign(this, { host, from, to, min, max, label });
    host.classList.add("plot");
    this.root = svg(host, "svg", { role: "img" });
    this.axes = svg(this.root, "g");
    this.trail = svg(this.root, "g", { class: "trail" });
    this.curve = svg(this.root, "path", { class: "curve" });
    this.probe = svg(this.root, "g", { class: "probe", visibility: "hidden" });
    this.levels = new Array(POINTS + 1).fill(0);
    new ResizeObserver(() => this.layout()).observe(host);
    host.addEventListener("pointermove", e => this.read(e));
    host.addEventListener("pointerleave", () => this.probe.setAttribute("visibility", "hidden"));
  }
  get span() { return Math.log(this.to / this.from); }
  frequency(i) { return this.from * Math.exp(this.span * i / POINTS); }
  x(f) { return this.left + (this.width - this.left - 6) * Math.log(f / this.from) / this.span; }
  y(v) { return 8 + (this.height - 34) * (this.max - Math.min(this.max, Math.max(this.min, v))) / (this.max - this.min); }

  layout() {
    [this.width, this.height, this.left] = [this.host.clientWidth, this.host.clientHeight, 36];
    if (!this.width) return;
    this.root.setAttribute("viewBox", `0 0 ${this.width} ${this.height}`);
    this.axes.replaceChildren();
    this.trail.replaceChildren();
    for (let v = Math.ceil(this.min / 6) * 6; v <= this.max; v += 6) {
      if (v === 0) svg(this.axes, "path", { class: "zero", d: `M${this.left} ${this.y(0)}H${this.width - 6}` });
      svg(this.axes, "text", { x: this.left - 9, y: this.y(v) + 4, "text-anchor": "end" }, v > 0 ? `+${v}` : number(v, 0));
    }
    for (const f of TICKS) if (f >= this.from && f <= this.to && (this.width > 440 || ![50, 200, 2000].includes(f))) {
      svg(this.axes, "path", { class: "tick", d: `M${this.x(f)} ${this.height - 26}v5` });
      svg(this.axes, "text", { x: this.x(f), y: this.height - 6, "text-anchor": "middle" }, f >= 1000 ? `${f / 1000}k` : f);
    }
    this.paint();
  }
  range(range) {
    if (Object.entries(range).every(([key, v]) => this[key] === v)) return;
    Object.assign(this, range);
    this.layout();
  }
  paint() {
    if (!this.width) return;
    this.d = this.levels.map((v, i) => `${i ? "L" : "M"}${this.x(this.frequency(i)).toFixed(1)} ${this.y(v).toFixed(1)}`).join("");
    this.curve.setAttribute("d", this.d);
  }
  move(levels) {
    const jump = this.ghosted ? Math.max(...levels.map((v, i) => Math.abs(this.y(v) - this.y(this.ghosted[i])))) : Infinity;
    if (this.d && jump > 3) {
      const ghost = svg(this.trail, "path", { d: this.d });
      ghost.addEventListener("animationend", () => ghost.remove());
      if (this.trail.childElementCount > TRAIL) this.trail.firstChild.remove();
      this.ghosted = this.levels;
    }
    this.levels = levels;
    this.paint();
  }
  describe() {
    const at = [100, 500, 1000, 3000, 6000].map(f => `${hertz(f)} ${number(this.levels[Math.round(POINTS * Math.log(f / this.from) / this.span)] ?? 0)} dB`);
    this.root.setAttribute("aria-label", `${this.label}: ${at.join(", ")}`);
  }
  rest() {
    cancelAnimationFrame(this.frame);
    this.levels = this.levels.map(() => 0);
    this.trail.replaceChildren();
    this.ghosted = null;
    this.paint();
  }
  // Follows a knob at once.
  follow(at) {
    cancelAnimationFrame(this.frame);
    this.move(this.levels.map((_, i) => at(this.frequency(i))));
    this.describe();
  }
  // Slides to another curve.
  glide(at) {
    cancelAnimationFrame(this.frame);
    const goal = this.levels.map((_, i) => at(this.frequency(i))), from = this.levels, start = performance.now();
    if (matchMedia("(prefers-reduced-motion: reduce)").matches) { this.levels = goal; this.paint(); this.describe(); return; }
    const step = now => {
      const t = Math.min(1, (now - start) / 420), eased = 1 - (1 - t) ** 3;
      this.move(goal.map((v, i) => from[i] + (v - from[i]) * eased));
      if (t < 1) this.frame = requestAnimationFrame(step); else this.describe();
    };
    this.frame = requestAnimationFrame(step);
  }
  read(event) {
    const at = event.clientX - this.host.getBoundingClientRect().left;
    if (at < this.left || at > this.width - 6) return;
    const part = (at - this.left) / (this.width - this.left - 6), v = this.levels[Math.round(part * POINTS)], end = at > this.width - 130;
    this.probe.setAttribute("visibility", "visible");
    this.probe.replaceChildren();
    svg(this.probe, "circle", { cx: at, cy: this.y(v), r: 4.5 });
    svg(this.probe, "text", { x: at + (end ? -12 : 12), y: Math.max(16, this.y(v) - 12), "text-anchor": end ? "end" : "start" }, `${hertz(this.from * Math.exp(this.span * part))}  ${v > .05 ? "+" : ""}${number(v)} dB`);
  }
}
// Reads values taken at evenly spaced musical intervals.
export const sampled = (values, from, to) => f => {
  const at = Math.min(values.length - 1.001, Math.max(0, (values.length - 1) * Math.log(f / from) / Math.log(to / from))), i = Math.floor(at);
  return values[i] + (at - i) * (values[i + 1] - values[i]);
};
