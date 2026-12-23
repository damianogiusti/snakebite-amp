// Puts the page together: the same three views as the plugin, plus where the guitar comes from.
import { AudioRig } from "./audio.js";
import { CabinetSelector, Knob, Lamp, Sheet, Tape, element, print, spot } from "./controls.js";
import { loadDomain } from "./engine.js";
import { isPhone, layoutFor, WIDE } from "./layouts.js";
import { useGlyphs } from "./marker.js";
import { RIFFS } from "./riffs.js";
import { Tuner } from "./tuner.js";

const italian = navigator.language.toLowerCase().startsWith("it");
const t = (it, en) => italian ? it : en;
const localised = text => t(text.it, text.en);
const TAPE_ANGLES = [2.33, -2.34, 1.98, 1.82, -1.94, 1.86, 1.51, 1.8, -1.6, 1.63];
const ABOUT = "https://github.com/damianogiusti/snakebite-amp#licence";
const IMPULSE_CABINET = 2, TARGET_PEAK = -10, LEVEL_SECONDS = 5;
const MESSAGES = {
  EmptyName: ["Inserire un nome", "Enter a name"],
  NameTaken: ["Nome già in uso", "Name already in use"],
  FactoryReadOnly: ["I preset di fabbrica non sono modificabili", "Factory presets can't be modified"],
  NotFound: ["Preset non trovato", "Preset not found"],
  CannotWrite: ["Impossibile salvare il preset", "Could not save the preset"],
  CannotErase: ["Impossibile eliminare il preset", "Could not delete the preset"]
};

// The edge of a strip of tape within its 190 x 56 cut-out, to leave the board behind it.
function stripOutline(degrees) {
  const a = degrees * Math.PI / 180, half = [83, 16.5];
  const corners = [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([i, j]) => {
    const x = i * half[0], y = j * half[1];
    return `${95 + x * Math.cos(a) - y * Math.sin(a)}px ${28 + x * Math.sin(a) + y * Math.cos(a)}px`;
  });
  return `polygon(${corners.join(",")})`;
}

class App {
  constructor(domain, stage) {
    this.domain = domain;
    this.stage = stage;
    this.presets = domain.presets;
    this.parameters = domain.catalogue.parameters;
    this.indexOf = new Map(this.parameters.map((p, i) => [p.id, i]));
    this.values = Float32Array.from(this.parameters, p => p.initial);
    this.rig = new AudioRig(domain.wasm, this.values);
    this.rig.onReport = report => this.hear(report);
    this.rig.onStopped = () => this.refreshSources();
    this.impulse = "";
    this.sheet = new Sheet(stage);
    this.shown = "amp";
    this.listenForHelp(document.body);
    this.fit();
    this.loadPreset(this.presets.names().factory[0]);
    addEventListener("resize", () => this.fit());
  }

  // ---- building

  // Large screens show a whole view at once; on a phone, either way up, it fills the width and scrolls.
  fit() {
    if (document.activeElement?.closest(".typed")) return; // that was the on-screen keyboard
    const width = document.documentElement.clientWidth, layout = layoutFor(width, innerHeight);
    if (layout !== this.layout) this.build(layout);
    const compact = isPhone(width, innerHeight);
    document.body.className = `${layout.name} ${compact ? "compact" : ""}`;
    const footer = this.footer.offsetHeight;
    const scale = compact ? width / layout.width : Math.min(width / layout.width, (innerHeight - footer) / layout.height, 1.6);
    this.stage.style.setProperty("--scale", scale);
    this.scale = scale;
    this.place();
  }

  place() {
    const { width, pictures } = this.layout, height = pictures[this.shown][1], frame = this.stage.parentElement;
    Object.assign(this.stage.style, { width: `${width}px`, height: `${height}px` });
    Object.assign(frame.style, { width: `${width * this.scale}px`, height: `${height * this.scale}px` });
  }

  build(layout) {
    this.layout = layout;
    this.sheet.close();
    this.tuner?.root.hidden === false && this.rig.setTuning(false);
    this.stage.replaceChildren();
    this.footer?.remove();
    this.controls = new Map(); // parameter id -> show(value)
    this.views = {};
    for (const name of ["amp", "pedals", "board"]) {
      const [picture, height] = layout.pictures[name];
      const view = element(this.stage, "section", `view ${name}`, { w: layout.width, h: height });
      view.style.backgroundImage = `url(${picture})`;
      this.views[name] = view;
    }
    this.buildAmp(this.views.amp);
    this.buildPedals(this.views.pedals);
    this.buildBoard(this.views.board);
    this.buildFooter();
    this.show(this.shown);
    this.parameters.forEach((p, i) => this.controls.get(p.id)?.(this.values[i]));
    this.refresh();
  }

