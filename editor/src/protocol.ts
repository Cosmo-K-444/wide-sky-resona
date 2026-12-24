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
  GET_LEARN: 17, SET_LEARN: 18, START_LEARN: 19, CANCEL_LEARN: 20, CLEAR_LEARN: 21, RESET_LEARN: 22,
  ACK: 64, PRESET_DATA: 65, LIVE_DATA: 66, INFO_DATA: 67, LEARN_DATA: 68, LEARN_EVENT: 69,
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

/* ---- MIDI Learn Schema v3 (80-byte global table) ------------------------- */
export const LEARN_NONE = 0xFF
export const DIRECT_PC_BIT = 0x40
export const DIRECT_MAPPED_BIT = 0x80
export const LEARN_KIND = { CC_TARGET: 0, PRESET_PC: 1, DIRECT: 2 } as const
export const LEARN_EVENT_STATUS = { WAITING: 0, CAPTURED: 1, CANCELLED: 2 } as const

export type LearnTargetDef = { idx: number; label: string; kind: 'switch' | 'knob' | 'button' }
export const LEARN_TARGETS: LearnTargetDef[] = [
  { idx: 0, label: 'Reverb ON/OFF', kind: 'switch' },
  { idx: 1, label: 'Freeze', kind: 'switch' },
  { idx: 2, label: 'Infinite', kind: 'switch' },
  { idx: 3, label: 'Limiter ON/OFF', kind: 'switch' },
  { idx: 4, label: 'Machine', kind: 'knob' },
  { idx: 5, label: 'Decay', kind: 'knob' },
  { idx: 6, label: 'Pre-delay', kind: 'knob' },
  { idx: 7, label: 'Mix', kind: 'knob' },
  { idx: 8, label: 'Tone', kind: 'knob' },
  { idx: 9, label: 'Modulation', kind: 'knob' },
  { idx: 10, label: 'Limiter Ceiling', kind: 'knob' },
  { idx: 11, label: 'Limiter Knee', kind: 'knob' },
  { idx: 12, label: 'Preset Knob', kind: 'knob' },
  { idx: 13, label: 'Control 1', kind: 'knob' },
  { idx: 14, label: 'Control 2', kind: 'knob' },
  { idx: 15, label: 'Control 3', kind: 'knob' },
  { idx: 16, label: 'Control 4', kind: 'knob' },
  { idx: 17, label: 'Control 5', kind: 'knob' },
  { idx: 18, label: 'Preset Next', kind: 'button' },
  { idx: 19, label: 'Preset Prev', kind: 'button' },
]

export type CcTargetMap = { cc: number; mode: number }
export type DirectPresetMap = { used: boolean; slot: number; mapped: boolean; isPc: boolean; num: number }
export type MidiLearnTable = { targets: CcTargetMap[]; presetPc: number[]; direct: DirectPresetMap[] }

export const defaultMidiLearn = (): MidiLearnTable => ({
  targets: Array.from({ length: 20 }, () => ({ cc: LEARN_NONE, mode: 0 })),
  presetPc: Array(12).fill(LEARN_NONE),
  direct: Array.from({ length: 12 }, (_, i) => ({ used: false, slot: i, mapped: false, isPc: false, num: LEARN_NONE })),
})

export function encodeMidiLearn(t: MidiLearnTable): number[] {
  const out = [1, 5, 12, 0]
  for (let i = 0; i < 20; i++) {
    const e = t.targets[i] || { cc: LEARN_NONE, mode: 0 }
    const cc = e.cc >= 0 && e.cc <= 127 ? Math.round(e.cc) : LEARN_NONE
    const def = LEARN_TARGETS[i]
    const maxMode = def.kind === 'switch' ? 1 : def.kind === 'knob' ? 2 : 0
    const mode = clamp(Math.round(e.mode || 0), 0, maxMode)
    out.push(cc, mode)
  }
  for (let i = 0; i < 12; i++) {
    const pc = t.presetPc[i]
    out.push(pc >= 0 && pc <= 127 ? Math.round(pc) : LEARN_NONE)
  }
  for (let i = 0; i < 12; i++) {
    const d = t.direct[i]
    if (!d || !d.used || d.slot < 0 || d.slot > 11) {
      out.push(LEARN_NONE, LEARN_NONE)
    } else if (!d.mapped || d.num < 0 || d.num > 127) {
      out.push(d.slot & 0x0F, LEARN_NONE)
    } else {
      out.push((d.slot & 0x0F) | DIRECT_MAPPED_BIT | (d.isPc ? DIRECT_PC_BIT : 0), d.num & 0x7F)
    }
  }
  return out
}

