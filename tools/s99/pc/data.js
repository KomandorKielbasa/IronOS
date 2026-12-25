// ---- data in the flash of the iron, used by the backup and by the tunes ----
const TUNES_ADDRESS = 0x0801D800, TUNES_SIZE = 2048, COUNTERS_ADDRESS = 0x0801E000, TIPS_ADDRESS = 0x0801E800, TIPS_SIZE = 40, TIMETABLE_ADDRESS = 0x0801EC00, TIMETABLE_SIZE = 2048;
// Each returns the bytes that count, or null when the data is damaged or missing
const headerAndData = (b, magic, size) => { const n = u32(b, 4); return b.length > 12 && u32(b, 0) === magic && n > 0 && n <= size - 12 && n + 12 <= b.length && crc32(b.slice(12, 12 + n)) === u32(b, 8) ? b.slice(0, (12 + n + 3) & ~3) : null; };
const validTunes = b => headerAndData(b, 0x314C454D, TUNES_SIZE);
const validTimetable = b => { const p = headerAndData(b, 0x4E414C50, TIMETABLE_SIZE - 1); return p && p[11 + u32(p, 4)] === 0 ? p : null; };
const validTips = b => (b.length === TIPS_SIZE && u32(b, 0) === 0x31544F47 && crc32(b.slice(0, 36)) === u32(b, 36) ? b : null);
function validCounters(b) { // a log in two pages: the record with the highest number is valid
  let best = null;
  for (const page of [0, 1024]) for (let i = 0; i < 25; i++) {
    const r = b.slice(page + 40 * i, page + 40 * i + 40);
    if (r.length === 40 && crc32(r.slice(0, 36)) === u32(r, 36) && (!best || u32(r, 0) > u32(best, 0))) best = r;
  }
  return best;
}
