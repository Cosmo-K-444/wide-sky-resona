export type Ctrl = [string, number, number, number, string]
export type Machine = {
  name: string; min: number; max: number; def: number
  facPre: number; facMix: number; facTone: number; facMod: number
  modFixed?: boolean; ctrls: Ctrl[]
}
export const MACHINES: Machine[] = [
  { name: 'Room', min: 200, max: 4000, def: 1200, facPre: 0, facMix: 30, facTone: 50, facMod: 30, ctrls: [['Early level', 0, 100, 60, '%'], ['Room size', 0, 100, 50, '%'], ['Early spread', 15, 60, 30, 'ms'], ['Diffusion amount', 0, 100, 50, '%'], ['Wall damping', 0, 100, 50, '%']] },
  { name: 'Hall', min: 500, max: 12000, def: 2500, facPre: 10, facMix: 35, facTone: 50, facMod: 50, ctrls: [['Early level', 0, 100, 40, '%'], ['Hall size', 0, 100, 60, '%'], ['Early spread', 30, 120, 85, 'ms'], ['Diffusion amount', 0, 100, 60, '%'], ['Wall damping', 0, 100, 50, '%']] },
  { name: 'Plate', min: 500, max: 10000, def: 2000, facPre: 20, facMix: 35, facTone: 60, facMod: 30, ctrls: [['Plate size', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Input bandwidth', 0, 100, 60, '%'], ['Tank damping', 0, 100, 50, '%'], ['Modulation depth trim', 0, 100, 50, '%']] },
  { name: 'Spring', min: 800, max: 10000, def: 1800, facPre: 10, facMix: 30, facTone: 50, facMod: 30, ctrls: [['Drip amount', 0, 200, 100, '%'], ['Spring tension', 0, 100, 50, '%'], ['Spring length', 0, 100, 50, '%'], ['Input drive', 0, 100, 50, '%'], ['Flutter amount', 0, 100, 40, '%']] },
  { name: 'Swell', min: 500, max: 12000, def: 4000, facPre: 50, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Swell time', 50, 2000, 400, 'ms'], ['Swell sensitivity', 0, 100, 50, '%'], ['Attack shape', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Early level', 0, 100, 30, '%']] },
  { name: 'Bloom', min: 500, max: 12000, def: 5000, facPre: 50, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Bloom time', 100, 3000, 600, 'ms'], ['Diffusion amount', 0, 100, 80, '%'], ['Bloom level', 0, 100, 60, '%'], ['Early level', 0, 100, 20, '%'], ['Modulation trim', 0, 100, 50, '%']] },
  { name: 'Cloud', min: 1000, max: 50000, def: 8000, facPre: 25, facMix: 45, facTone: 50, facMod: 58, ctrls: [['Swell time', 100, 3000, 800, 'ms'], ['Diffusion amount', 0, 100, 90, '%'], ['Cloud density', 0, 100, 70, '%'], ['Early level', 0, 100, 10, '%'], ['Modulation trim', 0, 100, 50, '%']] },
  { name: 'Chorale', min: 500, max: 12000, def: 4000, facPre: 40, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Vowel amount', 0, 100, 60, '%'], ['Resonance', 0, 100, 50, '%'], ['Vowel shape', 0, 100, 50, '%'], ['Formant rate', 0, 100, 40, '%'], ['Diffusion amount', 0, 100, 70, '%']] },
  { name: 'Shimmer', min: 500, max: 12000, def: 5000, facPre: 40, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Pitch step', -12, 12, 12, 'st'], ['Shimmer amount', 0, 100, 50, '%'], ['Pitch feedback', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Brightness trim', 0, 100, 50, '%']] },
  { name: 'Magneto', min: 200, max: 1500, def: 600, facPre: 20, facMix: 35, facTone: 50, facMod: 30, ctrls: [['Head spacing', 0, 100, 50, '%'], ['Feedback amount', 0, 100, 50, '%'], ['Head count', 2, 4, 3, 'int'], ['Tape saturation', 0, 100, 40, '%'], ['Wow amount', 0, 100, 40, '%']] },
  { name: 'Nonlinear', min: 50, max: 2000, def: 800, facPre: 10, facMix: 35, facTone: 50, facMod: 30, ctrls: [['Shape', 0, 2, 0, 'nl'], ['Shape time', 50, 2000, 400, 'ms'], ['Diffusion amount', 0, 100, 60, '%'], ['Early level', 0, 100, 40, '%'], ['Gate threshold', 0, 100, 50, '%']] },
  { name: 'Reflections', min: 133, max: 400, def: 250, facPre: 0, facMix: 25, facTone: 50, facMod: 30, modFixed: true, ctrls: [['Reflection level', 0, 100, 80, '%'], ['Wall distance', 0, 100, 50, '%'], ['Reflection spread', 0, 100, 50, '%'], ['Wall damping', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 30, '%']] },
]

export const CMD = {
  READ_ONE: 2, WRITE_ONE: 3, WRITE_ALL: 4, RENAME: 5, DELETE: 6, REORDER: 7,
  READ_LIVE: 8, LIVE_PARAM: 10, LOAD_PRESET: 11, COPY_PRESET: 12,
  GET_INFO: 13, SET_MIDI_CH: 14, SET_STATE: 15, SET_LIMITER: 16,
  ACK: 64, PRESET_DATA: 65, LIVE_DATA: 66, INFO_DATA: 67,
}
export const ERR = ['OK', 'BAD_FRAME', 'BAD_CHECKSUM', 'BAD_CMD', 'BAD_SLOT', 'BAD_CHUNK', 'BAD_NAME', 'BAD_VALUE', 'STORAGE', 'MODULE', 'BUSY', 'BAD_MIDI_CH']
export const defaultCtrls = () => MACHINES.flatMap((m) => m.ctrls.map((c) => c[3]))

export type Limiter = { on: number; ceil: number; knee: number }
export type Preset = { used: number; name: string; lim: Limiter; core: number[]; ctrls: number[] }
export type Device = { id: string; label: string; input: any; output: any; ambiguous: boolean }

export const DEFAULT_LIM: Limiter = { on: 0, ceil: 95, knee: 70 }
export const factory = (i: number): Preset => {
  const m = MACHINES[i], c = defaultCtrls()
  if (i === 4) c[20] = 300
  return { used: 1, name: m.name, lim: { ...DEFAULT_LIM }, core: [i, i === 1 ? 3500 : i === 6 ? 12000 : m.def, m.facPre, m.facMix, m.facTone, m.facMod, 1], ctrls: c }
}

export const fmt = (v: number) => String(Number(v.toPrecision(7)))
export const clamp = (v: number, a: number, b: number) => Math.max(a, Math.min(b, v))
export const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms))

