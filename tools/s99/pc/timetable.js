// ---- timetable: CSV -> text for the iron (format in addons.hpp) ----
const DAYS = PL ? ["Poniedziałek", "Wtorek", "Środa", "Czwartek", "Piątek", "Sobota", "Niedziela"] : ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"];
const LINE = 21, SPECIAL = "ąćęłńóśźżĄĆĘŁŃÓŚŹŻΩµ°±×"; // characters of the font besides ASCII
const EXAMPLE = PL
  ? "Godzina;Poniedziałek;Wtorek;Środa;Czwartek;Piątek\r\n8:00;Matematyka;Język polski;WF;Przyroda;Język angielski\r\n8:55;Język polski;Matematyka;Matematyka;Język polski;Matematyka\r\n9:50;Język angielski;WF;Język polski;Matematyka;Język polski\r\n10:45;Przyroda;Muzyka;Historia;WF;Plastyka\r\n11:45;WF;Informatyka;Język angielski;Technika;Godz. wych.\r\n"
  : "Time;Monday;Tuesday;Wednesday;Thursday;Friday\r\n8:00;Maths;English;PE;Science;History\r\n8:55;English;Maths;Maths;English;Maths\r\n9:50;Science;PE;English;Maths;English\r\n10:45;History;Music;Geography;PE;Art\r\n11:45;PE;Computing;Science;Technology;Reading\r\n";
let timetable = null;