  knob(parent, { id, label, help }, place) {
    const index = this.indexOf.get(id);
    const knob = new Knob(parent, this.parameters[index], label, localised(help), {
      ...place, onChange: value => this.set(id, value), text: value => this.domain.text(index, value)
    });
    this.controls.set(id, value => knob.show(value));
  }

  buildAmp(view) {
    const at = this.layout;
    const { lead, presetVolume, side } = this.domain.catalogue;
    [...lead, presetVolume].forEach((k, i) => this.knob(view, k, at.lead[i]));
    side.forEach((k, i) => this.knob(view, k, { ...at.side[i], light: true }));
    for (const label of at.prints) print(view, ...label);
    const about = element(view, "a", "print about", { ...at.about, href: ABOUT, target: "_blank", rel: "noopener" });
    about.textContent = t("Codice, licenza e marchi", "Source, licence and trademarks");
    this.presetTape = new Tape(view, "Preset", t("Gestione dei preset. L'asterisco indica modifiche non salvate", "Preset management. The asterisk marks unsaved changes"),
      { ...at.preset, w: 160, h: 44, angle: -2.2, seed: 5, cap: 26, onClick: () => this.openPresets() });
    this.impulseTape = new Tape(view, "Impulse response", t("Carica una risposta all'impulso (WAV o AIFF)", "Loads an impulse response (WAV or AIFF)"),
      { ...at.impulse, w: 128, h: 42, angle: 1.6, seed: 8, cap: 23, onClick: () => this.chooseImpulse() });
    const cabinet = new CabinetSelector(view, t("Appetite, Illusion e Apocalyptic ricreano le casse dei dischi. IR usa il file caricato",
      "Appetite, Illusion and Apocalyptic recreate the album cabinets. IR uses the loaded file"), value => {
      if (value === IMPULSE_CABINET && !this.impulse) this.chooseImpulse(); else this.set("cabinet", value);
    }, at.cabinet);
    this.controls.set("cabinet", value => cabinet.show(value));
    this.inputLamp = new Lamp(view, at.inputLamp.x, at.inputLamp.y);
    this.outputLamp = new Lamp(view, at.outputLamp.x, at.outputLamp.y);
    spot(view, "Set level", t("Regola il livello di ingresso: suonare forte per 5 secondi", "Sets the input level: play hard for 5 seconds"),
      { ...at.set, radius: 15, onPress: () => this.measureLevel() });
    spot(view, "Go to the pedals", t("Apre i pedali", "Opens the pedals"), { ...at.toPedals, radius: 29, onPress: () => this.show("pedals") });
    spot(view, "Go to the footswitches", t("Apre i footswitch", "Opens the footswitches"), { ...at.toBoard, radius: 29, onPress: () => this.show("board") });
    this.tuner = new Tuner(view, t, at.tuner);
    const toggle = element(view, "button", "toggle", { ...at.tunerSwitch, role: "switch", "aria-checked": false, "aria-label": "Tuner", "data-help": t("Accordatore", "Tuner") });
    toggle.addEventListener("click", () => {
      const on = this.tuner.root.hidden;
      this.tuner.root.hidden = !on;
      this.tuner.clear();
      toggle.setAttribute("aria-checked", on);
      this.rig.setTuning(on);
    });
  }

  buildPedals(view) {
    const { pedals, fx } = this.domain.catalogue;
    const places = [[[0, 136]], [[-38, 136], [38, 136]], [[-38, 84], [38, 84], [0, 202]]]; // by number of knobs
    let next = 0;
    pedals.forEach((pedal, i) => {
      const { x, y: top } = this.layout.pedals[i];
      for (const [dx, dy] of places[pedal.knobs - 1]) this.knob(view, fx[next++], { x: x + dx, y: top + dy, light: true, small: true });
      const lamp = new Lamp(view, x, top + 340, true);
      spot(view, pedal.label, localised(pedal.help), { x, y: top + 396, radius: 36, onPress: () => this.set(pedal.id, this.get(pedal.id) > 0.5 ? 0 : 1) });
      this.controls.set(pedal.id, value => lamp.light(value > 0.5 ? "red" : null));
    });
    this.buildWayBack(view);
  }

