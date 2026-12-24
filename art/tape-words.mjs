// The words on the tape of the landing page, as outlines in the plugin's marker hand.
import { readFileSync } from "fs";
import { useGlyphs, write } from "./marker.mjs";

const table = readFileSync(process.argv[2], "utf8");
useGlyphs([...table.matchAll(/\{'(\\?.)', ([\d.]+)f, "([^"]*)"\}/g)].map(([, c, width, strokes]) => ({ c: c.at(-1), width: Number(width), strokes })));
const words = { play: ["PROVALO ORA", 5], "play-en": ["TRY IT NOW", 5] };
console.log(JSON.stringify(Object.fromEntries(Object.entries(words).map(([id, [text, seed]]) => [id, write(text, { maxWidth: 172, cap: 18.5, seed })]))));