export function decodeMidiLearn(raw: number[]): MidiLearnTable {
  const t = defaultMidiLearn()
  if (raw.length < 80) return t
  let o = 4
  for (let i = 0; i < 20; i++) {
    const cc = raw[o] <= 127 ? raw[o] : LEARN_NONE
    const def = LEARN_TARGETS[i]
    const maxMode = def.kind === 'switch' ? 1 : def.kind === 'knob' ? 2 : 0
    const mode = raw[o + 1] <= maxMode ? raw[o + 1] : 0
    t.targets[i] = { cc, mode }
    o += 2
  }
  for (let i = 0; i < 12; i++) {
    t.presetPc[i] = raw[o] <= 127 ? raw[o] : LEARN_NONE
    o++
  }
  for (let i = 0; i < 12; i++) {
    const sf = raw[o], num = raw[o + 1]
    o += 2
    if (sf === LEARN_NONE || (sf & 0x0F) > 11) {
      t.direct[i] = { used: false, slot: i, mapped: false, isPc: false, num: LEARN_NONE }
    } else {
      const slot = sf & 0x0F
      const mapped = (sf & DIRECT_MAPPED_BIT) !== 0 && num <= 127
      t.direct[i] = { used: true, slot, mapped, isPc: mapped && (sf & DIRECT_PC_BIT) !== 0, num: mapped ? num : LEARN_NONE }
    }
  }
  return t
}

export function serializeLearnBackup(t: MidiLearnTable): string {
  const tg = t.targets.map((x) => `${x.cc <= 127 ? x.cc : '-'}:${x.mode}`).join(',')
  const pc = t.presetPc.map((x) => (x <= 127 ? String(x) : '-')).join(',')
  const dr = t.direct.map((d) => (!d.used ? '-' : d.mapped ? `${d.slot}:${d.isPc ? 'P' : 'C'}:${d.num}` : `${d.slot}:-:-`)).join(',')
  return `learn=targets=${tg}|pc=${pc}|direct=${dr}`
}

export function parseLearnBackup(line: string): MidiLearnTable | null {
  if (!line.startsWith('learn=')) return null
  const body = line.slice(6)
  const kv: Record<string, string> = {}
  for (const part of body.split('|')) {
    const e = part.indexOf('=')
    if (e > 0) kv[part.slice(0, e)] = part.slice(e + 1)
  }
  const t = defaultMidiLearn()
  const tg = (kv.targets || '').split(',')
  if (tg.length !== 20) return null
  for (let i = 0; i < 20; i++) {
    const [cs, ms] = tg[i].split(':')
    const cc = cs === '-' ? LEARN_NONE : Number(cs)
    const mode = Number(ms)
    if ((cc !== LEARN_NONE && (!Number.isInteger(cc) || cc < 0 || cc > 127)) || !Number.isInteger(mode) || mode < 0) return null
    const def = LEARN_TARGETS[i]
    const maxMode = def.kind === 'switch' ? 1 : def.kind === 'knob' ? 2 : 0
    t.targets[i] = { cc, mode: clamp(mode, 0, maxMode) }
  }
  const pcs = (kv.pc || '').split(',')
  if (pcs.length !== 12) return null
  for (let i = 0; i < 12; i++) {
    const v = pcs[i] === '-' ? LEARN_NONE : Number(pcs[i])
    if (v !== LEARN_NONE && (!Number.isInteger(v) || v < 0 || v > 127)) return null
    t.presetPc[i] = v
  }
  const drs = (kv.direct || '').split(',')
  if (drs.length !== 12) return null
  for (let i = 0; i < 12; i++) {
    if (drs[i] === '-') {
      t.direct[i] = { used: false, slot: i, mapped: false, isPc: false, num: LEARN_NONE }
    } else {
      const [ss, ks, ns] = drs[i].split(':')
      const slot = Number(ss)
      if (!Number.isInteger(slot) || slot < 0 || slot > 11) return null
      if (ks === '-') {
        t.direct[i] = { used: true, slot, mapped: false, isPc: false, num: LEARN_NONE }
      } else {
        const num = Number(ns)
        if ((ks !== 'C' && ks !== 'P') || !Number.isInteger(num) || num < 0 || num > 127) return null
        t.direct[i] = { used: true, slot, mapped: true, isPc: ks === 'P', num }
      }
    }
  }
  return t
}
