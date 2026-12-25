// ---- backup of settings, tips, counters, tunes and timetable ----
// File: { type, version: 2, crc, data: { date, firmware, layout, settings: { name: value }, tips, timetable, counters, tunes: hex or null } }; crc = CRC32 of JSON.stringify(data)
// Version 1 is the same with Polish names, see OLD_NAMES. SETTINGS holds the names of the IronOS settings in their order. New ones are only added at the end,
// so a shorter list from older firmware is fine as well.
const TYPE = "S99 IronOS backup", OLD_TYPE = "S99 IronOS kopia";
const OLD_NAMES = { date: "data", firmware: "program", layout: "uklad", settings: "ustawienia", tips: "groty", timetable: "plan", counters: "liczniki", tunes: "melodie" };
const NOT_COPIED = ["CalibrateCJC"]; // a job for the next start, not a setting
const layoutOf = n => hex(crcText(SETTINGS.slice(0, n).join()));
const toHex = b => (b ? [...b].map(x => hex(x, 2)).join("") : null);
const damaged = () => Error(T("The backup file is damaged.", "Plik kopii jest uszkodzony."));
function fromHex(t) {
  if (typeof t !== "string" || !/^([0-9A-F]{2})*$/i.test(t)) throw damaged();
  return Uint8Array.from(t.match(/../g) || [], x => parseInt(x, 16));
}
let backup = null;
const backupSays = t => $("backupResult").textContent = t;
const list = (names, k) => names.filter(([key]) => k[key]).map(([, name]) => name).join(", ");
const PARTS = [["settings", T("settings", "ustawienia")], ["tips", T("tips", "groty")], ["counters", T("counters", "liczniki")], ["tunes", T("tunes", "melodie")], ["timetable", T("timetable", "plan lekcji")]];

