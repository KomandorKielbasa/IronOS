// ---- language: #en or #pl in the address wins over the language of the firmware ----
const PL = (/^#(en|pl)$/.exec(location.hash) || [, DEFAULT_LANGUAGE])[1] === "pl";
const T = (en, pl) => (PL ? pl : en);
const $ = id => document.getElementById(id);
if (PL) {
  document.documentElement.lang = "pl";
  for (const e of document.querySelectorAll("[data-pl]")) e.textContent = e.dataset.pl;
  $("filter").placeholder = "Szukaj, np. temp";
  $("filter").ariaLabel = "Szukaj zmiennej";
  $("back").ariaLabel = "Poprzednia strona";
  $("forward").ariaLabel = "Następna strona";
  document.title = document.querySelector("h1").textContent;
}
$("language").value = PL ? "pl" : "en";
$("language").onchange = () => { location.hash = $("language").value; location.reload(); };

// ---- helpers ----
const hex = (v, n = 8) => (v >>> 0).toString(16).toUpperCase().padStart(n, "0");
const parseHex = t => (/^(0x)?[0-9a-f]{1,8}$/i.test(t.trim()) ? parseInt(t.trim().replace(/^0x/i, ""), 16) : NaN);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const u16 = (b, a) => b[a] | b[a + 1] << 8, u32 = (b, a) => (u16(b, a) | u16(b, a + 2) << 16) >>> 0;
const CRC = new Uint32Array(256).map((_, i) => { for (let k = 0; k < 8; k++) i = i & 1 ? i >>> 1 ^ 0xEDB88320 : i >>> 1; return i; });
const crc32 = b => { let c = -1; for (const x of b) c = CRC[(c ^ x) & 255] ^ c >>> 8; return (c ^ -1) >>> 0; };
const crcText = t => crc32(new TextEncoder().encode(t));
const today = () => { const d = new Date(); return d.getFullYear() + String(d.getMonth() + 1).padStart(2, "0") + String(d.getDate()).padStart(2, "0"); };
function download(name, content, type = "") {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([content], { type }));
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

// ---- connection, the protocol is described in addons/usb.cpp ----
const KEY = 0x5A415053, FEATURE = { backup: 1, tips: 2, counters: 4, tunes: 8 };
let port = null, reader = null, writer = null, received = new Uint8Array(0), wake = null, serial = 0, queue = Promise.resolve();
let iron = null;     // the 9 words of command I while connected
let matches = false; // this page was built together with the firmware in the iron
let busy = false;    // a dump or an upload is running

function status(text, error) { $("status").textContent = text; $("status").className = error ? "error" : ""; }
async function receive(p) {
  try {
    while (p === port) {
      const { value, done } = await reader.read();
      if (done) break;
      const n = new Uint8Array(received.length + value.length);
      n.set(received);
      n.set(value, received.length);
      received = n;
      if (wake) wake();
    }
  } catch (e) {}
  if (p === port) disconnect(T("Connection lost. Check the cable and the USB screen of the iron.", "Połączenie przerwane. Sprawdź kabel i ekran USB w lutownicy."), true);
}
function moreData(ms) {
  return new Promise(r => {
    const t = setTimeout(() => { wake = null; r(false); }, ms);
    wake = () => { clearTimeout(t); wake = null; r(true); };
  });
}
function command(code, address, length, extra) {
  const p = queue.then(() => exchange(code, address, length, extra));
  queue = p.catch(() => {});
  return p;
}
async function exchange(code, address, length, extra = new Uint8Array(0)) {
  const lost = T("Not connected", "Brak połączenia");
  if (!port) throw Error(lost);
  for (let attempt = 0; attempt < 3; attempt++) {
    serial = serial % 255 + 1;
    received = new Uint8Array(0);
    const q = new Uint8Array(12 + extra.length), d = new DataView(q.buffer);
    q[0] = 0xA5; q[1] = code.charCodeAt(0); q[2] = serial;
    d.setUint32(4, address, true);
    d.setUint32(8, length, true);
    q.set(extra, 12);
    await writer.write(q);
    const deadline = performance.now() + 1500;
    while (performance.now() < deadline) {
      let i = 0;
      while (i + 3 <= received.length && !(received[i] === 0x5A && received[i + 1] === q[1] && received[i + 2] === serial)) i++;
      if (received.length - i >= 12) {
        const l = u32(received, i + 8);
        if (l > 0x20000) break;
        if (received.length - i >= 20 + l) {
          const data = received.slice(i + 12, i + 12 + l);
          if (u32(received, i + 12 + l) !== crc32(data)) break;
          if (received[i + 3]) throw Error(T("The iron refused (code ", "Lutownica odmówiła (kod ") + received[i + 3] + ")");
          return { data, bad: u32(received, i + 16 + l) };
        }
      }
      if (!await moreData(Math.max(1, deadline - performance.now()))) break;
    }
    if (!port) throw Error(lost);
  }
  throw Error(T("The iron does not answer", "Lutownica nie odpowiada"));
}
async function read(address, n) { // any address and length
  const from = address - address % 4, end = address + n + 3 - (address + n + 3) % 4, r = await command("R", from, end - from);
  return { data: r.data.slice(address - from, address - from + n), bad: r.bad };
}
async function ironInfo() { // older versions send 8 words
  const b = (await command("I", 0, 0)).data;
  return [...Array(9)].map((_, i) => (4 * i < b.length ? u32(b, 4 * i) : 0));
}
async function sendBlock(code, b) { // through the buffer in RAM; the iron checks the sum and the ranges itself before it saves
  const key = new Uint8Array(4);
  new DataView(key.buffer).setUint32(0, KEY, true);
  for (let i = 0; i < b.length; i += 48) {
    const d = b.slice(i, i + 48), r = await command("W", iron[4] + i, d.length, Uint8Array.of(...key, ...d));
    if (!r.data.every((x, j) => x === d[j])) throw Error(T("the data arrived damaged, try again", "dane doszły uszkodzone, spróbuj jeszcze raz"));
  }
  await command(code, b.length, 0, key);
  let state = 1;
  for (let k = 0; k < 50 && state < 2; k++) { await sleep(100); state = (await ironInfo())[6]; }
  if (state !== 2) throw Error({
    P: T("the iron did not save the timetable", "lutownica nie zapisała planu"),
    S: T("the iron rejected the settings, because a value is out of range", "lutownica odrzuciła ustawienia, bo któraś wartość jest poza zakresem"),
    L: T("the iron rejected the counters", "lutownica odrzuciła liczniki"),
    M: T("the iron rejected the tunes", "lutownica odrzuciła melodie"),
  }[code]);
}

const onButtons = [], onConnect = []; // filled in by the other scripts
function updateButtons() {
  document.querySelectorAll("#dumps button,#dumpRange,#go,#back,#forward").forEach(b => b.disabled = !port || busy);
  onButtons.forEach(f => f(!!port && !busy));
}
async function connect() {
  if (port) return disconnect(T("Disconnected.", "Rozłączono."));
  if (!navigator.serial) return status(T("This browser has no serial ports. Open the file in Edge or Chrome on a computer.", "Ta przeglądarka nie obsługuje portów szeregowych. Otwórz plik w Edge albo Chrome na komputerze."), true);
  let p;
  try { p = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x1209, usbProductId: 1 }] }); }
  catch (e) { return status(T("No iron selected. If the list was empty, check that the iron shows USB MODE.", "Nie wybrano lutownicy. Jeśli lista była pusta, sprawdź, czy na ekranie lutownicy jest TRYB USB."), true); }
  try { await p.open({ baudRate: 115200, bufferSize: 65536 }); }
  catch (e) { return status(T("Can not open the port. Another program may be using it.", "Nie mogę otworzyć portu. Może używa go inny program."), true); }
  port = p; reader = p.readable.getReader(); writer = p.writable.getWriter();
  receive(p);
  try {
    const info = await ironInfo();
    if (info[0] !== 0x55393953 || info[1] !== 2) throw Error(T("This is not an S99 with IronOS and add-ons", "To nie jest S99 z IronOS i dodatkami"));
    iron = info;
    matches = iron[4] === BUFFER && crc32((await command("R", 0x08004C00, 1024)).data) === FINGERPRINT;
    buildVariables();
    status(T("Connected to IronOS, version ", "Połączono z IronOS, wersja ") + iron[2] + T(". The heater is off.", ". Grzałka jest wyłączona."));
    $("connect").textContent = T("Disconnect", "Rozłącz");
    $("connect").className = "";
    updateButtons();
    refresh();
    onConnect.forEach(f => f());
  } catch (e) { disconnect(e.message + ".", true); }
}
async function disconnect(text, error) {
  const p = port, r = reader, w = writer;
  if (!p) return;
  port = null; iron = null; matches = false;
  if (wake) wake();
  $("connect").textContent = T("Connect", "Połącz");
  $("connect").className = "main";
  updateButtons();
  status(text, error);
  try { await r.cancel(); } catch (e) {}
  try { r.releaseLock(); } catch (e) {}
  try { w.releaseLock(); } catch (e) {}
  try { await p.close(); } catch (e) {}
}

