// ---- own tunes: RTTTL text <-> data in the iron (format in addons.hpp) ----
const MAX_TUNES = 16, SEMITONE = { c: 0, d: 2, e: 4, f: 5, g: 7, a: 9, b: 11, h: 11 }, NOTE_NAMES = ["c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"], LENGTHS = [1, 2, 4, 8, 16, 32];
// One line of RTTTL -> { title, tempo, notes: [[MIDI or 0, length in 1/64]] }. Octave 4 starts at MIDI 60, a4 = 440 Hz
function parseRtttl(line) {
  const parts = line.split(":"), items = t => t.toLowerCase().split(",").map(x => x.replace(/\s/g, "")).filter(x => x), quote = t => T(`"${t}"`, `„${t}”`);
  if (parts.length !== 3) throw Error(T("three parts separated by colons are needed, e.g. Title:d=4,o=5,b=120:c,e,g", "potrzebne są trzy części rozdzielone dwukropkami, np. Nazwa:d=4,o=5,b=120:c,e,g"));
  const title = [...parts[0].trim().replace(/\s+/g, " ")].slice(0, 20).join("") || T("Tune", "Melodia"), set = { d: 4, o: 6, b: 63 };
  for (const s of items(parts[1])) {
    const m = /^([dobls])=(\w+)$/.exec(s);
    if (!m) throw Error(T("unknown setting ", "nie rozumiem ustawienia ") + quote(s));
    if (m[1] in set) set[m[1]] = +m[2];
  }
  if (!LENGTHS.includes(set.d) || !(set.o >= 3 && set.o <= 7) || !(set.b >= 20 && set.b <= 900)) throw Error(T("d has to be 1, 2, 4, 8, 16 or 32, o from 3 to 7, b from 20 to 900", "d ma być 1, 2, 4, 8, 16 albo 32, o od 3 do 7, b od 20 do 900"));
  const notes = items(parts[2]).map(s => {
    const m = /^(\d*)([a-hp])([#_]?)(\.?)(\d?)(\.?)$/.exec(s), length = m && m[1] ? +m[1] : set.d, octave = m && m[5] ? +m[5] : set.o;
    if (!m || !LENGTHS.includes(length) || octave < 3 || octave > 7) throw Error(T("unknown note ", "nie rozumiem nuty ") + quote(s));
    const tone = m[2] === "p" ? 0 : 12 * (octave + 1) + SEMITONE[m[2]] + (m[3] ? 1 : 0);
    if (tone > 107) throw Error(T("too high note ", "za wysoka nuta ") + quote(s));
    return [tone, 64 / length * (m[4] || m[6] ? 1.5 : 1)];
  });
  if (!notes.length) throw Error(T("there are no notes", "nie ma żadnej nuty"));
  return { title, tempo: set.b, notes };
}
function tuneBytes(text) { // one tune per line
  const tunes = [], encoder = new TextEncoder();
  text.split(/\r?\n/).forEach((line, i) => {
    if (!line.trim()) return;
    try { tunes.push(parseRtttl(line)); } catch (e) { throw Error(T("Line ", "Linia ") + (i + 1) + ": " + e.message + "."); }
  });
  if (tunes.length > MAX_TUNES) throw Error(T("There is room for ", "Zmieści się najwyżej ") + MAX_TUNES + T(" tunes.", " melodii."));
  const d = [tunes.length];
  for (const t of tunes) d.push(...encoder.encode(t.title), 0, t.tempo & 255, t.tempo >> 8, t.notes.length & 255, t.notes.length >> 8, ...t.notes.flat());
  if (d.length + 12 > TUNES_SIZE) throw Error(T("The tunes take ", "Melodie zajmują ") + (d.length + 12) + T(" bytes, there is room for ", " bajtów, a miejsca jest ") + TUNES_SIZE + T(". Remove or shorten one.", ". Usuń którąś albo ją skróć."));
  const o = new Uint8Array((12 + d.length + 3) & ~3), v = new DataView(o.buffer);
  o.set(d, 12);
  v.setUint32(0, 0x314C454D, true);
  v.setUint32(4, d.length, true);
  v.setUint32(8, crc32(d), true);
  return { bytes: o, count: tunes.length };
}
function tunesText(b) { // data of the iron -> RTTTL
  const lines = [], length = x => { const n = LENGTHS.find(n => x === 64 / n || x === 96 / n) || 32; return [n, x === 96 / n ? "." : ""]; };
  for (let i = 0, p = 13; i < b[12]; i++) {
    const end = b.indexOf(0, p), title = new TextDecoder().decode(b.slice(p, end)).replace(/:/g, " "), tempo = u16(b, end + 1), count = u16(b, end + 3), notes = [];
    p = end + 5;
    for (let j = 0; j < count; j++, p += 2) {
      const [n, dot] = length(b[p + 1]);
      notes.push(n + (b[p] ? NOTE_NAMES[b[p] % 12] + (Math.floor(b[p] / 12) - 1) : "p") + dot);
    }
    lines.push(title + ":d=4,o=5,b=" + tempo + ":" + notes.join(","));
  }
  return lines.join("\n");
}
async function tunesJob(f) {
  if (!port) return;
  busy = true;
  updateButtons();
  let says;
  try { says = await f(); } catch (e) { says = T("Nothing was changed. ", "Nic nie zmieniłem. ") + e.message; }
  $("tunesResult").textContent = says;
  busy = false;
  updateButtons();
}
$("tunesUpload").onclick = () => tunesJob(async () => {
  if (!(iron[8] & FEATURE.tunes)) throw Error(T("this firmware has no own tunes", "ten program lutownicy nie ma własnych melodii"));
  const t = tuneBytes($("tuneText").value);
  await sendBlock("M", t.bytes);
  return t.count ? T("Done, tunes in the iron: ", "Gotowe, melodii w lutownicy: ") + t.count + " (" + t.bytes.length + T(" of ", " z ") + TUNES_SIZE + T(" bytes). They are at the end of the Tunes list.", " bajtów). Są na końcu listy Melodie.") : T("Your own tunes are removed from the iron.", "Usunąłem własne melodie z lutownicy.");
});
$("tunesRead").onclick = () => tunesJob(async () => {
  const b = iron[8] & FEATURE.tunes ? validTunes((await command("R", TUNES_ADDRESS, TUNES_SIZE)).data) : null;
  if (!b || !b[12]) return T("There are no own tunes in the iron.", "W lutownicy nie ma własnych melodii.");
  $("tuneText").value = tunesText(b);
  return T("Tunes read from the iron: ", "Odczytałem melodie z lutownicy: ") + b[12] + ".";
});
onButtons.push(ready => { $("tunesUpload").disabled = $("tunesRead").disabled = !ready; });