async function currentSettings() { // from the flash of the iron, in the order of SETTINGS
  const b = (await command("R", 0x0801F800, 256)).data, n = iron[8] >> 8 || 59; // the length in the header can be 65535; versions without this information had 59 settings
  if (u16(b, 0) !== 0x55AA || n > SETTINGS.length) throw Error(T("The layout of the settings of this firmware is unknown. Use the page that came with its .hex file.", "Nie znam układu ustawień tej wersji programu. Użyj strony, która była razem z jej plikiem .hex."));
  return [...Array(n)].map((_, i) => u16(b, 4 + 2 * i));
}
async function saveBackup() {
  if (!port) return;
  busy = true;
  updateButtons();
  try {
    const values = await currentSettings(), settings = {}, get = async (feature, address, n, valid) => (feature ? toHex(valid((await command("R", address, n)).data)) : null);
    values.forEach((v, i) => { if (!NOT_COPIED.includes(SETTINGS[i])) settings[SETTINGS[i]] = v; });
    const data = {
      date: today(), firmware: iron[2], layout: layoutOf(values.length), settings,
      tips: await get(iron[8] & FEATURE.tips, TIPS_ADDRESS, TIPS_SIZE, validTips),
      timetable: await get(true, TIMETABLE_ADDRESS, TIMETABLE_SIZE, validTimetable),
      counters: await get(iron[8] & FEATURE.counters, COUNTERS_ADDRESS, 2048, validCounters),
      tunes: await get(iron[8] & FEATURE.tunes, TUNES_ADDRESS, TUNES_SIZE, validTunes),
    };
    const file = T("S99_backup_", "S99_kopia_") + data.date + ".json";
    download(file, JSON.stringify({ type: TYPE, version: 2, crc: hex(crcText(JSON.stringify(data))), data }, null, 1), "application/json");
    backupSays(T("Saved ", "Zapisano ") + file + ": " + list(PARTS, data) + T(". Keep this file safe before you update the firmware.", ". Schowaj ten plik przed wgraniem nowego programu."));
  } catch (e) { backupSays(T("Failed: ", "Nie udało się: ") + e.message); }
  busy = false;
  updateButtons();
}
function readBackup(text) { // checks the file, sends nothing
  const foreign = () => Error(T("This is not an S99 backup file.", "To nie jest plik kopii S99."));
  let k;
  try { k = JSON.parse(text); } catch (e) { throw foreign(); }
  const old = k && k.type === undefined && k.typ === OLD_TYPE, version = k && (old ? k.wersja : k.version);
  let d = k && (old ? k.dane : k.data);
  if (!k || !(old || k.type === TYPE) || !d) throw foreign();
  if (version !== (old ? 1 : 2)) throw Error(T("This backup file has a newer format than this page.", "Ten plik kopii jest w nowszym formacie niż ta strona."));
  if (k.crc !== hex(crcText(JSON.stringify(d)))) throw Error(T("The backup file is damaged or changed, so it will not be used.", "Plik kopii jest uszkodzony albo zmieniony, więc go nie wgram."));
  if (old) d = Object.fromEntries(Object.entries(OLD_NAMES).map(([name, oldName]) => [name, d[oldName]]));
  const s = d.settings;
  if (!s || typeof s !== "object" || !Object.values(s).every(v => Number.isInteger(v) && v >= 0 && v < 65536)) throw damaged();
  const part = (name, valid) => {
    if (!d[name]) return null;
    const b = valid(fromHex(d[name]));
    if (!b) throw damaged();
    return b;
  };
  return {
    date: String(d.date), firmware: String(d.firmware), settings: s,
    tips: part("tips", validTips), timetable: part("timetable", validTimetable), counters: part("counters", validCounters), tunes: part("tunes", validTunes),
    other: d.layout !== layoutOf(SETTINGS.length),
    known: SETTINGS.filter(n => n in s), unknown: Object.keys(s).filter(n => !SETTINGS.includes(n)), missing: SETTINGS.filter(n => !(n in s) && !NOT_COPIED.includes(n)),
  };
}
function describeBackup(k) {
  return T("Backup of ", "Kopia z ") + k.date + T(", firmware ", ", program ") + k.firmware + ": " + list(PARTS, k) + ". " + (!k.other ? T("It fits this firmware.", "Pasuje do tego programu.")
    : T("Another version of the firmware made it. By name, ", "Zrobiła ją inna wersja programu. Po nazwie przeniosę ") + k.known.length + T(" settings will be restored", " ustawień")
      + (k.unknown.length ? ", " + k.unknown.length + T(" skipped", " pominę") : "") + (k.missing.length ? T(", not changed: ", ", bez zmian zostaną: ") + k.missing.join(", ") : "")
      + T(". If you agree, press Restore anyway.", ". Jeśli się zgadzasz, kliknij Przywróć mimo to."));
}
function backupBlock(k, current) { // format as in backup.cpp
  const n = SETTINGS.length, padded = n + n % 2, o = new Uint8Array(12 + 2 * padded + (k.tips ? TIPS_SIZE : 0)), v = new DataView(o.buffer);
  v.setUint32(0, 0x31504F4B, true);
  v.setUint16(8, 0x55AA, true);
  v.setUint16(10, n, true);
  SETTINGS.forEach((name, i) => v.setUint16(12 + 2 * i, name in k.settings && !NOT_COPIED.includes(name) ? k.settings[name] : current[i], true));
  if (k.tips) o.set(k.tips, 12 + 2 * padded);
  v.setUint32(4, crc32(o.slice(8)), true);
  return o;
}
async function restoreBackup() {
  if (!backup || !port) return;
  busy = true;
  updateButtons();
  const k = { ...backup }, done = {};
  try {
    if (!(iron[8] & FEATURE.backup) || iron[8] >> 8 !== SETTINGS.length || !matches) throw Error(T("this page does not fit the firmware in the iron. Use the page that came with its .hex file", "ta strona nie pasuje do programu w lutownicy. Użyj strony, która była razem z jego plikiem .hex"));
    if (!(iron[8] & FEATURE.tips)) k.tips = null;
    backupSays(T("Uploading...", "Wgrywam..."));
    await sendBlock("S", backupBlock(k, await currentSettings()));
    done.settings = true;
    done.tips = k.tips;
    for (const [name, code, supported] of [["counters", "L", iron[8] & FEATURE.counters], ["tunes", "M", iron[8] & FEATURE.tunes], ["timetable", "P", HAS_TIMETABLE]]) if (k[name] && supported) {
      await sendBlock(code, k[name]);
      done[name] = true;
    }
    backupSays(T("Done, now in the iron: ", "Gotowe, w lutownicy są: ") + list(PARTS, done) + T(". Hold both buttons to leave USB. After the restart check the tip resistance on the home screen.", ". Przytrzymaj oba klawisze, żeby wyjść z USB. Po restarcie sprawdź na ekranie głównym opór grota."));
  } catch (e) { backupSays((done.settings ? T("Restored: ", "Przywrócone: ") + list(PARTS, done) + T(". Then it failed: ", ". Dalej się nie udało: ") : T("Nothing was changed: ", "Nic nie zmieniłem: ")) + e.message + "."); }
  busy = false;
  updateButtons();
}
$("backupSave").onclick = saveBackup;
$("backupChoose").onclick = () => $("backupFile").click();
$("backupRestore").onclick = restoreBackup;
$("backupFile").onchange = async () => {
  const f = $("backupFile").files[0];
  if (!f) return;
  backup = null;
  try { const text = await f.text(); backup = readBackup(text); backupSays(describeBackup(backup)); } catch (e) { backupSays(e.message); }
  $("backupFile").value = "";
  $("backupRestore").textContent = backup && backup.other ? T("Restore anyway", "Przywróć mimo to") : T("3. Restore", "3. Przywróć");
  updateButtons();
};
onButtons.push(ready => { $("backupSave").disabled = !ready; $("backupRestore").disabled = !ready || !backup; });
