// Italian for Italian browsers, English for everyone else, or the one chosen by hand. The head of
// index.html decides before anything is drawn and writes it on <html>.
export const italian = document.documentElement.lang === "it";
export const t = (it, en) => italian ? it : en;

export function switchLanguage() {
  try { localStorage.setItem("language", italian ? "en" : "it"); } catch { return; }
  location.reload();
}
// Numbers written in the texts of the drawings use a comma; English wants a point.
export const decimals = text => italian ? text : text.replace(/(\d),(\d)/g, "$1.$2");
export const number = (v, digits = 1) => decimals(v.toFixed(digits).replace("-", "−").replace(".", ","));
