// The amp's hardware as page elements. Positions are in the plugin window's units.
import { write } from "./marker.js";

const FRAMES = 101, COLUMNS = 10, DRAG_PIXELS = 180;

export function element(parent, tag, className, { x, y, w, h, ...attributes } = {}) {
  const e = document.createElement(tag);
  e.className = className;
  if (x !== undefined) e.style.left = `${x}px`;
  if (y !== undefined) e.style.top = `${y}px`;
  if (w !== undefined) e.style.width = `${w}px`;
  if (h !== undefined) e.style.height = `${h}px`;
  for (const [name, value] of Object.entries(attributes)) e.setAttribute(name, value);
  parent.append(e);
  return e;
}

export function print(parent, text, x, y, size, colour) {
  const e = element(parent, "div", "print", { x, y });
  e.style.fontSize = `${size * 0.85}px`; // the plugin measures lettering by line height
  if (colour) e.style.color = colour;
  e.textContent = text;
  return e;
}

export const toPosition = (p, value) => ((value - p.min) / (p.max - p.min)) ** p.skew;
export function toValue(p, position) {
  const raw = p.min + (p.max - p.min) * Math.min(1, Math.max(0, position)) ** (1 / p.skew);
  return Math.min(p.max, p.min + Math.round((raw - p.min) / p.step) * p.step);
}

const scaleMarks = Array.from({ length: 11 }, (_, i) => {
  const a = (-144 + 28.8 * i) * Math.PI / 180, main = i % 5 === 0, r = main ? 36.5 : 34.5;
  return `<line x1="${30.5 * Math.sin(a)}" y1="${-30.5 * Math.cos(a)}" x2="${r * Math.sin(a)}" y2="${-r * Math.cos(a)}" stroke-width="${main ? 1.6 : 1}"/>`;
}).join("");

export class Knob {
  constructor(parent, parameter, label, help, { x, y, light, small, onChange, text }) {
    Object.assign(this, { parameter, onChange, text });
    this.root = element(parent, "div", `knob ${light ? "light" : ""} ${small ? "small" : ""}`, {
      x, y, role: "slider", tabindex: 0, "aria-label": parameter.name, "aria-valuemin": parameter.min, "aria-valuemax": parameter.max, "data-help": help
    });
    this.root.innerHTML = `<div class="label"></div><svg width="84" height="84" viewBox="-42 -42 84 84" stroke="currentColor" opacity=".85">${scaleMarks}</svg><div class="cap"></div><div class="value"></div>`;
    this.root.querySelector(".label").textContent = label;
    this.cap = this.root.querySelector(".cap");
    this.readout = this.root.querySelector(".value");
    this.listen();
  }

  listen() {
    const { root, parameter } = this;
    let from = null;
    root.addEventListener("pointerdown", e => {
      root.setPointerCapture(e.pointerId);
      from = { x: e.clientX, y: e.clientY, position: toPosition(parameter, this.value) };
    });
    root.addEventListener("pointermove", e => {
      if (from) this.turnTo(from.position + (e.clientX - from.x + from.y - e.clientY) / DRAG_PIXELS);
    });
    for (const type of ["pointerup", "pointercancel"]) root.addEventListener(type, () => { from = null; });
    root.addEventListener("dblclick", () => this.onChange(parameter.initial));
    root.addEventListener("wheel", e => { e.preventDefault(); this.turnTo(toPosition(parameter, this.value) - e.deltaY / 1200); }, { passive: false });
    root.addEventListener("keydown", e => {
      const step = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 }[e.key];
      if (!step) return;
      e.preventDefault();
      this.turnTo(toPosition(parameter, this.value) + step / 100);
    });
  }

  turnTo(position) { this.onChange(toValue(this.parameter, position)); }

  show(value) {
    this.value = value;
    const frame = Math.round(toPosition(this.parameter, value) * (FRAMES - 1));
    this.cap.style.backgroundPosition = `${-(frame % COLUMNS) * 84}px ${-Math.floor(frame / COLUMNS) * 84}px`;
    this.readout.textContent = this.text(value);
    this.root.setAttribute("aria-valuenow", value);
    this.root.setAttribute("aria-valuetext", this.text(value));
  }
}