// ---- memory view ----
const REGIONS = [["RAM", 0x20000000, 0x5000], ["Bootloader", 0x08000000, 0x4C00], ["Firmware", 0x08004C00, 0x18C00], [T("Tunes", "Melodie"), 0x0801D800, 0x800], [T("Counters", "Liczniki"), 0x0801E000, 0x800], [T("Tips", "Groty"), 0x0801E800, 0x400],
  [T("Timetable", "Plan lekcji"), 0x0801EC00, 0x800], [T("Settings", "Ustawienia"), 0x0801F800, 0x800], [T("Registers", "Rejestry"), 0x40000000, 0x23400]];
const PAGE = 512, cells = [];
let address = 0x20000000, previous = null, previousAddress = -1, reads = 0, ratedAt = performance.now();
const regionOf = a => REGIONS.find(([, from, n]) => a >= from && a < from + n);
const inRam = a => a >= 0x20000000 && a < 0x20005000;

async function refresh() { // the page of memory and the variables, over and over
  const p = port;
  while (p && p === port) {
    if (!busy && !document.hidden) {
      try {
        if ($("live").checked || previousAddress !== address) { await showPage(); reads++; }
        if (rows.length) {
          const n = Math.max(...rows.map(r => r.address)) - 0x20000000 + 4;
          showVariables((await command("R", 0x20000000, (n + 3) & ~3)).data);
        }
      } catch (e) { if (p === port) status(e.message + ".", true); }
      const t = performance.now();
      if (t - ratedAt > 1000) {
        $("rate").textContent = $("live").checked ? Math.round(reads * 1000 / (t - ratedAt)) + T(" updates/s", " odświeżeń/s") : "";
        reads = 0;
        ratedAt = t;
      }
    }
    await sleep(60);
  }
}
async function showPage() {
  const a = address, o = regionOf(a), end = o ? o[1] + o[2] : a + PAGE, r = await read(a, Math.min(PAGE, Math.max(16, end - a)));
  if (a === address) draw(a, r.data, r.bad);
}
function buildHex() {
  const t = $("hex");
  for (let i = 0; i < PAGE / 16; i++) {
    const row = t.insertRow(), c = { row, address: row.insertCell(), bytes: [] };
    c.address.className = "address";
    for (let j = 0; j < 16; j++) {
      const b = row.insertCell();
      b.className = "byte" + (j === 8 ? " middle" : "");
      c.bytes.push(b);
    }
    c.ascii = row.insertCell();
    c.ascii.className = "ascii";
    cells.push(c);
  }
  t.addEventListener("click", e => { const c = e.target.closest("td.byte"); if (c && c.dataset.address && inRam(+c.dataset.address)) openEditor(+c.dataset.address); });
}
function draw(a, d, bad) {
  const compare = previousAddress === a && previous && previous.length === d.length;
  $("hex").className = inRam(a) ? "ram" : "";
  cells.forEach((c, i) => {
    const o = i * 16;
    c.row.hidden = o >= d.length;
    if (o >= d.length) return;
    c.address.textContent = hex(a + o);
    let s = "";
    c.bytes.forEach((b, j) => {
      const v = d[o + j];
      if (v === undefined) { b.textContent = ""; delete b.dataset.address; return; }
      b.textContent = hex(v, 2);
      b.dataset.address = a + o + j;
      b.classList.toggle("changed", !!compare && previous[o + j] !== v);
      s += v > 31 && v < 127 ? String.fromCharCode(v) : "·";
    });
    c.ascii.textContent = s;
  });
  $("hexNote").textContent = (bad ? bad + T(" words can not be read, shown as zeros. ", " słów nie da się odczytać, pokazuję zera. ") : "") + (inRam(a) ? T("Click a byte to change it. ", "Kliknij bajt, żeby go zmienić. ") : "")
    + T("Yellow bytes have changed since the last read.", "Żółte bajty zmieniły się od ostatniego odczytu.");
  previous = d;
  previousAddress = a;
}
function goTo(a) {
  const o = regionOf(a);
  if (!o) return status(T("Address ", "Adres ") + hex(a) + T(" is outside the readable memory.", " jest poza dostępną pamięcią."), true);
  address = a - a % 16;
  $("address").value = hex(address);
  [...$("regions").children].forEach((b, i) => b.className = REGIONS[i] === o ? "selected" : "");
  if (port && !$("live").checked) showPage().catch(e => status(e.message + ".", true));
}
function scroll(pages) {
  const [, from, n] = regionOf(address);
  goTo(Math.min(Math.max(address + pages * PAGE, from), from + Math.floor((n - 1) / PAGE) * PAGE));
}

