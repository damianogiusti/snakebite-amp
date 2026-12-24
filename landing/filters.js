// The tone network, solved node by node at one frequency. Same parts as LeadChannel.
export function toneStack({ bass, middle, treble }, hz) {
  const G = Array.from({ length: 7 }, () => Array.from({ length: 8 }, () => [0, 0])), w = 2 * Math.PI * hz;
  const add = (a, b, re, im) => {
    if (a >= 0) { G[a][a][0] += re; G[a][a][1] += im; }
    if (b >= 0) { G[b][b][0] += re; G[b][b][1] += im; }
    if (a >= 0 && b >= 0) for (const [p, q] of [[a, b], [b, a]]) { G[p][q][0] -= re; G[p][q][1] -= im; }
  };
  const R = (a, b, ohms) => add(a, b, 1 / Math.max(ohms, 1), 0), C = (a, b, farads) => add(a, b, 0, w * farads);
  R(0, -1, 1000); G[0][7][0] = 1 / 1000; // driven through 1k by the cathode follower
  R(0, 1, 33e3); C(0, 6, 470e-12); R(6, 2, 250e3 * (1 - treble / 10)); R(2, 3, 250e3 * treble / 10);
  C(1, 3, 22e-9); R(3, 4, 1e6 * (Math.exp(.4394 * bass) - 1) / 80); R(4, 5, 25e3 * (1 - middle / 10));
  R(5, -1, 25e3 * middle / 10); C(1, 5, 22e-9); R(2, -1, 1e6);
  const over = ([a, b], [c, d]) => [(a * c + b * d) / (c * c + d * d), (b * c - a * d) / (c * c + d * d)];
  for (let i = 0; i < 7; i++) {
    const pivot = G[i][i];
    G[i] = G[i].map(v => over(v, pivot));
    for (let r = 0; r < 7; r++) if (r !== i) {
      const [x, y] = G[r][i];
      G[r] = G[r].map(([a, b], k) => [a - x * G[i][k][0] + y * G[i][k][1], b - x * G[i][k][1] - y * G[i][k][0]]);
    }
  }
  return 20 * Math.log10(Math.hypot(...G[2][7]));
}