export class Tape {
  constructor(parent, name, help, { x, y, w, h, angle, seed, cap, loose, onClick }) {
    Object.assign(this, { name, angle, seed, cap, width: w, height: h });
    this.root = element(parent, "button", `tape ${loose ? "loose" : ""}`, { x, y, w, h, "aria-label": name, "data-help": help });
    this.root.style.setProperty("--angle", `${angle}deg`);
    this.root.addEventListener("click", onClick);
  }
  write(words) {
    if (words === this.words) return;
    this.words = words;
    this.root.setAttribute("aria-label", `${this.name}: ${words}`);
    if (!words) { this.root.innerHTML = ""; return; }
    const ink = write(words, { maxWidth: this.width - 20, cap: this.cap, degrees: this.angle, seed: this.seed });
    this.root.innerHTML = `<svg viewBox="${-this.width / 2} ${-this.height / 2} ${this.width} ${this.height}"><path fill="rgba(20,16,12,.93)" transform="${ink.transform}" d="${ink.path}"/></svg>`;
  }
}

export function spot(parent, name, help, { x, y, radius, onPress }) {
  const e = element(parent, "button", "spot", { x, y, w: 2 * radius, h: 2 * radius, "aria-label": name, "data-help": help });
  // Like the real thing: it acts when pressed, not when released.
  e.addEventListener("pointerdown", onPress);
  e.addEventListener("keydown", event => { if (event.key === "Enter" || event.key === " ") { event.preventDefault(); onPress(); } });
  return e;
}

export class Lamp {
  constructor(parent, x, y, big) {
    this.base = `lamp ${big ? "big" : "small"}`;
    this.root = element(parent, "div", this.base, { x, y });
  }
  light(colour) { this.root.className = `${this.base} ${colour ?? ""}`; }
}

const CABINETS = [["OFF", 0], ["APPETITE", 1], ["ILLUSION", 3], ["APOCALYPTIC", 4], ["IR", 2]]; // label, parameter value
const ANGLES = [-110, -55, 0, 55, 110];

export class CabinetSelector {
  constructor(parent, help, onChange, { x, y }) {
    this.onChange = onChange;
    this.root = element(parent, "div", "selector", { x, y, role: "slider", tabindex: 0, "aria-label": "Cabinet", "data-help": help });
    this.root.innerHTML = `<svg width="190" height="134" font-family="Lettering" font-size="11.5" fill="#efe8da" stroke="none">${CABINETS.map(([label], i) => {
      const a = ANGLES[i] * Math.PI / 180, s = Math.sin(a), k = Math.cos(a), anchor = i < 2 ? "end" : i > 2 ? "start" : "middle";
      return `<g><line stroke="#efe8da" stroke-width="1.5" x1="${80 + 37 * s}" y1="${81 - 37 * k}" x2="${80 + 42 * s}" y2="${81 - 42 * k}"/>
        <text text-anchor="${anchor}" dominant-baseline="central" x="${80 + 46 * s + (i < 2 ? -2 : i > 2 ? 2 : 0)}" y="${81 - (i === 2 ? 50 : 46 * k)}">${label}</text></g>`;
    }).join("")}</svg><div class="cap"></div>`;
    this.cap = this.root.querySelector(".cap");
    this.root.addEventListener("pointerdown", e => {
      const box = this.root.getBoundingClientRect(), scale = box.width / 190;
      const dx = (e.clientX - box.left) / scale - 80, dy = (e.clientY - box.top) / scale - 81;
      if (Math.hypot(dx, dy) < 24) { this.choose((this.position + 1) % 5); return; }
      const angle = Math.atan2(dx, -dy) * 180 / Math.PI;
      this.choose(ANGLES.reduce((best, a, i) => Math.abs(angle - a) < Math.abs(angle - ANGLES[best]) ? i : best, 0));
    });
    this.root.addEventListener("keydown", e => {
      const step = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key];
      if (step) { e.preventDefault(); this.choose(Math.min(4, Math.max(0, this.position + step))); }
    });
  }
  choose(position) { this.onChange(CABINETS[position][1]); }
  show(value) {
    this.position = CABINETS.findIndex(([, v]) => v === Math.round(value));
    this.cap.style.backgroundPosition = `${-this.position * 84}px 0`;
    this.root.querySelectorAll("g").forEach((g, i) => { g.style.opacity = i === this.position ? 1 : 0.72; });
    this.root.setAttribute("aria-valuetext", CABINETS[this.position][0]);
  }
}