function decode(b) { // Excel saves UTF-8 with a BOM, UTF-16 or Windows-1250
  if (b[0] === 0x50 && b[1] === 0x4B) throw Error(T("This is an Excel file (xlsx). In Excel choose File, Save as, type CSV, and load the new file.", "To jest plik Excela (xlsx). W Excelu wybierz Plik, Zapisz jako, typ CSV, i wczytaj ten nowy plik."));
  if (b[0] === 0xFF && b[1] === 0xFE) return new TextDecoder("utf-16le").decode(b);
  if (b[0] === 0xFE && b[1] === 0xFF) return new TextDecoder("utf-16be").decode(b);
  try { return new TextDecoder("utf-8", { fatal: true }).decode(b); } catch (e) { return new TextDecoder("windows-1250").decode(b); }
}
function csvRows(t) { // quotes, doubled quotes, line breaks inside a cell
  t = t.replace(/^\uFEFF/, "");
  let separator = "";
  const first = /^sep=(.)\r?\n/i.exec(t);
  if (first) { separator = first[1]; t = t.slice(first[0].length); }
  if (!separator) {
    const start = t.replace(/"[^"]*"/g, "").split(/\r?\n/).filter(x => x.trim()).slice(0, 5).join("\n");
    let most = 0;
    separator = ";";
    for (const c of [";", "\t", ","]) { const n = start.split(c).length; if (n > most) { most = n; separator = c; } }
  }
  const rows = [];
  let row = [], cell = "", quoted = false;
  for (let i = 0; i <= t.length; i++) {
    const c = t[i];
    if (quoted) {
      if (c === undefined) { quoted = false; i--; }
      else if (c !== '"') cell += c;
      else if (t[i + 1] === '"') { cell += '"'; i++; }
      else quoted = false;
    } else if (c === '"' && !cell.trim()) { cell = ""; quoted = true; }
    else if (c === separator || c === "\n" || c === undefined) {
      row.push(cell.replace(/\s+/g, " ").trim());
      cell = "";
      if (c !== separator) { if (row.some(x => x)) rows.push(row); row = []; }
    } else cell += c;
  }
  return rows;
}
const plain = t => t.toLowerCase().replace(/ł/g, "l").normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/[^a-z]/g, "");
function dayNumber(t) { // Polish and English names, whatever the language of the page
  const s = plain(t);
  return s ? [/^(pn|pon|poniedz.*|mo|mon|monday)$/, /^(wt|wto|wtorek|tu|tue|tues|tuesday)$/, /^(sr|sro|sroda|we|wed|wednesday)$/, /^(cz|czw|czwartek|th|thu|thur|thurs|thursday)$/, /^(pt|pia|piatek|fr|fri|friday)$/, /^(so|sob|sobota|sa|sat|saturday)$/, /^(nd|nie|niedz|niedziela|su|sun|sunday)$/].findIndex(r => r.test(s)) : -1;
}
const hourIn = t => { const m = /(?:^|\D)([01]?\d|2[0-3])[:.]([0-5]\d)(?!\d)/.exec(t); return m ? +m[1] + ":" + m[2] : ""; };
function printable(t) {
  let o = "";
  for (const c of t.replace(/[\u2013\u2014]/g, "-").replace(/[\u201c-\u201f]/g, '"').replace(/[\u2018\u2019]/g, "'")) {
    const ascii = x => x.length === 1 && x >= " " && x <= "~", d = c.normalize("NFD").replace(/[\u0300-\u036f]/g, "");
    o += ascii(c) || SPECIAL.includes(c) ? c : ascii(d) ? d : "?";
  }
  return o;
}
function parseTimetable(text) { // -> { days: [[lessons] x 7], shortened: number }
  const rows = csvRows(text), days = DAYS.map(() => []);
  const header = rows.findIndex(r => new Set(r.map(dayNumber).filter(d => d >= 0)).size > 1);
  if (header >= 0) { // a table: the days are in the first row
    const columns = rows[header].map(dayNumber), firstDay = columns.findIndex(d => d >= 0), below = rows.slice(header + 1);
    let hours = -1, numbers = -1;
    for (let i = 0; i < firstDay; i++) {
      if (hours < 0 && below.some(r => hourIn(r[i] || ""))) hours = i;
      else if (numbers < 0 && below.some(r => /^\d+\.?$/.test(r[i] || ""))) numbers = i;
    }
    for (const r of below) {
      const h = hours >= 0 ? hourIn(r[hours] || "") : "", nr = numbers >= 0 ? parseInt(r[numbers]) : NaN, prefix = h || (isNaN(nr) ? "" : nr + ".");
      columns.forEach((d, i) => { if (d >= 0 && r[i] && !/^[-–—]+$/.test(r[i])) days[d].push((prefix ? prefix + " " : "") + r[i]); });
    }
  } else for (const r of rows) { // a list: day; time; subject
    const i = r.findIndex(x => dayNumber(x) >= 0);
    if (i < 0) continue;
    const rest = r.slice(i + 1), h = rest.findIndex(x => hourIn(x)), subject = rest.filter((x, j) => j !== h && x).join(" ");
    if (subject) days[dayNumber(r[i])].push((h >= 0 ? hourIn(rest[h]) + " " : "") + subject);
  }
  if (!days.some(d => d.length)) throw Error(T("No timetable found. The first row needs the days of the week and the first column the hours. Download the example and change it.", "Nie widzę planu. W pierwszym wierszu mają być dni tygodnia, a w pierwszej kolumnie godziny. Pobierz wzór i popraw go."));
  let shortened = 0;
  for (const d of days) d.forEach((lesson, i) => {
    d[i] = printable(lesson);
    if (d[i].length > LINE) { d[i] = d[i].slice(0, LINE).trim(); shortened++; }
  });
  return { days, shortened };
}
function timetableBytes(days) { // header PLAN, length, CRC32, then UTF-8 text ending with a zero
  const n = Math.max(5, days.reduce((m, d, i) => (d.length ? i + 1 : m), 0));
  const b = new TextEncoder().encode(days.slice(0, n).map((d, i) => DAYS[i] + "\n" + (d.length ? d.join("\n") : T("free", "wolne"))).join("\f") + "\0");
  if (b.length + 12 >= TIMETABLE_SIZE) throw Error(T("The timetable is too long by ", "Plan jest za długi o ") + (b.length + 13 - TIMETABLE_SIZE) + T(" bytes. Shorten the names.", " bajtów. Skróć nazwy przedmiotów."));
  const o = new Uint8Array((12 + b.length + 3) & ~3), v = new DataView(o.buffer);
  v.setUint32(0, 0x4E414C50, true);
  v.setUint32(4, b.length, true);
  v.setUint32(8, crc32(b), true);
  o.set(b, 12);
  return o;
}
function showTimetable(days) {
  const t = $("timetable"), used = days.map((d, i) => i).filter(i => i < 5 || days[i].length);
  t.textContent = "";
  const head = t.insertRow();
  for (const i of used) { const c = document.createElement("th"); c.textContent = DAYS[i]; head.append(c); }
  for (let j = 0; j < Math.max(...days.map(d => d.length)); j++) { const r = t.insertRow(); for (const i of used) r.insertCell().textContent = days[i][j] || ""; }
}
async function loadCsv(file) {
  const result = $("timetableResult");
  timetable = null;
  try {
    const p = parseTimetable(decode(new Uint8Array(await file.arrayBuffer())));
    showTimetable(p.days);
    timetable = timetableBytes(p.days);
    result.textContent = (p.shortened ? T("Long names were cut to 21 characters (", "Długie nazwy skróciłem do 21 znaków (") + p.shortened + "). " : "")
      + (port ? T("Check the table and upload it to the iron.", "Sprawdź tabelę i kliknij Wgraj do lutownicy.") : T("Check the table. Then connect the iron and upload it.", "Sprawdź tabelę. Potem połącz lutownicę i kliknij Wgraj."));
  } catch (e) { $("timetable").textContent = ""; result.textContent = e.message; }
  updateButtons();
}
async function uploadTimetable() {
  if (!timetable || !port) return;
  busy = true;
  updateButtons();
  try {
    await sendBlock("P", timetable);
    $("timetableResult").textContent = T("Done, the timetable is in the iron. Hold both buttons to leave USB, then open Timetable in the menu.", "Gotowe! Plan jest w lutownicy. Przytrzymaj oba klawisze, żeby wyjść z USB, potem Dodatki, Plan lekcji.");
  } catch (e) { $("timetableResult").textContent = T("Failed: ", "Nie udało się: ") + e.message; }
  busy = false;
  updateButtons();
}
async function sendTime() {
  if (!port) return;
  const result = $("timeResult"), failed = T("Setting the time failed", "Nie udało się ustawić godziny");
  try {
    await command("T", Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60, 0);
    let state;
    for (let k = 0; k < 15 && !state; k++) { await sleep(100); state = (await ironInfo())[7]; }
    const time = new Date().toLocaleTimeString("pl-PL", { hour: "2-digit", minute: "2-digit" });
    result.textContent = state & 2 ? T(`The time is set to ${time}. The iron has stored it in the clock with a battery.`, `Ustawiłem godzinę ${time}. Lutownica zapisała ją w zegarze z bateryjką.`)
      : state & 4 ? T("The time is set, but the DS3231 clock did not store it. Check the connections.", "Ustawiłem godzinę, ale zegar DS3231 jej nie zapisał. Sprawdź połączenia.")
      : state ? T(`The time is set to ${time}. The iron keeps it until the power is unplugged.`, `Ustawiłem godzinę ${time}. Lutownica pamięta ją do odłączenia zasilania.`) : failed + ".";
  } catch (e) { result.textContent = failed + ": " + e.message; }
}
$("timetableFile").onchange = () => { const f = $("timetableFile").files[0]; if (f) loadCsv(f); $("timetableFile").value = ""; };
$("timetableChoose").onclick = () => $("timetableFile").click();
$("timetableUpload").onclick = uploadTimetable;
$("timeSet").onclick = sendTime;
$("timetableExample").onclick = () => download(T("timetable_example.csv", "plan_lekcji_wzor.csv"), "\uFEFF" + EXAMPLE, "text/csv");
onButtons.push(ready => { $("timetableUpload").disabled = !ready || !timetable; $("timeSet").disabled = !ready; });
onConnect.push(sendTime);