// ---- variables ----
const TYPES = { u8: "getUint8", u16: "getUint16", u32: "getUint32", int: "getInt32" };
let rows = [];
function buildVariables() {
  $("variables").textContent = "";
  $("variableNote").textContent = iron && !matches ? T("The list of variables belongs to another version of the firmware, so it is not shown.", "Lista zmiennych pasuje do innej wersji programu, więc jej nie pokazuję.") : "";
  rows = iron && !matches ? [] : VARIABLES.map(([en, pl, address, type]) => {
    const row = $("variables").insertRow(), name = row.insertCell(), value = row.insertCell();
    name.textContent = T(en, pl);
    name.title = hex(address) + " " + type;
    row.style.cursor = "pointer";
    row.title = T("Show in memory", "Pokaż w pamięci");
    row.onclick = () => goTo(address);
    return { address, type, row, name: name.textContent.toLowerCase(), value };
  });
  filterVariables();
}
function filterVariables() { const f = $("filter").value.toLowerCase(); rows.forEach(r => r.row.hidden = !r.name.includes(f)); }
function showVariables(d) {
  const v = new DataView(d.buffer, d.byteOffset);
  for (const r of rows) {
    const text = String(v[TYPES[r.type]](r.address - 0x20000000, true)), old = r.value.textContent;
    r.value.classList.toggle("changed", old !== "" && old !== text);
    if (old !== text) r.value.textContent = text;
  }
}