// The sheet of paper with a hand-written list, or a name to write.
export class Sheet {
  constructor(stage) { this.stage = stage; }

  show(title, rows, near) { this.open(title, near, sheet => this.fill(sheet, rows)); }

  ask(title, start, save, cancel, near, done) {
    this.open(title, near, sheet => {
      const field = element(sheet, "label", "typed");
      const draw = text => { field.querySelector("svg")?.remove(); field.insertAdjacentHTML("afterbegin", this.hand(`${text}`, 30, 300, "rgba(20,16,12,.93)", 62, true)); };
      const input = element(field, "input", "", { maxlength: 16, "aria-label": title });
      input.value = start;
      draw(start);
      input.addEventListener("input", () => { input.value = input.value.toUpperCase(); draw(input.value); });
      const accept = () => { this.close(); done(input.value.trim()); };
      input.addEventListener("keydown", e => { if (e.key === "Enter") accept(); });
      this.fill(sheet, [{ text: save, act: accept }, { text: cancel, act: () => {} }]);
      setTimeout(() => input.focus());
    });
  }

  open(title, { x, y }, content) {
    this.close();
    this.shade = element(document.body, "div", "shade");
    this.shade.addEventListener("pointerdown", e => { if (e.target === this.shade) this.close(); });
    this.escape = e => { if (e.key === "Escape") this.close(); };
    addEventListener("keydown", this.escape);
    const sheet = element(this.shade, "div", "sheet", { role: "dialog", "aria-label": title });
    sheet.innerHTML = this.hand(title, 22, 312, "rgba(163,35,26,.88)", 34);
    content(sheet);
    this.keepInSight(sheet, x, y);
  }

  // Near what was pressed, but always inside the part of the page that shows.
  keepInSight(sheet, x, y) {
    const { clientWidth, clientHeight } = this.shade, stage = this.stage.getBoundingClientRect(), margin = 12;
    const onStage = stage.width / this.stage.offsetWidth, scale = Math.max(0.8, onStage); // still readable, still easy to hit
    sheet.style.scale = scale;
    sheet.querySelector(".rows").style.maxHeight = `${Math.min(520, (clientHeight - 2 * margin) / scale - (sheet.offsetHeight - sheet.querySelector(".rows").offsetHeight))}px`;
    const width = sheet.offsetWidth * scale, height = sheet.offsetHeight * scale;
    const clamp = (value, high) => Math.max(margin, Math.min(high - margin, value));
    sheet.style.left = `${clamp(stage.left + x * onStage - width / 2, clientWidth - width)}px`;
    sheet.style.top = `${clamp(stage.top + y * onStage - height / 2, clientHeight - height)}px`;
  }

  fill(sheet, rows) {
    const list = element(sheet, "div", "rows");
    for (const { text, act, marked, gap } of rows) {
      const row = element(list, "button", gap ? "gap" : "", { "aria-label": text });
      row.innerHTML = this.hand(text, 17, 270, "rgba(20,16,12,.93)", 34, false, marked);
      row.addEventListener("click", () => { this.close(); act(); });
    }
  }

  hand(text, cap, maxWidth, colour, height, cursor, marked) {
    const ink = write(text, { maxWidth, cap, align: "left" }), end = ink.width;
    return `<svg width="320" height="${height}" viewBox="0 ${-height / 2} 320 ${height}"><path fill="${colour}" transform="${ink.transform}" d="${ink.path}"/>${cursor ? `<rect x="${(text ? end : 0) + 6}" y="-15" width="2.5" height="30" fill="${colour}"/>` : ""}${marked ? `<path d="M${end + 14} 0l5 7l12 -16" fill="none" stroke="rgba(163,35,26,.88)" stroke-width="3.2" stroke-linecap="round"/>` : ""}</svg>`;
  }

  close() {
    this.shade?.remove();
    this.shade = null;
    removeEventListener("keydown", this.escape);
  }
}
