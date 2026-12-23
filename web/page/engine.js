// The page's copy of the domain: catalogue, texts and presets.
import createModule from "./snakebite.js";

export const PRESET_ERRORS = ["None", "EmptyName", "NameTaken", "FactoryReadOnly", "NotFound", "CannotWrite", "CannotErase"];

export async function loadDomain() {
  const wasm = await (await fetch("snakebite.wasm")).arrayBuffer();
  const m = await createModule({ wasmBinary: wasm });
  const withStrings = (strings, call) => {
    const pointers = strings.map(s => m.stringToNewUTF8(s));
    try { return call(...pointers); } finally { pointers.forEach(p => m._free(p)); }
  };
  const read = pointer => m.UTF8ToString(pointer);
  return {
    wasm,
    catalogue: JSON.parse(read(m._catalogue())),
    text: (index, value) => read(m._parameterText(index, value)),
    presets: {
      names: () => JSON.parse(read(m._presetNames())),
      data: name => withStrings([name], p => JSON.parse(read(m._presetData(p)))),
      tapeName: name => withStrings([name], p => read(m._tapeName(p))),
      isFactory: name => withStrings([name], p => m._isFactoryPreset(p) !== 0),
      exists: name => withStrings([name], p => m._presetExists(p) !== 0),
      save: (name, impulse, values) => withStrings([name, impulse], (n, i) => {
        const v = m._malloc(values.length * 4);
        m.HEAPF32.set(values, v / 4);
        try { return PRESET_ERRORS[m._savePreset(n, i, v)]; } finally { m._free(v); }
      }),
      rename: (from, to) => withStrings([from, to], (a, b) => PRESET_ERRORS[m._renamePreset(a, b)]),
      remove: name => withStrings([name], p => PRESET_ERRORS[m._removePreset(p)]),
      assign: (slot, name) => withStrings([name], p => m._assignSlot(slot, p))
    }
  };
}