export function enc7(raw: number[]) {
  const o: number[] = []; let a = 0, b = 0
  for (const x of raw) { a |= x << b; b += 8; while (b >= 7) { o.push(a & 127); a >>>= 7; b -= 7 } }
  if (b > 0) o.push(a & 127)
  return o
}
export function dec7(src: number[]) {
  const o: number[] = []; let a = 0, b = 0
  for (const x of src) { if (x > 127) return null; a |= x << b; b += 7; if (b >= 8) { o.push(a & 255); a >>>= 8; b -= 8 } }
  return o
}
export const f32 = (v: number) => { const b = new ArrayBuffer(4); new DataView(b).setFloat32(0, v, true); return [...new Uint8Array(b)] }
export const rf32 = (a: number[], o: number) => new DataView(new Uint8Array(a.slice(o, o + 4)).buffer).getFloat32(0, true)

export function frame(cmd: number, seq: number, raw: number[]) {
  const e = enc7(raw), body = [1, cmd & 127, seq & 127, (e.length >> 7) & 127, e.length & 127, ...e]
  let c = 0; for (const x of body) c ^= x
  return new Uint8Array([240, 125, 87, 83, ...body, c & 127, 247])
}
export function parse(u: Uint8Array, onChecksumError?: () => void) {
  if (u.length < 11 || u[0] !== 240 || u[u.length - 1] !== 247 || u[1] !== 125 || u[2] !== 87 || u[3] !== 83 || u[4] !== 1) return null
  const n = (u[7] << 7) | u[8]
  if (9 + n + 2 !== u.length) return null
  let c = 0; for (let i = 4; i < 9 + n; i++) c ^= u[i]
  if ((c & 127) !== u[9 + n]) { onChecksumError?.(); return null }
  return { cmd: u[5], seq: u[6], raw: dec7([...u.slice(9, 9 + n)]) || [] }
}

export const validName = (s: string) => s.length <= 16 && /^[A-Za-z0-9 _\-+]*$/.test(s)