  buildBoard(view) {
    this.slots = TAPE_ANGLES.map((angle, i) => {
      const { x, y } = this.layout.slots[i], name = `Footswitch ${i + 1}`;
      spot(view, name, t("Richiama il preset assegnato", "Recalls the assigned preset"), {
        x, y, radius: 36, onPress: () => { const preset = this.presets.names().slots[i]; if (preset) this.loadPreset(preset); else this.openSlot(i); }
      });
      return {
        tape: new Tape(view, name, t("Assegna o salva un preset su questo footswitch", "Assigns or saves a preset to this footswitch"),
          { x, y: y - this.layout.slotTape, w: 172, h: 46, angle, seed: i + 3, cap: 27, onClick: () => this.openSlot(i) }),
        lamp: new Lamp(view, x, y - 56, true)
      };
    });
    this.buildWayBack(view);
  }

  buildWayBack(view) {
    const { x, y, labelX, labelY } = this.layout.back;
    print(view, "AMP", labelX, labelY, 17, "var(--ink)");
    spot(view, "Back to the amp", t("Torna all'ampli", "Back to the amp"), { x, y, radius: 29, onPress: () => this.show("amp") });
  }

  // The line that explains things and the tapes that choose the guitar: always in sight.
  buildFooter() {
    this.footer = element(document.body, "footer", "");
    this.help = element(this.footer, "div", "help", { role: "status" });
    const tapes = element(this.footer, "div", "tapes");
    const sources = [
      ["riff", t("Riff", "Riff"), t("Sceglie un riff con cui provare l'ampli", "Picks a riff to try the amp with"), () => this.openRiffs()],
      ["file", t("File", "File"), t("Suona una registrazione di chitarra pulita", "Plays a recording of a clean guitar"), () => this.pickFile("audio-file", file => this.play("file", () => this.rig.playFile(file)))],
      ["guitar", t("Chitarra", "Guitar"), t("Usa la chitarra collegata al dispositivo. Usare le cuffie", "Uses the guitar connected to the device. Wear headphones"), () => this.play("guitar", () => this.rig.playGuitar())]
    ];
    this.sources = sources.map(([kind, words, help, start], i) => {
      const slot = [0, 2, 3][i], from = WIDE.slots[slot];
      const tape = new Tape(tapes, words, help, {
        w: 190, h: 56, angle: TAPE_ANGLES[slot], seed: 11 + i, cap: 27, loose: true,
        onClick: () => { if (this.rig.kind === kind && kind !== "riff") this.rig.stop(); else start(); }
      });
      tape.root.style.setProperty("--from", `${-(from.x - 95)}px ${-(from.y - WIDE.slotTape - 28)}px`);
      tape.root.style.setProperty("--outline", stripOutline(TAPE_ANGLES[slot]));
      return { kind, words, tape };
    });
    this.refreshSources();
  }

  // ---- state

  get(id) { return this.values[this.indexOf.get(id)]; }
  set(id, value) {
    this.values[this.indexOf.get(id)] = value;
    this.controls.get(id)?.(value);
    this.rig.setValues(this.values);
    this.refresh();
  }

  modified() {
    if (!this.reference) return false;
    return Object.entries(this.reference.values).some(([id, value]) => Math.abs(this.get(id) - value) > 0.002 * (this.parameters[this.indexOf.get(id)].max - this.parameters[this.indexOf.get(id)].min))
      || (this.reference.impulse && this.reference.impulse !== this.impulse);
  }

  loadPreset(name) {
    const preset = this.presets.data(name);
    if (!preset) { this.say(t(...MESSAGES.NotFound)); return; }
    this.current = name;
    this.reference = preset;
    for (const [id, value] of Object.entries(preset.values)) if (this.indexOf.has(id)) this.values[this.indexOf.get(id)] = value;
    this.parameters.forEach((p, i) => this.controls.get(p.id)?.(this.values[i]));
    this.rig.setValues(this.values);
    if (preset.impulse && preset.impulse !== this.impulse) this.say(t("Ricaricare la IR: ", "Load this IR again: ") + preset.impulse);
    this.refresh();
  }

  refresh() {
    this.presetTape.write(this.current ? this.presets.tapeName(this.current) + (this.modified() ? "*" : "") : t("Senza nome", "Untitled"));
    this.impulseTape.write(this.impulse ? this.impulse.slice(-14) : "No IR");
    this.presets.names().slots.forEach((name, i) => {
      this.slots[i].tape.write(name && this.presets.tapeName(name));
      this.slots[i].lamp.light(name && name === this.current ? "red" : null);
    });
  }

