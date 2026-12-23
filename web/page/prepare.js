// Solving the tubes takes about a second, too long for an audio thread: macOS
// demotes one that works that long without a pause. This worker prepares the
// engine and hands over its memory, which the worklet loads into its own copy.
import createModule from "./snakebite.js";

onmessage = async ({ data: { wasm, values, sampleRate } }) => {
  const engine = await createModule({ wasmBinary: wasm });
  engine.HEAPF32.set(values, engine._parameterValues() / 4);
  engine._prepareAudio(sampleRate);
  let used = engine.HEAPU8.length;
  while (used > 0 && engine.HEAPU8[used - 1] === 0) --used;
  const memory = engine.HEAPU8.slice(0, used);
  postMessage(memory, [memory.buffer]);
};
