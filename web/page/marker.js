// The marker lettering of the plugin, drawn from the same pen strokes: angular
// capitals, every letter shaken a little.
let glyphs = new Map();
export function useGlyphs(list) {
  glyphs = new Map(list.map(g => [g.c, {
    width: g.width,
    strokes: g.strokes.split(";").map(s => s.split(" ").map(p => p.split(",").map(Number)))
  }]));
}

const ACCENTS = { "\u0300": -1, "\u0301": 1, "\u0308": 2 };

function randomFrom(text, seed) {
  let state = seed * 7919 + 1;
  for (const c of text) state = (Math.imul(state, 31) + c.codePointAt(0)) | 0;
  return () => {
    state = (Math.imul(state, 1664525) + 1013904223) | 0;
    return (state >>> 0) / 2 ** 31 - 1;
  };
}

function softened(points) {
  const between = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
  const soft = [points[0]];
  for (let i = 1; i + 1 < points.length; ++i)
    soft.push(between(points[i - 1], points[i], 0.8), between(points[i], points[i + 1], 0.2));
  return [...soft, points.at(-1)];
}

function strokesOf(text, random) {
  const strokes = [];
  let x = 0;
  for (const typed of text.toUpperCase()) {
    if (typed === " ") { x += 2.3; continue; }
    const [plain, accent] = typed.normalize("NFD");
    const glyph = glyphs.get(plain) ?? glyphs.get("-");
    const lift = random() * 0.25, tall = 1.01 + random() * 0.06, lean = 0.065 + random() * 0.045;
    const place = (a, b) => [x + a * 0.9 + random() * 0.11 + lean * (6 - b), b * tall + lift + random() * 0.11];
    for (const line of glyph.strokes)
      strokes.push({ points: softened(line.map(([a, b]) => place(a, b))), press: 1.01 + random() * 0.09 });
    const middle = glyph.width / 2, mark = ACCENTS[accent];
    if (mark === 2)
      for (const d of [-0.8, 0.8]) strokes.push({ points: [place(middle + d, -1.7), place(middle + d + 0.1, -1.3)], press: 1 });
    else if (mark)
      strokes.push({ points: [place(middle + 0.7 * mark, -2.3), place(middle - 0.4 * mark, -1.1)], press: 1 });
    x += glyph.width * 0.9 + 1.17 + random() * 0.12;
  }
  return { strokes, width: Math.max(1, x - 1.17) };
}

// The outline a chisel tip with worn corners leaves along a stroke, thinning as the pen lifts.
function inkOf({ points, press }) {
  const lengths = points.slice(1).map((p, i) => Math.hypot(p[0] - points[i][0], p[1] - points[i][1]));
  const total = lengths.reduce((a, b) => a + b, 0);
  let run = 0, path = "";
  lengths.forEach((length, i) => {
    const [a, b] = [points[i], points[i + 1]], steps = Math.max(2, Math.floor(length / 0.16));
    for (let j = 0; j <= steps; ++j) {
      const t = (run + length * j / steps) / total, end = Math.max(0, (t - 0.66) / 0.34);
      const w = 1.02 * press * (1 - 0.4 * end ** 1.3) * (1 + 0.05 * Math.sin(t * 9 + press * 40));
      const at = [a[0] + (b[0] - a[0]) * j / steps, a[1] + (b[1] - a[1]) * j / steps];
      const e = [0.45 * w, -0.34 * w], f = [0.20 * w, 0.27 * w], c = 0.55;
      const corner = (p, q) => `${(at[0] + e[0] * p + f[0] * q).toFixed(2)} ${(at[1] + e[1] * p + f[1] * q).toFixed(2)}`;
      path += `M${corner(-1, -c)}L${corner(-c, -1)}L${corner(c, -1)}L${corner(1, -c)}L${corner(1, c)}L${corner(c, 1)}L${corner(-c, 1)}L${corner(-1, c)}Z`;
    }
    run += length;
  });
  return path;
}

// { path, transform, width }: centred on (0, 0), or starting there with align "left".
export function write(text, { maxWidth, cap, degrees = 0, seed = 3, align = "centre" }) {
  const { strokes, width } = strokesOf(text, randomFrom(text, seed));
  const unit = Math.min(cap / 6.6, maxWidth / (width + 1));
  const start = align === "left" ? 0 : -width / 2;
  return {
    path: strokes.map(inkOf).join(""),
    transform: `rotate(${degrees}) scale(${unit}) translate(${start} -3)`,
    width: width * unit
  };
}
