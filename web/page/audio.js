// Where the guitar comes from and where the amp goes: the browser's audio graph.
const RIFF = "riff.wav";

export class AudioRig {
  constructor(wasm, values) {
    this.wasm = wasm;
    this.values = values;
    this.onReport = () => {};
    this.kind = null; // "riff", "file" or "guitar" while something plays
    this.context = new AudioContext({ latencyHint: "interactive" }); // silent until resumed by a click
    this.opening = this.build();
    this.opening.catch(() => {}); // reported by open(), when somebody wants to play
  }

  async open() {
    const resumed = this.context.resume(); // first, while the click still counts
    await this.opening;
    await resumed;
  }

  async build() {
    const [memory] = await Promise.all([this.prepareEngine(), this.context.audioWorklet.addModule("worklet.js")]);
    this.node = new AudioWorkletNode(this.context, "snakebite", {
      numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2], channelCount: 1, channelCountMode: "explicit",
      processorOptions: { wasm: this.wasm, memory }
    });
    await new Promise((resolve, reject) => {
      this.node.onprocessorerror = () => reject(new Error("The audio engine stopped"));
      this.node.port.onmessage = ({ data }) => {
        if (data.type === "ready") { this.latency = data.latency; resolve(); }
        else if (data.type === "error") reject(new Error(data.message));
        else this.onReport(data);
      };
    });
    this.node.connect(this.context.destination);
    this.send({ type: "values", values: this.values });
    this.pending?.forEach(message => this.node.port.postMessage(message));
  }

  prepareEngine() {
    return new Promise((resolve, reject) => {
      const worker = new Worker("prepare.js", { type: "module" });
      worker.onmessage = ({ data }) => { worker.terminate(); resolve(data); };
      worker.onerror = event => { worker.terminate(); reject(new Error(event.message)); };
      worker.postMessage({ wasm: this.wasm, values: this.values, sampleRate: this.context.sampleRate });
    });
  }

  send(message) {
    if (this.node) this.node.port.postMessage(message);
    else if (message.type !== "values") (this.pending ??= []).push(message);
  }

  setValues(values) {
    this.values = values;
    this.send({ type: "values", values });
  }

  // The recording served next to the page, if there is one (see SNAKEBITE_RIFF in CMakeLists.txt).
  static async hasRiff() { return (await fetch(RIFF, { method: "HEAD" })).ok; }

  async playRiff() {
    await this.open();
    this.riff ??= await this.context.decodeAudioData(await (await fetch(RIFF)).arrayBuffer());
    this.loop(this.riff, "riff");
  }

  async playFile(file) {
    await this.open();
    this.loop(await this.context.decodeAudioData(await file.arrayBuffer()), "file");
  }

  async playGuitar() {
    // The browser's voice processing would ruin a guitar.
    const stream = await navigator.mediaDevices.getUserMedia({
      audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false }
    });
    await this.open();
    this.stop();
    this.stream = stream;
    this.source = this.context.createMediaStreamSource(stream);
    this.source.connect(this.node);
    this.kind = "guitar";
  }

  loop(buffer, kind) {
    this.stop();
    this.source = new AudioBufferSourceNode(this.context, { buffer, loop: true });
    this.source.connect(this.node);
    this.source.start();
    this.kind = kind;
  }

  stop() {
    this.source?.disconnect();
    this.source?.stop?.();
    this.stream?.getTracks().forEach(track => track.stop());
    this.source = this.stream = this.kind = null;
  }

  async loadImpulse(file) {
    const decoder = new OfflineAudioContext(1, 1, 48000);
    const audio = await decoder.decodeAudioData(await file.arrayBuffer());
    const samples = audio.getChannelData(0).slice(0, audio.sampleRate * 2);
    if (!samples.some(x => Math.abs(x) > 1e-6)) throw new Error("silent");
    this.send({ type: "impulse", samples, rate: audio.sampleRate });
  }
}
