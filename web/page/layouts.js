// Where the controls go on each set of pictures, in the units they were rendered
// in (see Sheet in art/render.cpp): wide for the plugin's window and large
// screens, tall for a phone held upright.
const row = (count, x, step, y) => Array.from({ length: count }, (_, i) => ({ x: x + step * i, y }));

export const WIDE = {
  name: "wide", width: 1120, height: 724,
  pictures: { amp: ["images/amp.jpg", 724], pedals: ["images/pedals.jpg", 724], board: ["images/board.jpg", 724] },
  lead: row(11, 130, 84, 322),
  side: row(5, 125, 82, 530),
  prints: [["CABINET", 610, 536, 15.8], ["SET", 166, 657, 12], ["IMPULSE", 787, 538, 15.8], ["EFFECTS", 884, 538, 15.8],
    ["TUNER", 946, 538, 15.8], ["BOARD", 1008, 538, 15.8], ["ON", 946, 556, 12], ["OFF", 946, 643, 12]],
  preset: { x: 962, y: 282 }, impulse: { x: 787, y: 600 }, cabinet: { x: 530, y: 526 },
  inputLamp: { x: 161, y: 538 }, outputLamp: { x: 489, y: 538 }, set: { x: 166, y: 643 },
  toPedals: { x: 884, y: 596 }, toBoard: { x: 1008, y: 596 }, tunerSwitch: { x: 946, y: 600 },
  tuner: { x: 88, y: 128, w: 794, h: 166, middle: 391, width: 386, referenceX: 708 },
  pedals: Array.from({ length: 5 }, (_, i) => ({ x: 176 + 192 * i, y: 196 })),
  slots: Array.from({ length: 10 }, (_, i) => ({ x: 176 + 192 * (i % 5), y: i < 5 ? 340 : 586 })),
  about: { x: 560, y: 698 },
  slotTape: 104, back: { x: 985, y: 126, labelX: 936, labelY: 134 }
};

export const TALL = {
  name: "tall", width: 480, height: 1180,
  pictures: { amp: ["images/tall-amp.jpg", 1180], pedals: ["images/tall-pedals.jpg", 1592], board: ["images/tall-board.jpg", 904] },
  lead: [...row(4, 96, 96, 264), ...row(4, 96, 96, 388), ...row(3, 144, 96, 512)],
  side: row(5, 84, 78, 730),
  prints: [["CABINET", 150, 890, 15.8], ["SET", 125, 857, 12], ["IMPULSE", 350, 890, 15.8], ["EFFECTS", 110, 1026, 15.8],
    ["TUNER", 240, 1026, 15.8], ["BOARD", 370, 1026, 15.8], ["ON", 240, 1043, 12], ["OFF", 240, 1129, 12]],
  preset: { x: 340, y: 224 }, impulse: { x: 350, y: 946 }, cabinet: { x: 70, y: 880 },
  inputLamp: { x: 120, y: 738 }, outputLamp: { x: 432, y: 738 }, set: { x: 125, y: 843 },
  toPedals: { x: 110, y: 1080 }, toBoard: { x: 370, y: 1080 }, tunerSwitch: { x: 240, y: 1086 },
  tuner: { x: 40, y: 116, w: 400, h: 128, middle: 200, width: 190, referenceX: 346 },
  pedals: [[144, 156], [336, 156], [144, 620], [336, 620], [240, 1084]].map(([x, y]) => ({ x, y })),
  slots: Array.from({ length: 10 }, (_, i) => ({ x: 144 + 192 * (i % 2), y: 252 + 140 * Math.floor(i / 2) })),
  about: { x: 240, y: 1165 },
  slotTape: 84, back: { x: 392, y: 94, labelX: 343, labelY: 102 }
};

export const isPhone = (width, height) => Math.min(width, height) < 500;
export const layoutFor = (width, height) => isPhone(width, height) && width < height ? TALL : WIDE;
