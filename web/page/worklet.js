// Runs the signal chain on the browser's audio thread.
import createModule from "./snakebite.js";

const REPORT_SECONDS = 1 / 30;

class SnakebiteProcessor extends AudioWorkletProcessor {
  constructor({ processorOptions: { wasm, memory } }) {
    super();
    this.waiting = [];
    this.port.onmessage = ({ data }) => this.engine ? this.receive(data) : this.waiting.push(data);
    this.sinceReport = 0;
    this.tuning = false;
    createModule({ wasmBinary: wasm })
      .then(engine => this.start(engine, memory))
      .catch(error => this.port.postMessage({ type: "error", message: String(error) }));
  }

  // `memory` comes from the same module, already prepared (see prepare.js).
  start(engine, memory) {
    engine.HEAPU8.set(memory);
    this.values = engine._parameterValues() / 4;
    this.input = engine._inputBuffer() / 4;
    this.left = engine._outputBuffer(0) / 4;
    this.right = engine._outputBuffer(1) / 4;
    this.engine = engine;
    this.waiting.forEach(message => this.receive(message));
    this.port.postMessage({ type: "ready", latency: engine._latencySamples() / sampleRate });
  }

  receive(message) {
    const { engine } = this;
    switch (message.type) {
      case "values": engine.HEAPF32.set(message.values, this.values); engine._applyParameters(); break;
      case "impulse": engine.HEAPF32.set(message.samples, engine._impulseBuffer(message.samples.length) / 4); engine._loadImpulse(message.rate); break;
      case "mute": engine._setMuted(message.on ? 1 : 0); break;
      case "tuner": this.tuning = message.on; break;
    }
  }

  process([input], [output]) {
    const { engine } = this;
    if (!engine) return true;
    const frames = output[0].length, heap = engine.HEAPF32;
    if (input[0]) heap.set(input[0], this.input); else heap.fill(0, this.input, this.input + frames);
    engine._processAudio(frames);
    output[0].set(heap.subarray(this.left, this.left + frames));
    output[1]?.set(heap.subarray(this.right, this.right + frames));
    this.report(frames);
    return true;
  }

  report(frames) {
    this.sinceReport += frames / sampleRate;
    if (this.sinceReport < REPORT_SECONDS) return;
    this.sinceReport = 0;
    this.port.postMessage({
      type: "report", input: this.engine._takeInputPeak(), output: this.engine._takeOutputPeak(),
      pitch: this.tuning ? this.engine._tunerPitch() : 0
    });
  }
}
registerProcessor("snakebite", SnakebiteProcessor);