  show(name) {
    for (const [key, view] of Object.entries(this.views)) view.hidden = key !== name;
    this.shown = name;
    this.hint = "";
    this.drawHelp();
    this.place();
    scrollTo(0, 0);
  }

  // ---- sources

  async play(kind, start) {
    try { await start(); } catch (error) {
      console.error(error);
      this.say(this.failure(kind));
    }
    this.refreshSources();
  }

  failure(kind) {
    switch (kind) {
      case "guitar": return t("Ingresso audio non disponibile", "Audio input not available");
      case "riff": return t("Riff non disponibile. Controllare la connessione", "Riff not available. Check the connection");
      default: return t("File audio non leggibile", "Unreadable audio file");
    }
  }

  // Picking another one while a riff plays switches to it without a gap.
  openRiffs() {
    const playing = this.rig.kind === "riff";
    const riffs = RIFFS.map((riff, i) => ({ text: riff.name, act: () => this.playRiff(riff), marked: playing && riff === this.riff, gap: playing && i === 0 }));
    const rows = playing ? [{ text: "Stop", act: () => this.rig.stop() }, ...riffs] : riffs;
    this.sheet.show(t("Riff di TONE3000", "Riffs by TONE3000"), rows, this.above(this.sources[0].tape));
  }

  async playRiff(riff) {
    const wanted = this.riffWanted = riff;
    this.say(t("Caricamento: ", "Loading: ") + riff.name);
    await this.play("riff", async () => {
      await this.rig.playRiff(riff);
      if (wanted !== this.riffWanted) return;
      if (this.rig.kind === "riff") this.riff = riff;
      this.say("");
    });
  }

  refreshSources() {
    for (const { kind, words, tape } of this.sources) {
      const on = this.rig.kind === kind;
      tape.write(!on ? words : kind === "riff" ? this.riff?.name ?? words : "Stop");
      tape.root.classList.toggle("lit", on);
    }
  }

  pickFile(id, use) {
    const input = document.getElementById(id);
    input.value = "";
    input.onchange = () => { if (input.files[0]) use(input.files[0]); };
    input.click();
  }

  chooseImpulse() {
    this.pickFile("impulse-file", async file => {
      try { await this.rig.loadImpulse(file); } catch {
        this.say(t("File IR non leggibile. Sono supportati i formati WAV e AIFF", "Unreadable IR file. WAV and AIFF are supported"));
        return;
      }
      this.impulse = file.name.replace(/\.[^.]+$/, "");
      this.set("cabinet", IMPULSE_CABINET);
      this.say(t("IR caricata: ", "IR loaded: ") + this.impulse);
    });
  }

  measureLevel() {
    if (!this.rig.kind) { this.say(t("Nessun segnale in ingresso", "No input signal")); return; }
    this.levelPeak = 0;
    this.levelEnds = performance.now() + LEVEL_SECONDS * 1000;
  }

  hear({ input, output, pitch }) {
    this.inputLevel = Math.max(input * 10 ** (this.get("input") / 20), (this.inputLevel ?? 0) * 0.9);
    this.outputLevel = Math.max(output, (this.outputLevel ?? 0) * 0.9);
    const colour = level => level >= 0.95 ? "red" : level > 0.02 ? "amber" : null;
    this.inputLamp.light(colour(this.inputLevel));
    this.outputLamp.light(colour(this.outputLevel));
    if (!this.tuner.root.hidden) this.tuner.hear(pitch);
    if (this.levelEnds) {
      this.levelPeak = Math.max(this.levelPeak, input);
      const left = this.levelEnds - performance.now();
      if (left > 0) this.say(t("Suonare forte: ", "Play hard: ") + Math.ceil(left / 1000));
      else { this.levelEnds = null; this.finishLevel(20 * Math.log10(Math.max(this.levelPeak, 1e-5))); }
    }
  }

  finishLevel(peak) {
    if (peak < -60) { this.say(t("Nessun segnale in ingresso", "No input signal")); return; }
    if (peak > -0.3) { this.say(t("Segnale in clipping: ridurre il gain dell'interfaccia", "Signal clipping: lower the interface gain")); return; }
    this.set("input", Math.min(36, Math.max(-24, TARGET_PEAK - peak)));
    this.say(t("Livello di ingresso regolato", "Input level set"));
  }

