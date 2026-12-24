// Umm al-Qura month lengths, read from the calendar data built into Node (ICU)
const f = new Intl.DateTimeFormat('en-u-ca-islamic-umalqura-nu-latn', { timeZone: 'UTC', year: 'numeric', month: 'numeric', day: 'numeric' });
const at = d => { const p = Object.fromEntries(f.formatToParts(new Date(d * 864e5)).map(x => [x.type, x.value])); return [parseInt(p.year), +p.month, +p.day]; };
let d = Math.floor(Date.UTC(2018, 0, 1) / 864e5); while (!(at(d)[1] === 1 && at(d)[2] === 1)) d++;
const first = d, y0 = at(d)[0]; let rows = [];
for (let y = y0; y <= 1500; y++) { let bits = 0; for (let m = 1; m <= 12; m++) { let n = 0; while (at(d + n)[1] === m) n++; if (n !== 29 && n !== 30) throw Error(`${y}/${m}: ${n}`); if (n === 30) bits |= 1 << (m - 1); d += n; } rows.push('0x' + bits.toString(16).padStart(3, '0')); }
console.log(`// Made by tools/make_hijri.mjs: Umm al-Qura calendar, ${y0} to 1500 AH. Bit m-1 set = month m has 30 days.
#define HIJRI_FIRST_YEAR ${y0}
#define HIJRI_FIRST_DAY ${first}   // days since 1970-01-01 of 1 Muharram ${y0}
#define HIJRI_YEARS ${rows.length}
static const uint16_t HIJRI_LONG[HIJRI_YEARS] = {\n    ${rows.join(', ').replace(/((?:0x\w+, ){12})/g, '$1\n    ')}\n};`);