// ---- dumps ----
async function dump(name, from, n) {
  busy = true;
  updateButtons();
  const p = $("progress"), w = new Uint8Array(n);
  let bad = 0;
  p.hidden = false;
  p.value = 0;
  try {
    for (let i = 0; i < n; i += 4096) {
      const k = Math.min(4096, n - i), r = await read(from + i, k);
      w.set(r.data, i);
      bad += r.bad;
      p.value = (i + k) / n;
    }
    const file = `S99_${name}_${hex(from)}_${today()}.bin`;
    download(file, w);
    $("dumpResult").textContent = T("Saved ", "Zapisano ") + `${file}: ${n} B, CRC32 ${hex(crc32(w))}` + (bad ? `, ${bad}` + T(" words not readable (zeros)", " słów nieczytelnych (zera)") : "");
  } catch (e) { $("dumpResult").textContent = T("Dump interrupted: ", "Zrzut przerwany: ") + e.message; }
  p.hidden = true;
  busy = false;
  updateButtons();
}

// ---- changing the RAM ----
let edited = 0;
async function openEditor(a) {
  if (!port || busy) return;
  edited = a;
  $("editorTitle").textContent = T("Byte ", "Bajt ") + hex(a);
  $("editorError").textContent = "";
  $("agree").checked = false;
  $("write").disabled = true;
  try {
    const t = hex((await read(a, 1)).data[0], 2);
    $("oldBytes").textContent = t;
    $("newBytes").value = t;
    $("editor").showModal();
    $("newBytes").select();
  } catch (e) { status(e.message + ".", true); }
}
async function writeRam() {
  const t = $("newBytes").value.replace(/\s+/g, ""), fail = text => { $("editorError").textContent = text; };
  if (!$("agree").checked) return;
  if (!/^([0-9a-f]{2}){1,32}$/i.test(t)) return fail(T("Enter 1 to 32 bytes in hex, e.g. 0A FF.", "Wpisz od 1 do 32 bajtów hex, np. 0A FF."));
  const b = Uint8Array.from(t.match(/../g), x => parseInt(x, 16));
  if (!inRam(edited) || !inRam(edited + b.length - 1)) return fail(T("This goes beyond the RAM.", "To wychodzi poza RAM."));
  try {
    const from = edited - edited % 4, end = Math.ceil((edited + b.length) / 4) * 4, d = (await command("R", from, end - from)).data;
    d.set(b, edited - from);
    const q = new Uint8Array(4 + d.length);
    new DataView(q.buffer).setUint32(0, KEY, true);
    q.set(d, 4);
    const r = await command("W", from, d.length, q);
    $("editor").close();
    status(r.data.every((x, i) => x === d[i]) ? T("Written ", "Zapisano ") + b.length + T(" B at ", " B pod ") + hex(edited) + "." : T("Written, but the firmware changed the value at once.", "Zapisałem, ale program lutownicy od razu zmienił tę wartość."));
  } catch (e) { fail(e.message); }
}