  // ---- presets

  report(error, done) {
    this.say(error === "None" ? done : t(...MESSAGES[error]));
    this.refresh();
    return error === "None";
  }

  store(name, then) {
    if (!this.report(this.presets.save(name, this.get("cabinet") === IMPULSE_CABINET ? this.impulse : "", this.values), t("Preset salvato", "Preset saved"))) return;
    this.current = name;
    this.reference = this.presets.data(name);
    then?.(name);
    this.refresh();
  }

  saveAs(near, then) {
    const start = this.current && !this.presets.isFactory(this.current) ? this.current.toUpperCase() : "";
    this.sheet.ask(t("Nome del preset", "Preset name"), start, t("Salva", "Save"), t("Annulla", "Cancel"), near, name => {
      if (name && !this.presets.isFactory(name) && this.presets.exists(name))
        this.sheet.show(t("Sostituire ", "Replace ") + name + "?", [
          { text: t("Sostituisci", "Replace"), act: () => this.store(name, then) }, { text: t("Annulla", "Cancel"), act: () => {} }], near);
      else this.store(name, then);
    });
  }

  // Where a tape of the footer is, on the stage: the paper opens over it.
  above(tape) {
    const from = tape.root.getBoundingClientRect(), stage = this.stage.getBoundingClientRect();
    return { x: (from.left + from.width / 2 - stage.left) / this.scale, y: (from.top - stage.top) / this.scale };
  }

  near(tape) { return { x: parseFloat(tape.root.style.left) - 60, y: parseFloat(tape.root.style.top) + 48 }; }

  openPresets() {
    const near = this.near(this.presetTape), now = this.current, { factory, user } = this.presets.names();
    const pick = (name, i) => ({ text: name, act: () => this.loadPreset(name), marked: name === now, gap: i === 0 });
    const rows = [...factory.map(name => pick(name)), ...user.map(pick), { text: t("+ Salva come nuovo", "+ Save as new"), act: () => this.saveAs(near), gap: true }];
    if (now && !this.presets.isFactory(now)) rows.push(
      { text: t("Aggiorna ", "Update ") + now, act: () => this.store(now) },
      { text: t("Rinomina", "Rename"), act: () => this.sheet.ask(t("Nuovo nome", "New name"), now, t("Salva", "Save"), t("Annulla", "Cancel"), near, to => {
        if (this.report(this.presets.rename(now, to), "")) { this.current = to; this.refresh(); }
      }) },
      { text: t("Elimina", "Delete"), act: () => this.sheet.show(t("Eliminare ", "Delete ") + now + "?", [
        { text: t("Elimina", "Delete"), act: () => { if (this.report(this.presets.remove(now), t("Preset eliminato", "Preset deleted"))) { this.current = this.reference = null; this.refresh(); } } },
        { text: t("Annulla", "Cancel"), act: () => {} }], near) });
    this.sheet.show("Preset", rows, near);
  }

  openSlot(i) {
    const near = this.layout.slots[i], { factory, user, slots } = this.presets.names();
    const assign = name => { this.presets.assign(i, name); this.refresh(); };
    const rows = [{ text: t("+ Salva come nuovo", "+ Save as new"), act: () => this.saveAs(near, assign) }];
    if (slots[i]) rows.push({ text: t("Rimuovi", "Remove"), act: () => assign("") });
    [...factory, ...user].forEach((name, n) => rows.push({ text: name, act: () => assign(name), marked: name === slots[i], gap: n === 0 }));
    this.sheet.show(`Footswitch ${i + 1}`, rows, near);
  }

  // ---- the help line

  listenForHelp(page) {
    const update = e => { this.hint = e.target.closest?.("[data-help]")?.dataset.help ?? ""; this.drawHelp(); };
    page.addEventListener("pointerover", update);
    page.addEventListener("focusin", update);
  }
  say(message) {
    this.notice = message;
    clearTimeout(this.noticeTimer);
    this.noticeTimer = setTimeout(() => { this.notice = ""; this.drawHelp(); }, 6000);
    this.drawHelp();
  }
  drawHelp() { this.help.textContent = this.notice || this.hint || ""; }
}

const stage = document.getElementById("stage");
document.documentElement.lang = italian ? "it" : "en";
const domain = await loadDomain();
useGlyphs(domain.catalogue.glyphs);
window.snakebite = new App(domain, stage);
