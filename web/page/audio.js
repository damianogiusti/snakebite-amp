// Where the guitar comes from and where the amp goes: the browser's audio graph.
//
// A graph is cheap to make once the engine is prepared, and it is thrown away
// whenever the page has been in the background: phones take the output from a
// page they hide and slow its audio thread down, and neither always recovers.
import { loadRiff } from "./riffs.js";

const TAIL_SECONDS = 2;      // what rings on after a stop, before the processor rests
const RESUME_TIMEOUT = 2000; // ms

const onTouchDevice = matchMedia("(pointer: coarse)").matches;
const wait = ms => new Promise(resolve => setTimeout(resolve, ms));

export class AudioRig {
  constructor(wasm, values) {
    this.wasm = wasm;
    this.values = values;
    this.onReport = () => {};
    this.onStopped = () => {};
    this.kind = null;          // "riff", "file" or "guitar" while something plays
    this.request = null;       // the latest thing asked for: older ones give up
    this.starting = null;      // the same, until it plays
    this.settings = new Map(); // what a new graph has to be told, by message type
    this.engines = new Map();  // sample rate -> the prepared engine's memory
    this.graph = this.makeGraph("interactive");
    this.graph.ready.then(() => this.rest(), () => {}); // reported when somebody wants to play
    document.addEventListener("visibilitychange", () => { if (document.hidden) this.leave(); });
  }

  // ---- the graph

  makeGraph(latencyHint) {
    const context = new AudioContext({ latencyHint });
    const graph = { context, latencyHint, node: null };
    graph.ready = this.addEngine(graph);
    context.addEventListener("statechange", () => { // a call or another app took the output
      if (graph === this.graph && context.state === "interrupted") this.leave();
    });
    return graph;
  }

  async addEngine(graph) {
    const { context } = graph;
    const [memory] = await Promise.all([this.prepareEngine(context.sampleRate), context.audioWorklet.addModule("worklet.js")]);
    const node = new AudioWorkletNode(context, "snakebite", {
      numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2], channelCount: 1, channelCountMode: "explicit",
      processorOptions: { wasm: this.wasm, memory }
    });
    await new Promise((resolve, reject) => {
      node.onprocessorerror = () => { reject(new Error("The audio engine stopped")); if (graph === this.graph) this.leave(); };
      node.port.onmessage = ({ data }) => {
        if (data.type === "ready") resolve();
        else if (data.type === "error") reject(new Error(data.message));
        else if (graph === this.graph) this.onReport(data);
      };
    });
    node.connect(context.destination);
    node.port.postMessage({ type: "values", values: this.values });
    this.settings.forEach(message => node.port.postMessage(message));
    graph.node = node;
  }

  prepareEngine(sampleRate) {
    if (!this.engines.has(sampleRate)) {
      const engine = new Promise((resolve, reject) => {
        const worker = new Worker("prepare.js", { type: "module" });
        worker.onmessage = ({ data }) => { worker.terminate(); resolve(data); };
        worker.onerror = event => { worker.terminate(); this.engines.delete(sampleRate); reject(new Error(event.message)); };
        worker.postMessage({ wasm: this.wasm, values: this.values, sampleRate });
      });
      this.engines.set(sampleRate, engine);
    }
    return this.engines.get(sampleRate);
  }

  // A graph that is running. Must be called from a click: browsers only allow sound after one.
  async open(kind) {
    // Recordings can wait for a longer, safer buffer on a phone; a guitar can't.
    const latencyHint = onTouchDevice && kind !== "guitar" ? "playback" : "interactive";
    if (this.stale || this.graph.latencyHint !== latencyHint || this.graph.context.state === "closed") this.renew(latencyHint);
    if (await this.runs(this.graph)) return this.graph;
    this.renew(latencyHint);
    if (await this.runs(this.graph)) return this.graph;
    throw new Error("The audio output did not start");
  }

  renew(latencyHint) {
    this.release();
    if (this.graph.context.state !== "closed") this.graph.context.close();
    this.graph = this.makeGraph(latencyHint);
    this.stale = false;
  }

  async runs({ context, ready }) {
    clearTimeout(this.resting);
    const resumed = context.resume().catch(() => {}); // first, while the click still counts
    await ready;
    await Promise.race([resumed, wait(RESUME_TIMEOUT)]);
    const start = context.currentTime;
    for (const deadline = performance.now() + RESUME_TIMEOUT; performance.now() < deadline; await wait(20))
      if (context.currentTime > start) return true;
    return false;
  }

  // The page is hidden, or lost the output. A phone stops; a computer keeps playing behind other windows.
  leave() {
    this.stale = true;
    if (onTouchDevice || this.graph.context.state !== "running") this.stop();
  }

  // The engine costs as much for silence as for music, so it stops when nothing plays.
  rest() { if (!this.kind && !this.starting && this.graph.context.state === "running") this.graph.context.suspend(); }

  // ---- settings

  tell(message) { this.graph.node?.port.postMessage(message); }
  keep(message) { this.settings.set(message.type, message); this.tell(message); }

  setValues(values) {
    this.values = values;
    this.tell({ type: "values", values });
  }

  setTuning(on) {
    this.keep({ type: "tuner", on });
    this.keep({ type: "mute", on });
  }

  async loadImpulse(file) {
    const decoder = new OfflineAudioContext(1, 1, 48000);
    const audio = await decoder.decodeAudioData(await file.arrayBuffer());
    const samples = audio.getChannelData(0).slice(0, audio.sampleRate * 2);
    if (!samples.some(x => Math.abs(x) > 1e-6)) throw new Error("silent");
    this.keep({ type: "impulse", samples, rate: audio.sampleRate });
  }

  // ---- sources

  playRiff(riff) { return this.playRecording("riff", () => loadRiff(riff)); }
  playFile(file) { return this.playRecording("file", () => file.arrayBuffer()); }

  playRecording(kind, read) {
    return this.start(kind, async context => {
      const buffer = await context.decodeAudioData(await read());
      const source = new AudioBufferSourceNode(context, { buffer, loop: true });
      source.start();
      return { source, release: () => source.stop() };
    });
  }

  playGuitar() {
    return this.start("guitar", async context => {
      // The browser's voice processing would ruin a guitar.
      const stream = await navigator.mediaDevices.getUserMedia({
        audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false }
      });
      const release = () => stream.getTracks().forEach(track => track.stop());
      stream.getTracks().forEach(track => track.addEventListener("ended", () => this.stop())); // unplugged
      return { source: context.createMediaStreamSource(stream), release };
    });
  }

  // What is playing goes on until the next thing is ready.
  async start(kind, makeSource) {
    const request = this.request = this.starting = {};
    try {
      const { context, node } = await this.open(kind);
      const playing = await makeSource(context);
      if (request !== this.request || context !== this.graph.context) { playing.release(); return; } // changed their mind meanwhile
      this.release();
      playing.source.connect(node);
      this.playing = playing;
      this.kind = kind;
    } finally {
      if (this.starting === request) this.starting = null;
      this.restSoon();
    }
  }

  stop() {
    this.request = this.starting = null;
    this.release();
    this.restSoon();
    this.onStopped();
  }

  release() {
    this.playing?.source.disconnect();
    this.playing?.release();
    this.playing = this.kind = null;
  }

  restSoon() {
    clearTimeout(this.resting);
    this.resting = setTimeout(() => this.rest(), TAIL_SECONDS * 1000);
  }
}