// ---- start ----
function button(parent, text, f) { const b = document.createElement("button"); b.textContent = text; b.onclick = f; $(parent).append(b); }
REGIONS.forEach(([name, from]) => button("regions", name, () => goTo(from)));
[[T("Whole flash", "Cały flash"), "flash", 0x08000000, 0x20000], ["Bootloader", "bootloader", 0x08000000, 0x4C00], [T("Settings", "Ustawienia"), "settings", 0x0801D800, 0x2400], ["RAM", "RAM", 0x20000000, 0x5000]].forEach(([text, ...d]) => button("dumps", text, () => dump(...d)));
$("connect").onclick = connect;
$("go").onclick = () => { const a = parseHex($("address").value); isNaN(a) ? status(T("Enter the address in hex, e.g. 20000000.", "Adres wpisz szesnastkowo, np. 20000000."), true) : goTo(a); };
$("address").onkeydown = e => { if (e.key === "Enter") $("go").click(); };
$("back").onclick = () => scroll(-1);
$("forward").onclick = () => scroll(1);
$("filter").oninput = filterVariables;
$("dumpRange").onclick = () => {
  const a = parseHex($("from").value), t = $("count").value.trim(), n = /^\d+$/.test(t) ? +t : parseHex(t);
  if (isNaN(a) || !(n > 0 && n <= 0x20000)) return void ($("dumpResult").textContent = T("Enter the address in hex and 1 to 131072 bytes.", "Podaj adres szesnastkowo i liczbę bajtów od 1 do 131072."));
  dump("range", a, n);
};
$("agree").onchange = () => $("write").disabled = !$("agree").checked;
$("write").onclick = writeRam;
$("cancel").onclick = () => $("editor").close();
buildHex();
buildVariables();
goTo(0x20000000);
