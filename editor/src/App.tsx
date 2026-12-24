import { useEffect, useLayoutEffect, useRef, useState } from 'react'
import { create } from 'zustand'
import { CTRL_TOOLTIPS } from './tooltips'

type Ctrl = [string, number, number, number, string]
type Machine = {
  name: string; min: number; max: number; def: number
  facPre: number; facMix: number; facTone: number; facMod: number
  modFixed?: boolean; ctrls: Ctrl[]
}
const MACHINES: Machine[] = [
  { name: 'Room', min: 200, max: 4000, def: 1200, facPre: 0, facMix: 30, facTone: 50, facMod: 30, ctrls: [['Early level', 0, 100, 60, '%'], ['Room size', 0, 100, 50, '%'], ['Early spread', 15, 60, 30, 'ms'], ['Diffusion amount', 0, 100, 50, '%'], ['Wall damping', 0, 100, 50, '%']] },
  { name: 'Hall', min: 500, max: 12000, def: 2500, facPre: 30, facMix: 35, facTone: 50, facMod: 50, ctrls: [['Early level', 0, 100, 40, '%'], ['Hall size', 0, 100, 60, '%'], ['Early spread', 30, 120, 85, 'ms'], ['Diffusion amount', 0, 100, 60, '%'], ['Wall damping', 0, 100, 50, '%']] },
  { name: 'Plate', min: 500, max: 10000, def: 2000, facPre: 20, facMix: 35, facTone: 60, facMod: 30, ctrls: [['Plate size', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Input bandwidth', 0, 100, 60, '%'], ['Tank damping', 0, 100, 50, '%'], ['Modulation depth trim', 0, 100, 50, '%']] },
  { name: 'Spring', min: 800, max: 10000, def: 1800, facPre: 10, facMix: 30, facTone: 50, facMod: 30, ctrls: [['Drip amount', 0, 200, 100, '%'], ['Spring tension', 0, 100, 50, '%'], ['Spring length', 0, 100, 50, '%'], ['Input drive', 0, 100, 50, '%'], ['Flutter amount', 0, 100, 40, '%']] },
  { name: 'Swell', min: 500, max: 12000, def: 4000, facPre: 50, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Swell time', 50, 2000, 400, 'ms'], ['Swell sensitivity', 0, 100, 50, '%'], ['Attack shape', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Early level', 0, 100, 30, '%']] },
  { name: 'Bloom', min: 500, max: 12000, def: 5000, facPre: 50, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Bloom time', 100, 3000, 600, 'ms'], ['Diffusion amount', 0, 100, 80, '%'], ['Bloom level', 0, 100, 60, '%'], ['Early level', 0, 100, 20, '%'], ['Modulation trim', 0, 100, 50, '%']] },
  { name: 'Cloud', min: 1000, max: 50000, def: 8000, facPre: 750, facMix: 45, facTone: 50, facMod: 58, ctrls: [['Swell time', 100, 3000, 800, 'ms'], ['Diffusion amount', 0, 100, 90, '%'], ['Cloud density', 0, 100, 70, '%'], ['Early level', 0, 100, 10, '%'], ['Modulation trim', 0, 100, 50, '%']] },
  { name: 'Chorale', min: 500, max: 12000, def: 4000, facPre: 40, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Vowel amount', 0, 100, 60, '%'], ['Resonance', 0, 100, 50, '%'], ['Vowel shape', 0, 100, 50, '%'], ['Formant rate', 0, 100, 40, '%'], ['Diffusion amount', 0, 100, 70, '%']] },
  { name: 'Shimmer', min: 500, max: 12000, def: 5000, facPre: 40, facMix: 40, facTone: 50, facMod: 30, ctrls: [['Pitch step', -12, 12, 12, 'st'], ['Shimmer amount', 0, 100, 50, '%'], ['Pitch feedback', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 70, '%'], ['Brightness trim', 0, 100, 50, '%']] },
  { name: 'Magneto', min: 200, max: 1500, def: 600, facPre: 20, facMix: 35, facTone: 50, facMod: 30, ctrls: [['Head spacing', 0, 100, 50, '%'], ['Feedback amount', 0, 100, 50, '%'], ['Head count', 2, 4, 3, 'int'], ['Tape saturation', 0, 100, 40, '%'], ['Wow amount', 0, 100, 40, '%']] },
  { name: 'Nonlinear', min: 50, max: 2000, def: 800, facPre: 10, facMix: 35, facTone: 50, facMod: 30, ctrls: [['Shape', 0, 2, 0, 'nl'], ['Shape time', 50, 2000, 400, 'ms'], ['Diffusion amount', 0, 100, 60, '%'], ['Early level', 0, 100, 40, '%'], ['Gate threshold', 0, 100, 50, '%']] },
  { name: 'Reflections', min: 133, max: 400, def: 250, facPre: 0, facMix: 25, facTone: 50, facMod: 30, modFixed: true, ctrls: [['Reflection level', 0, 100, 80, '%'], ['Wall distance', 0, 100, 50, '%'], ['Reflection spread', 0, 100, 50, '%'], ['Wall damping', 0, 100, 50, '%'], ['Diffusion amount', 0, 100, 30, '%']] },
]

const CMD = {
  READ_ONE: 2, WRITE_ONE: 3, WRITE_ALL: 4, RENAME: 5, DELETE: 6, REORDER: 7,
  READ_LIVE: 8, LIVE_PARAM: 10, LOAD_PRESET: 11, COPY_PRESET: 12,
  GET_INFO: 13, SET_MIDI_CH: 14, SET_STATE: 15, SET_LIMITER: 16,
  ACK: 64, PRESET_DATA: 65, LIVE_DATA: 66, INFO_DATA: 67,
}
const ERR = ['OK', 'BAD_FRAME', 'BAD_CHECKSUM', 'BAD_CMD', 'BAD_SLOT', 'BAD_CHUNK', 'BAD_NAME', 'BAD_VALUE', 'STORAGE', 'MODULE', 'BUSY', 'BAD_MIDI_CH']
const defaultCtrls = () => MACHINES.flatMap((m) => m.ctrls.map((c) => c[3]))

type Limiter = { on: number; ceil: number; knee: number }
type Preset = { used: number; name: string; lim: Limiter; core: number[]; ctrls: number[] }
type Device = { id: string; label: string; input: any; output: any; ambiguous: boolean }

const DEFAULT_LIM: Limiter = { on: 0, ceil: 95, knee: 70 }
const factory = (i: number): Preset => {
  const m = MACHINES[i], c = defaultCtrls()
  if (i === 4) c[20] = 300
  return { used: 1, name: m.name, lim: { ...DEFAULT_LIM }, core: [i, i === 1 ? 3500 : i === 6 ? 12000 : m.def, m.facPre, m.facMix, m.facTone, m.facMod, 1], ctrls: c }
}

type Store = {
  live: { core: number[]; ctrls: number[] }
  lim: Limiter
  limGr: number
  presets: Preset[]
  selected: number
  active: number
  channel: number
  status: string
  isConn: boolean
  log: string[]
  devices: Device[]
  deviceId: string
  notice: string | null
  confirmPrompt: { msg: string; resolve: (ok: boolean) => void } | null
  set: (p: Partial<Store>) => void
  addLog: (s: string) => void
}
const useStore = create<Store>((set) => ({
  live: { core: [0, 1200, 0, 30, 50, 30, 1], ctrls: defaultCtrls() },
  lim: { ...DEFAULT_LIM },
  limGr: 0,
  presets: Array.from({ length: 12 }, (_, i) => factory(i)),
  selected: 0, active: 0, channel: 0, status: 'Disconnected', isConn: false,
  log: [], devices: [], deviceId: '', notice: null, confirmPrompt: null,
  set: (p) => set(p),
  addLog: (s) => set((st) => ({ log: [...st.log.slice(-199), `[${new Date().toLocaleTimeString()}] ${s}`] })),
}))

const log = (s: string) => useStore.getState().addLog(s)
const showNotice = (msg: string) => { log(msg); useStore.getState().set({ notice: msg }) }
const askConfirm = (msg: string) => new Promise<boolean>((resolve) => {
  useStore.getState().set({ confirmPrompt: { msg, resolve } })
})
const fmt = (v: number) => String(Number(v.toPrecision(7)))
const clamp = (v: number, a: number, b: number) => Math.max(a, Math.min(b, v))
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms))

function enc7(raw: number[]) {
  const o: number[] = []; let a = 0, b = 0
  for (const x of raw) { a |= x << b; b += 8; while (b >= 7) { o.push(a & 127); a >>>= 7; b -= 7 } }
  if (b > 0) o.push(a & 127)
  return o
}
function dec7(src: number[]) {
  const o: number[] = []; let a = 0, b = 0
  for (const x of src) { if (x > 127) return null; a |= x << b; b += 7; if (b >= 8) { o.push(a & 255); a >>>= 8; b -= 8 } }
  return o
}
const f32 = (v: number) => { const b = new ArrayBuffer(4); new DataView(b).setFloat32(0, v, true); return [...new Uint8Array(b)] }
const rf32 = (a: number[], o: number) => new DataView(new Uint8Array(a.slice(o, o + 4)).buffer).getFloat32(0, true)

function frame(cmd: number, seq: number, raw: number[]) {
  const e = enc7(raw), body = [1, cmd & 127, seq & 127, (e.length >> 7) & 127, e.length & 127, ...e]
  let c = 0; for (const x of body) c ^= x
  return new Uint8Array([240, 125, 87, 83, ...body, c & 127, 247])
}
function parse(u: Uint8Array) {
  if (u.length < 11 || u[0] !== 240 || u[u.length - 1] !== 247 || u[1] !== 125 || u[2] !== 87 || u[3] !== 83 || u[4] !== 1) return null
  const n = (u[7] << 7) | u[8]
  if (9 + n + 2 !== u.length) return null
  let c = 0; for (let i = 4; i < 9 + n; i++) c ^= u[i]
  if ((c & 127) !== u[9 + n]) { log('Checksum mismatch'); return null }
  return { cmd: u[5], seq: u[6], raw: dec7([...u.slice(9, 9 + n)]) || [] }
}

let seq = 0
let queue: Promise<any> = Promise.resolve()
const pending = new Map<number, { cmd: number; resolve: (v: any) => void; reject: (e: any) => void; timer: any }>()
function clearPending(reason = 'Disconnected') {
  for (const p of pending.values()) {
    clearTimeout(p.timer)
    p.reject(new Error(reason))
  }
  pending.clear()
}
const activeDragKeys = new Set<string>() /* Authoritative local drag guard */
const settleUntil = new Map<string, number>() /* Post-release echo settle lock (Item 4) */
let liveInFlightKey = ''
const liveNext = new Map<number, number>()
let liveInFlight = false
let limNext: number[] | null = null
let limInFlight = false
const isLocked = (k: string) => {
  if (activeDragKeys.has(k)) return true
  if (liveInFlight && liveInFlightKey === k) return true
  if (k.startsWith('p_') && liveNext.has(Number(k.slice(2)))) return true
  if ((k === 'lim_ceil' || k === 'lim_knee') && (limInFlight || limNext !== null)) return true
  return (settleUntil.get(k) || 0) > Date.now()
}
let midiIn: any = null, midiOut: any = null, bleDevice: any = null, bleChar: any = null
let bleBuf: number[] = [], bleDisconnectHandler: any = null, bleValueHandler: any = null, verified = false
let readingAll = false, pollBackoffUntil = 0, consecutivePollTimeouts = 0, pollPaused = false
const rxPreset = new Map<number, Preset>()
let rxLive: any = {}

const connected = () => verified && !!(midiOut || bleChar)
function enqueue<T>(fn: () => Promise<T>): Promise<T> {
  const run = queue.then(fn, fn)
  queue = run.catch(() => {})
  return run
}
async function sendRaw(fr: Uint8Array) {
  if (bleChar) {
    /* BLE-MIDI 1.0: every packet starts with header 0x80; SysEx start & end carry timestamp 0x80 */
    const body = [...fr.slice(0, -1)]
    const pkts: number[][] = []
    let cur: number[] = [0x80, 0x80]
    for (const b of body) {
      if (cur.length >= 20) { pkts.push(cur); cur = [0x80] }
      cur.push(b)
    }
    if (cur.length + 2 > 20) { pkts.push(cur); cur = [0x80] }
    cur.push(0x80, 0xF7)
    pkts.push(cur)
    for (let i = 0; i < pkts.length; i++) {
      await bleChar.writeValueWithoutResponse(new Uint8Array(pkts[i]))
      if (i + 1 < pkts.length) await sleep(22)
    }
  } else if (midiOut) {
    midiOut.send(fr)
  } else throw new Error('Not connected')
}
function sendCmd(cmd: number, raw: number[], allowUnverified = false): Promise<any> {
  return enqueue(async () => {
    if (!allowUnverified && !connected()) { log('Disconnected'); return null }
    if (!midiOut && !bleChar) { log('Disconnected'); return null }
    const s = (seq = (seq + 1) & 127), fr = frame(cmd, s, raw)
    if (fr.length > 256) throw new Error('Frame too large')
    let timer: any
    const ack = new Promise<any>((resolve, reject) => {
      timer = setTimeout(() => {
        pending.delete(s)
        log(`TIMEOUT cmd=0x${cmd.toString(16)} seq=${s}`)
        if (cmd === CMD.GET_INFO || cmd === CMD.SET_LIMITER) {
          pollBackoffUntil = Date.now() + 6000
          if (cmd === CMD.GET_INFO) {
            consecutivePollTimeouts++
            if (consecutivePollTimeouts >= 2 && !pollPaused) {
              pollPaused = true
              stopInfoPoll()
              log('Info poll paused')
            }
          }
        }
        reject(new Error('Timeout'))
      }, 2000)
      pending.set(s, { cmd, resolve, reject, timer })
    })
    ack.catch(() => {})
    try {
      await sendRaw(fr)
    } catch (e) {
      clearTimeout(timer)
      pending.delete(s)
      throw e
    }
    return ack
  })
}

function pumpLive() {
  if (liveInFlight || !connected() || liveNext.size === 0) return
  const first = liveNext.entries().next().value as [number, number]
  liveNext.delete(first[0])
  const [idx, val] = first
  liveInFlight = true
  liveInFlightKey = `p_${idx}`
  sendCmd(CMD.LIVE_PARAM, [idx, ...f32(val)])
    .catch(() => {})
    .finally(() => {
      const doneKey = liveInFlightKey
      liveInFlight = false
      liveInFlightKey = ''
      /* Item 16: Keep settle lock active AFTER final BLE packet returns so stale echo never snaps back! */
      settleUntil.set(doneKey, Date.now() + (bleChar ? 1500 : 600))
      if (liveNext.size > 0) pumpLive()
    })
}
function sendLive(idx: number, val: number, commit = false) {
  if (!connected()) return
  liveNext.set(idx, val)
  if (commit) settleUntil.set(`p_${idx}`, Date.now() + (bleChar ? 1500 : 600))
  pumpLive()
}

function pumpLim() {
  if (limInFlight || !connected() || !limNext) return
  const payload = limNext
  limNext = null
  limInFlight = true
  sendCmd(CMD.SET_LIMITER, payload)
    .catch(() => {})
    .finally(() => {
      limInFlight = false
      const hold = Date.now() + (bleChar ? 1500 : 600)
      settleUntil.set('lim_ceil', hold)
      settleUntil.set('lim_knee', hold)
      if (limNext) pumpLim()
    })
}
function sendLimiter(lim: Limiter, commit = false) {
  if (!connected()) return
  limNext = [lim.on ? 1 : 0, clamp(Math.round(lim.ceil), 50, 100), clamp(Math.round(lim.knee), 0, 100)]
  if (commit) {
    const hold = Date.now() + (bleChar ? 1500 : 600)
    settleUntil.set('lim_ceil', hold)
    settleUntil.set('lim_knee', hold)
  }
  pumpLim()
}

function onSysex(u: Uint8Array) {
  const f = parse(u); if (!f) return
  const st = useStore.getState()
  if (f.cmd === CMD.ACK) {
    const origCmd = f.raw[0], err = f.raw[1] ?? 1, p = pending.get(f.seq)
    if (p) {
      if (origCmd !== p.cmd) { log(`ACK cmd mismatch seq=${f.seq} got=0x${origCmd?.toString(16)} exp=0x${p.cmd.toString(16)}`); return }
      consecutivePollTimeouts = 0
      clearTimeout(p.timer); pending.delete(f.seq); p.resolve({ err, d0: f.raw[2], d1: f.raw[3] })
    }
    if (err) log(`ACK error: ${ERR[err] || err}`)
  } else if (f.cmd === CMD.INFO_DATA && f.raw.length >= 8) {
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    if (!isLocked('state')) live.core[6] = f.raw[6]
    const lim: Limiter = {
      on: f.raw[7] ? 1 : 0,
      ceil: f.raw.length >= 14 ? clamp(f.raw[12], 50, 100) : st.lim.ceil,
      knee: f.raw.length >= 14 ? clamp(f.raw[13], 0, 100) : st.lim.knee,
    }
    const limGr = f.raw.length >= 15 ? clamp(f.raw[14], 0, 100) : st.limGr
    const update: Partial<Store> = { active: f.raw[2] === 127 ? -1 : f.raw[2], channel: f.raw[3], live, limGr }
    if (!isLocked('lim_ceil') && !isLocked('lim_knee')) update.lim = lim
    st.set(update)
  } else if (f.cmd === CMD.LIVE_PARAM && f.raw.length >= 5) {
    const idx = f.raw[0], v = rf32(f.raw, 1)
    if (isLocked(`p_${idx}`)) return /* Authoritative local drag + settle lock! */
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    if (idx < 6) live.core[idx] = v
    else if (idx === 11) live.core[6] = v
    else if (idx >= 6 && idx <= 10) live.ctrls[Math.round(live.core[0]) * 5 + idx - 6] = v
    st.set({ live })
  } else if (f.cmd === CMD.PRESET_DATA) {
    const slot = f.raw[0], ci = f.raw[2]
    if (ci === 0 && f.raw.length >= 164) {
      const rec: Preset = { used: 0, name: '', lim: { ...DEFAULT_LIM }, core: Array(7).fill(0), ctrls: defaultCtrls() }
      rec.used = f.raw[4]
      rec.name = String.fromCharCode(...f.raw.slice(5, 21)).replace(/\0+$/, '')
      rec.lim = { on: f.raw[21] ? 1 : 0, ceil: clamp(f.raw[22], 50, 100), knee: clamp(f.raw[23], 0, 100) }
      let o = 24
      for (let i = 0; i < 7; i++) { rec.core[i] = rf32(f.raw, o); o += 4 }
      for (let i = 0; i < 28; i++) { rec.ctrls[i] = rf32(f.raw, o); o += 4 }
      rxPreset.set(slot, rec)
    } else if (ci === 1 && f.raw.length >= 132) {
      if (!rxPreset.has(slot)) return
      const rec = rxPreset.get(slot)!
      let o = 4
      for (let i = 0; i < 32; i++) { rec.ctrls[28 + i] = rf32(f.raw, o); o += 4 }
      const presets = [...st.presets]; presets[slot] = rec; rxPreset.delete(slot); st.set({ presets })
    }
  } else if (f.cmd === CMD.LIVE_DATA) {
    const ci = f.raw[0]
    if (ci === 0 && f.raw.length >= 146) {
      rxLive = {
        lim: { on: f.raw[3] ? 1 : 0, ceil: clamp(f.raw[4], 50, 100), knee: clamp(f.raw[5], 0, 100) },
        core: [], ctrls: defaultCtrls(),
      }
      let o = 6
      for (let i = 0; i < 7; i++) { rxLive.core[i] = rf32(f.raw, o); o += 4 }
      for (let i = 0; i < 28; i++) { rxLive.ctrls[i] = rf32(f.raw, o); o += 4 }
      st.set({ active: f.raw[2] === 127 ? -1 : f.raw[2] })
    } else if (ci === 1 && f.raw.length >= 130 && rxLive.core) {
      let o = 2
      for (let i = 0; i < 32; i++) { rxLive.ctrls[28 + i] = rf32(f.raw, o); o += 4 }
      const core = [...rxLive.core], ctrls = [...rxLive.ctrls]
      for (let i = 0; i < 6; i++) if (isLocked(`p_${i}`)) core[i] = st.live.core[i]
      if (isLocked('state') || isLocked('p_11')) core[6] = st.live.core[6]
      const cm = clamp(Math.round(core[0]), 0, 11)
      for (let c = 0; c < 5; c++) if (isLocked(`p_${6 + c}`)) ctrls[cm * 5 + c] = st.live.ctrls[cm * 5 + c]
      const update: Partial<Store> = { live: { core, ctrls } }
      if (!isLocked('lim_ceil') && !isLocked('lim_knee')) update.lim = rxLive.lim
      st.set(update)
    }
  }
}

async function readAll() {
  if (!connected()) return
  readingAll = true
  const gap = bleChar ? 320 : 60
  try {
    await sendCmd(CMD.GET_INFO, [])
    await sleep(gap)
    await sendCmd(CMD.READ_LIVE, [])
    await sleep(gap)
    for (let i = 0; i < 12; i++) {
      await sendCmd(CMD.READ_ONE, [i])
      await sleep(gap)
    }
    log('Read All complete')
  } catch {} finally {
    readingAll = false
  }
}

let infoPollTimer: any = null
function startInfoPoll() {
  if (infoPollTimer) clearInterval(infoPollTimer)
  pollPaused = false
  consecutivePollTimeouts = 0
  pollBackoffUntil = 0
  const period = bleChar ? 900 : 800
  infoPollTimer = setInterval(() => {
    if (!connected() || pollPaused || readingAll) return
    if (pending.size > 0 || activeDragKeys.size > 0 || liveInFlight || limInFlight) return
    if (Date.now() < pollBackoffUntil) return
    /* Item 2: Avoid idle BLE GET_INFO flood; poll on BLE only when Limiter is ON (for Hit meter). */
    if (bleChar && !useStore.getState().lim.on) return
    sendCmd(CMD.GET_INFO, []).catch(() => {})
  }, period)
}
function stopInfoPoll() {
  if (infoPollTimer) { clearInterval(infoPollTimer); infoPollTimer = null }
}

async function verify(label: string) {
  verified = false
  stopInfoPoll()
  useStore.getState().set({ status: 'Checking', isConn: false })
  try {
    const a = await sendCmd(CMD.GET_INFO, [], true)
    if (!a || a.err !== 0) throw new Error('No WideSky reply')
    verified = true
    useStore.getState().set({ status: `Connected ${label}`, isConn: true })
    log(`Connected: ${label}`)
    await readAll() /* Auto Read All immediately after guard + verify pass */
    startInfoPoll()
    return true
  } catch {
    verified = false
    useStore.getState().set({ status: 'Disconnected', isConn: false })
    log('No WideSky reply. Connection stopped.')
    return false
  }
}

function clearUsb() { if (midiIn) midiIn.onmidimessage = null; midiIn = null; midiOut = null; clearPending() }
async function connectUsb() {
  const nav: any = navigator
  if (!nav.requestMIDIAccess) { log('Web MIDI unavailable'); return }
  try {
    const access = await nav.requestMIDIAccess({ sysex: true })
    const inputs = [...access.inputs.values()], outputs = [...access.outputs.values()]
    const key = (p: any) => `${p.manufacturer || ''}|${p.name || ''}`
    const groups = new Map<string, { inputs: any[]; outputs: any[] }>()
    for (const p of inputs) { const g = groups.get(key(p)) || { inputs: [], outputs: [] }; g.inputs.push(p); groups.set(key(p), g) }
    for (const p of outputs) { const g = groups.get(key(p)) || { inputs: [], outputs: [] }; g.outputs.push(p); groups.set(key(p), g) }
    const devices: Device[] = []
    for (const g of groups.values()) {
      const n = Math.max(g.inputs.length, g.outputs.length)
      for (let i = 0; i < n; i++) {
        const input = g.inputs[i], output = g.outputs[i]
        if (!input || !output) continue
        devices.push({ id: `${key(input)}|${i}`, label: n > 1 ? `${input.name} ${i + 1}` : input.name, input, output, ambiguous: n > 1 })
      }
    }
    devices.sort((a, b) => Number(/resona/i.test(b.label)) - Number(/resona/i.test(a.label)))
    const st = useStore.getState(), chosen = devices.find((d) => d.id === st.deviceId) || devices[0]
    st.set({ devices, deviceId: chosen?.id || '' })
    if (!chosen) { log('No MIDI device'); return }
    await selectDevice(chosen)
  } catch (e: any) { log(`USB error: ${e.message}`) }
}
async function selectDevice(d: Device) {
  clearUsb(); verified = false; stopInfoPoll()
  if (d.ambiguous) { useStore.getState().set({ status: 'Disconnected', isConn: false }); log('Same-device pairing ambiguous. Connection stopped.'); return }
  midiIn = d.input; midiOut = d.output
  midiIn.onmidimessage = (e: any) => { if (e.data?.[0] === 240) onSysex(e.data) }
  await verify(d.label)
}
async function disconnectBle() {
  stopInfoPoll()
  clearPending()
  bleBuf = []
  if (bleDevice && bleDisconnectHandler) bleDevice.removeEventListener('gattserverdisconnected', bleDisconnectHandler)
  if (bleChar && bleValueHandler) bleChar.removeEventListener?.('characteristicvaluechanged', bleValueHandler)
  try { bleDevice?.gatt?.disconnect() } catch {}
  bleDevice = null; bleChar = null; bleDisconnectHandler = null; bleValueHandler = null
}
async function connectBle() {
  const nav: any = navigator
  if (!nav.bluetooth) { log('Bluetooth unavailable'); return }
  try {
    await disconnectBle(); clearUsb(); verified = false
    const dev = await nav.bluetooth.requestDevice({ filters: [{ services: ['03b80e5a-ede8-4b33-a751-6ce34ec4c700'] }] })
    bleDevice = dev
    bleDisconnectHandler = () => { bleChar = null; verified = false; bleBuf = []; stopInfoPoll(); clearPending(); useStore.getState().set({ status: 'Disconnected', isConn: false }); log('BLE disconnected.') }
    dev.addEventListener('gattserverdisconnected', bleDisconnectHandler)
    const srv = await dev.gatt.connect()
    const svc = await srv.getPrimaryService('03b80e5a-ede8-4b33-a751-6ce34ec4c700')
    const chr = await svc.getCharacteristic('7772e5db-3868-4112-a1a9-f2669d106bf3')
    bleValueHandler = (e: any) => {
      const d = new Uint8Array(e.target.value.buffer)
      for (let i = 1; i < d.length; i++) {
        const b = d[i]
        if (b === 240) bleBuf = [240]
        else if (b === 247 && bleBuf.length) { bleBuf.push(247); onSysex(new Uint8Array(bleBuf)); bleBuf = [] }
        else if (b < 128 && bleBuf.length) bleBuf.push(b)
      }
    }
    chr.addEventListener('characteristicvaluechanged', bleValueHandler)
    await chr.startNotifications()
    bleBuf = []
    bleChar = chr
    await verify(dev.name || 'Resona Box')
  } catch (e: any) { log(`Bluetooth error: ${e.message}`) }
}

async function writePreset(slot: number, rec: Preset, cmd = CMD.WRITE_ONE) {
  const nm = Array(16).fill(0)
  for (let i = 0; i < Math.min(16, rec.name.length); i++) nm[i] = rec.name.charCodeAt(i)
  const c0 = [slot, 12, 0, 2, rec.used ? 1 : 0, ...nm, rec.lim.on ? 1 : 0, clamp(Math.round(rec.lim.ceil), 50, 100), clamp(Math.round(rec.lim.knee), 0, 100)]
  for (const v of rec.core) c0.push(...f32(v))
  for (let i = 0; i < 28; i++) c0.push(...f32(rec.ctrls[i]))
  const a = await sendCmd(cmd, c0); if (!a || a.err) return false
  const c1 = [slot, 12, 1, 2]
  for (let i = 0; i < 32; i++) c1.push(...f32(rec.ctrls[28 + i]))
  const b = await sendCmd(cmd, c1)
  return !!b && b.err === 0
}
const validName = (s: string) => s.length <= 16 && /^[A-Za-z0-9 _\-+]*$/.test(s)

/* Authoritative local-drag Knob — ZERO stutter from in-flight readbacks! */
let activeKnobListener: ((text: string) => void) | null = null
function Knob({ dragKey, label, value, min, max, unit, step = 1, small = false, dimmed = false, tooltip, choices, onChange, onCommit }: {
  dragKey: string; label: string; value: number; min: number; max: number; unit: string
  step?: number; small?: boolean; dimmed?: boolean; tooltip?: string; choices?: { v: number; t: string }[]
  onChange: (v: number) => void; onCommit?: (v: number) => void
}) {
  const start = useRef<{ y: number; n: number; step: number } | null>(null)
  const latestRef = useRef<number>(value)
  const wheelRef = useRef<{ acc: number; lastTs: number; lastStepTs: number }>({ acc: 0, lastTs: 0, lastStepTs: 0 })
  const [dragVal, setDragVal] = useState<number | null>(null)
  const displayVal = dragVal !== null ? dragVal : value

  const idx = choices ? Math.max(0, choices.findIndex((c) => c.v === Math.round(displayVal))) : 0
  const norm = choices ? (choices.length > 1 ? idx / (choices.length - 1) : 0) : clamp((displayVal - min) / (max - min), 0, 1)

  const showActive = (v: number) => { const c = choices?.find((x) => x.v === Math.round(v)); activeKnobListener?.(label + ' ' + (c ? c.t : fmt(v) + unit)) }
  const calcFromNorm = (n: number, stp = step) => {
    n = clamp(n, 0, 1)
    if (choices) return choices[Math.round(n * (choices.length - 1))].v
    return clamp(Math.round((min + n * (max - min)) / stp) * stp, min, max)
  }

  return (
    <div className={`knobWrap${small ? ' small' : ''}${dimmed ? ' dim' : ''}`} title={tooltip}>
      <div
        className="knob"
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={choices ? 0 : min}
        aria-valuemax={choices ? choices.length - 1 : max}
        aria-valuenow={choices ? idx : displayVal}
        aria-valuetext={choices ? choices[idx].t : `${fmt(displayVal)}${unit}`}
        style={{ transform: `rotate(${-135 + norm * 270}deg)` }}
        onKeyDown={(e) => {
          let nv: number | null = null
          if (choices && choices.length > 0) {
            if (e.key === 'ArrowUp' || e.key === 'ArrowRight' || e.key === 'PageUp') nv = choices[clamp(idx + 1, 0, choices.length - 1)].v
            else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft' || e.key === 'PageDown') nv = choices[clamp(idx - 1, 0, choices.length - 1)].v
            else if (e.key === 'Home') nv = choices[0].v
            else if (e.key === 'End') nv = choices[choices.length - 1].v
          } else {
            const kstep = Math.max(step, (max - min) * 0.01)
            if (e.key === 'ArrowUp' || e.key === 'ArrowRight') nv = clamp(displayVal + kstep, min, max)
            else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') nv = clamp(displayVal - kstep, min, max)
            else if (e.key === 'PageUp') nv = clamp(displayVal + kstep * 10, min, max)
            else if (e.key === 'PageDown') nv = clamp(displayVal - kstep * 10, min, max)
            else if (e.key === 'Home') nv = min
            else if (e.key === 'End') nv = max
            if (nv !== null) nv = clamp(Math.round(nv / step) * step, min, max)
          }
          if (nv === null) return
          e.preventDefault()
          if (nv !== displayVal) {
            settleUntil.set(dragKey, Date.now() + (bleChar ? 1500 : 600))
            showActive(nv)
            onChange(nv)
            if (onCommit) onCommit(nv)
          }
        }}
        onPointerDown={(e) => {
          activeDragKeys.add(dragKey)
          start.current = { y: e.clientY, n: norm, step }
          latestRef.current = displayVal
          setDragVal(displayVal)
          showActive(displayVal)
          ;(e.currentTarget as HTMLElement).setPointerCapture(e.pointerId)
        }}
        onPointerMove={(e) => {
          if (!start.current) return
          const nv = calcFromNorm(start.current.n + (start.current.y - e.clientY) / 150, start.current.step)
          latestRef.current = nv
          setDragVal(nv)
          showActive(nv)
          onChange(nv)
        }}
        onPointerUp={() => {
          if (!start.current) return
          start.current = null
          const finalV = latestRef.current
          settleUntil.set(dragKey, Date.now() + 900)
          activeDragKeys.delete(dragKey)
          setDragVal(null)
          if (onCommit) onCommit(finalV)
          else onChange(finalV)
        }}
        onPointerCancel={() => {
          if (!start.current) return
          start.current = null
          const finalV = latestRef.current
          settleUntil.set(dragKey, Date.now() + 900)
          activeDragKeys.delete(dragKey)
          setDragVal(null)
          if (onCommit) onCommit(finalV)
        }}
        onWheel={(e) => {
          e.preventDefault()
          if (choices && choices.length > 0) {
            /* Items 11 & 12: 1 deliberate wheel notch = exact 1 step, no skipping, no wrap-around. */
            const now = Date.now()
            const w = wheelRef.current
            const rawDy = e.deltaMode === 1 ? e.deltaY * 40 : (e.deltaMode === 2 ? e.deltaY * 120 : e.deltaY)
            if (now - w.lastTs > 250 || (w.acc !== 0 && Math.sign(rawDy) !== Math.sign(w.acc))) w.acc = 0
            w.lastTs = now
            w.acc += rawDy
            if (Math.abs(w.acc) < 80 || now - w.lastStepTs < 90) return
            const dir = w.acc < 0 ? 1 : -1
            w.acc = 0
            w.lastStepTs = now
            const nextIdx = clamp(idx + dir, 0, choices.length - 1)
            const nv = choices[nextIdx].v
            if (nv !== displayVal) {
              settleUntil.set(dragKey, now + (bleChar ? 1500 : 600))
              showActive(nv)
              onChange(nv)
              if (onCommit) onCommit(nv)
            }
            return
          }
          const nv = calcFromNorm(norm + (e.deltaY < 0 ? 0.02 : -0.02))
          showActive(nv)
          onChange(nv)
          if (onCommit) onCommit(nv)
        }}
      >
        <span />
      </div>
      <div className="knobLabel">{label}</div>
      <div className="knobValue">{choices ? choices[idx].t : `${fmt(displayVal)}${unit}`}</div>
    </div>
  )
}

function PresetPanel() {
  const st = useStore()
  const [name, setName] = useState(st.presets[0].name)
  const [copySlot, setCopySlot] = useState(0)
  const file = useRef<HTMLInputElement>(null)
  const logRef = useRef<HTMLDivElement>(null)
  const nameEditingRef = useRef(false)
  const prevSelRef = useRef(st.selected)
  useEffect(() => {
    const slotChanged = prevSelRef.current !== st.selected
    prevSelRef.current = st.selected
    if (slotChanged || !nameEditingRef.current) {
      setName(st.presets[st.selected]?.name || '')
    }
  }, [st.selected, st.presets])
  useLayoutEffect(() => {
    const scrollBottom = () => {
      const el = logRef.current
      if (el) el.scrollTop = el.scrollHeight
    }
    scrollBottom()
    const raf = requestAnimationFrame(scrollBottom)
    window.addEventListener('resize', scrollBottom)
    return () => cancelAnimationFrame(raf)
  }, [st.log])

  const chooseAndLoad = async (i: number) => {
    const p = st.presets[i]
    st.set({ selected: i, active: i, live: { core: [...p.core], ctrls: [...p.ctrls] }, lim: { ...p.lim } })
    if (connected()) {
      await sendCmd(CMD.LOAD_PRESET, [i]).catch(() => null)
      log(`Loaded preset ${i + 1}`)
    }
  }
  const save = async () => {
    const presets = [...st.presets]
    presets[st.selected] = { used: 1, name: presets[st.selected].name, lim: { ...st.lim }, core: [...st.live.core], ctrls: [...st.live.ctrls] }
    if (!connected()) { st.set({ presets }); return }
    try {
      if (!(await writePreset(st.selected, presets[st.selected]))) { log(`Save failed slot ${st.selected + 1}`); return }
      st.set({ presets })
      await sendCmd(CMD.READ_ONE, [st.selected]).catch(() => {})
      log(`Saved slot ${st.selected + 1}`)
    } catch { log(`Save failed slot ${st.selected + 1}`) }
  }
  const rename = async () => {
    if (!validName(name)) { showNotice('Invalid name'); return }
    const presets = [...st.presets]; presets[st.selected] = { ...presets[st.selected], name }
    if (!connected()) { st.set({ presets }); return }
    try {
      const a = await sendCmd(CMD.RENAME, [st.selected, name.length, ...[...name].map((c) => c.charCodeAt(0))])
      if (!a || a.err !== 0) { log(`Rename failed slot ${st.selected + 1}`); return }
      st.set({ presets })
      await sendCmd(CMD.READ_ONE, [st.selected]).catch(() => {})
    } catch { log(`Rename failed slot ${st.selected + 1}`) }
  }
  const del = async () => {
    const presets = [...st.presets]; presets[st.selected] = { ...presets[st.selected], used: 0, name: '' }
    if (!connected()) { st.set({ presets }); return }
    try {
      const a = await sendCmd(CMD.DELETE, [st.selected])
      if (!a || a.err !== 0) { log(`Delete failed slot ${st.selected + 1}`); return }
      st.set({ presets })
    } catch { log(`Delete failed slot ${st.selected + 1}`) }
  }
  const copy = async () => {
    const presets = [...st.presets]; presets[copySlot] = JSON.parse(JSON.stringify(presets[st.selected]))
    if (!connected()) { st.set({ presets }); return }
    try {
      const a = await sendCmd(CMD.COPY_PRESET, [st.selected, copySlot])
      if (!a || a.err !== 0) { log(`Copy failed slot ${copySlot + 1}`); return }
      st.set({ presets })
      await sendCmd(CMD.READ_ONE, [copySlot]).catch(() => {})
    } catch { log(`Copy failed slot ${copySlot + 1}`) }
  }
  const changeChannel = async (ch: number) => {
    st.set({ channel: ch })
    if (connected()) {
      await sendCmd(CMD.SET_MIDI_CH, [ch]).catch(() => {})
      await sendCmd(CMD.GET_INFO, []).catch(() => {})
      log(`MIDI channel set to ${ch === 0 ? 'All' : ch}`)
    }
  }
  const toggleLim = () => {
    const next = { ...st.lim, on: st.lim.on ? 0 : 1 }
    st.set({ lim: next })
    sendLimiter(next, true)
  }
  const setLimCeil = (v: number, commit = false) => {
    const next = { ...st.lim, ceil: v }
    st.set({ lim: next })
    sendLimiter(next, commit)
  }
  const setLimKnee = (v: number, commit = false) => {
    const next = { ...st.lim, knee: v }
    st.set({ lim: next })
    sendLimiter(next, commit)
  }
  const exp = () => {
    const lines = [
      'WIDESKY_BACKUP_BEGIN',
      'version=2',
      'count=12',
      ...st.presets.map((p, i) => `preset=${i + 1}|used=${p.used ? 1 : 0}|name=${p.name}|lim=${p.lim.on ? 1 : 0},${p.lim.ceil},${p.lim.knee}|core=${p.core.map(fmt).join(',')}|ctrls=${p.ctrls.map(fmt).join(',')}`),
      'WIDESKY_BACKUP_END',
    ]
    const url = URL.createObjectURL(new Blob([lines.join('\n') + '\n'], { type: 'text/plain' }))
    const a = document.createElement('a')
    a.href = url
    a.download = 'widesky-backup-v2.txt'
    a.click()
    setTimeout(() => URL.revokeObjectURL(url), 1000)
    log('Export complete')
  }
  const imp = async (text: string) => {
    const lines = text.split(/\r?\n/).map((s) => s.trim()).filter(Boolean)
    if (lines[0] !== 'WIDESKY_BACKUP_BEGIN' || lines.at(-1) !== 'WIDESKY_BACKUP_END') { showNotice('Backup rejected'); return }
    const ver = Number(lines.find((l) => l.startsWith('version='))?.split('=')[1])
    const cnt = Number(lines.find((l) => l.startsWith('count='))?.split('=')[1])
    if (!Number.isInteger(ver) || ver > 2 || (ver >= 1 && cnt !== 12)) { showNotice('Backup rejected'); return }
    let fill = 12, drop = 0, clampCount = 0, replace = 0
    const parsed = Array.from({ length: 12 }, (_, i) => factory(i))
    for (const l of lines.filter((x) => x.startsWith('preset='))) {
      const kv: any = {}
      for (const part of l.split('|')) { const e = part.indexOf('='); kv[part.slice(0, e)] = part.slice(e + 1) }
      const slot = Number(kv.preset) - 1
      if (!Number.isInteger(slot) || slot < 0 || slot > 11) { drop++; continue }
      if (!validName(kv.name || '')) { showNotice('Backup rejected'); return }
      let core = (kv.core || '').split(',').map(Number)
      const ctrls = (kv.ctrls || '').split(',').map(Number)
      if (core.length !== 7 || core.some((v: number) => !Number.isFinite(v))) {
        if (ver < 2) { core = [...factory(slot).core]; clampCount++ }
        else { showNotice('Backup rejected'); return }
      }
      if (ver >= 1 && (ctrls.length !== 60 || ctrls.some((v: number) => !Number.isFinite(v)))) { showNotice('Backup rejected'); return }
      const m = clamp(Math.round(core[0]), 0, 11); if (m !== core[0]) clampCount++; core[0] = m
      const ms = MACHINES[m]
      if (core[1] < ms.min || core[1] > ms.max) { if (ver < 2) { core[1] = clamp(core[1], ms.min, ms.max); clampCount++ } else { showNotice('Backup rejected'); return } }
      let stVal = Math.round(core[6])
      if (stVal < 0 || stVal > 7) { if (ver < 2) { stVal &= 7; clampCount++ } else { showNotice('Backup rejected'); return } }
      if ((stVal & 1) === 0 && (stVal & 6) !== 0) { stVal = 0; clampCount++ }
      else if ((stVal & 2) !== 0 && (stVal & 4) !== 0) { stVal = 3; clampCount++ }
      core[6] = stVal
      let lim: Limiter = { ...DEFAULT_LIM }
      if (kv.lim) {
        const lp = kv.lim.split(',').map(Number)
        if (lp.length === 3 && lp.every((v: number) => Number.isFinite(v))) {
          lim = { on: lp[0] ? 1 : 0, ceil: clamp(Math.round(lp[1]), 50, 100), knee: clamp(Math.round(lp[2]), 0, 100) }
        } else { fill += 3 }
      } else {
        fill += 3
      }
      const c = defaultCtrls()
      for (let i = 0; i < Math.min(60, ctrls.length); i++) c[i] = Number.isFinite(ctrls[i]) ? ctrls[i] : c[i]
      if (ctrls.length < 60) fill += 60 - ctrls.length
      parsed[slot] = { used: kv.used === '1' ? 1 : 0, name: kv.name, lim, core, ctrls: c }
      fill--; replace++
    }
    if (ver < 2 && !(await askConfirm(`Converted v${ver} to v2: fill=${fill}, drop=${drop}, clamp=${clampCount}, replace=${replace}`))) return
    if (connected()) {
      for (let i = 0; i < 12; i++) {
        let ok = false
        try { ok = await writePreset(i, parsed[i], CMD.WRITE_ALL) } catch { ok = false }
        if (!ok) {
          log(`Restore stopped slot ${i + 1}`)
          if (i > 0) await readAll()
          return
        }
      }
      st.set({ presets: parsed })
      log('Restore complete')
    } else {
      st.set({ presets: parsed })
      log('Backup validated')
    }
  }

  return (
    <section className="presets">
      <select value={st.deviceId} onChange={async (e) => { const d = st.devices.find((x) => x.id === e.target.value); st.set({ deviceId: e.target.value }); if (d) await selectDevice(d) }}>
        {st.devices.length ? st.devices.map((d) => <option key={d.id} value={d.id}>{d.label}</option>) : <option value="">Resona Box</option>}
      </select>
      <div className="presetActions">
        <button onClick={connectUsb}>Connect USB</button>
        <button onClick={connectBle}>Connect Bluetooth</button>
      </div>
      <div className={`statusPad${st.isConn ? ' connected' : ''}`} role="status" aria-live="polite">{st.status}</div>

      <select value={st.selected} onChange={(e) => chooseAndLoad(Number(e.target.value))}>
        {st.presets.map((p, i) => <option key={i} value={i}>{String(i + 1).padStart(2, '0')} {p.used ? p.name : 'Empty'}{i === st.active ? ' *' : ''}</option>)}
      </select>
      <div className="presetActions">
        <button onClick={save}>Save</button>
        <button className="danger" onClick={del}>Delete</button>
      </div>
      <div className="nameRow">
        <input value={name} maxLength={16} onFocus={() => { nameEditingRef.current = true }} onBlur={() => { nameEditingRef.current = false }} onChange={(e) => setName(e.target.value)} />
        <button onClick={rename}>Rename</button>
      </div>
      <div className="presetActions">
        <button onClick={copy}>Copy to slot</button>
        <select value={copySlot} onChange={(e) => setCopySlot(Number(e.target.value))}>
          {st.presets.map((_, i) => <option key={i} value={i}>Slot {i + 1}</option>)}
        </select>
      </div>

      <div className="panelTitle">Limiter</div>
      <div className="limiterRow">
        <button className={st.lim.on ? 'on' : ''} onClick={toggleLim}>{st.lim.on ? 'ON' : 'OFF'}</button>
        <Knob dragKey="lim_ceil" label="Ceiling" value={st.lim.ceil} min={50} max={100} unit="%" small onChange={(v) => setLimCeil(v, false)} onCommit={(v) => setLimCeil(v, true)} />
        <Knob dragKey="lim_knee" label="Knee" value={st.lim.knee} min={0} max={100} unit="%" small onChange={(v) => setLimKnee(v, false)} onCommit={(v) => setLimKnee(v, true)} />
        <div className="hitMeter">
          <span className="hitLabel">Hit</span>
          <div className="hitTrack"><div className="hitFill" style={{ width: `${clamp(st.limGr, 0, 100)}%` }} /></div>
          <span className="hitPct">{st.limGr}%</span>
        </div>
      </div>

      <div className="panelTitle">Global Pedal MIDI Channel</div>
      <select value={st.channel} onChange={(e) => changeChannel(Number(e.target.value))}>
        <option value={0}>All</option>
        {Array.from({ length: 16 }, (_, i) => <option key={i + 1} value={i + 1}>Channel {i + 1}</option>)}
      </select>

      <div className="panelTitle">Backup and Restore</div>
      <div className="presetActions">
        <button onClick={exp}>Export Backup</button>
        <button onClick={() => file.current?.click()}>Import Backup</button>
      </div>
      <input ref={file} type="file" accept=".txt" hidden onChange={async (e) => { const f = e.target.files?.[0]; if (f) await imp(await f.text()); e.target.value = '' }} />
      <div ref={logRef} className="logBox">{st.log.map((line, i) => <div key={i} className="logLine">{line}</div>)}</div>
    </section>
  )
}

export default function App() {
  const st = useStore()
  const m = clamp(Math.round(st.live.core[0]), 0, 11)
  const ms = MACHINES[m]
  const state = Math.round(st.live.core[6]) & 7

  const setCore = (i: number, v: number, commit = false) => {
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    live.core[i] = v
    st.set({ live })
    sendLive(i, v, commit)
  }
  const setCtrl = (c: number, v: number, commit = false) => {
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    live.ctrls[m * 5 + c] = v
    st.set({ live })
    sendLive(6 + c, v, commit)
  }
  const setMachine = (n: number) => {
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    live.core[0] = n
    live.core[1] = clamp(live.core[1], MACHINES[n].min, MACHINES[n].max)
    live.core[2] = MACHINES[n].facPre
    st.set({ live })
    sendLive(0, n, true)
  }
  const [activeKnob, setActiveKnob] = useState('')
  useEffect(() => { activeKnobListener = setActiveKnob; return () => { activeKnobListener = null } }, [])
  const setState = async (v: number) => {
    const norm = (v & 1) === 0 ? 0 : ((v & 2) ? 3 : ((v & 4) ? 5 : 1))
    const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
    live.core[6] = norm
    settleUntil.set('state', Date.now() + 900)
    st.set({ live })
    if (connected()) await sendCmd(CMD.SET_STATE, [norm]).catch(() => {})
  }

  return (
    <main>
      <section className="pedal">
        <div className="topRow">
          <div className="display">
            <div className="machineName">{ms.name.toUpperCase()}</div>
            <div className="decayReadout">{activeKnob || ('Decay ' + fmt(st.live.core[1]) + ' ms')}</div>
          </div>
          <Knob dragKey="p_1" label="Decay" value={st.live.core[1]} min={ms.min} max={ms.max} unit=" ms" step={ms.max <= 2000 ? 10 : 50} onChange={(v) => setCore(1, v, false)} onCommit={(v) => setCore(1, v, true)} />
          <Knob dragKey="p_2" label="Pre-delay" value={st.live.core[2]} min={0} max={1500} unit=" ms" onChange={(v) => setCore(2, v, false)} onCommit={(v) => setCore(2, v, true)} />
          <Knob dragKey="p_3" label="Mix" value={st.live.core[3]} min={0} max={100} unit="%" onChange={(v) => setCore(3, v, false)} onCommit={(v) => setCore(3, v, true)} />
        </div>
        <div className="midRow">
          <div className="typeBox">
            <div className="typeGrid">
              {MACHINES.map((x, i) => <button key={x.name} className={i === m ? 'on' : ''} onClick={() => setMachine(i)}>{x.name}</button>)}
            </div>
            <div className="typeLabel">TYPE</div>
          </div>
          <div className="brand">WideSky</div>
          <Knob dragKey="p_4" label="Tone" value={st.live.core[4]} min={0} max={100} unit="%" onChange={(v) => setCore(4, v, false)} onCommit={(v) => setCore(4, v, true)} />
          <Knob dragKey="p_5" label="Modulation" value={st.live.core[5]} min={0} max={100} unit="%" dimmed={!!ms.modFixed} onChange={(v) => setCore(5, v, false)} onCommit={(v) => setCore(5, v, true)} />
        </div>
        <div className="ctrlRow">
          {ms.ctrls.map((c, i) => {
            const choices = c[4] === 'st' ? [-12, -7, -5, -3, 0, 3, 5, 7, 12].map((v) => ({ v, t: `${v > 0 ? '+' : ''}${v} st` }))
              : c[4] === 'nl' ? ['Gated', 'Reverse', 'Swell'].map((t, v) => ({ v, t }))
              : c[4] === 'int' ? [2, 3, 4].map((v) => ({ v, t: `${v} heads` }))
              : undefined
            return <Knob key={`${m}_${c[0]}`} dragKey={`p_${6 + i}`} label={c[0]} value={st.live.ctrls[m * 5 + i]} min={c[1]} max={c[2]} unit={c[4]} tooltip={CTRL_TOOLTIPS[m]?.[i]} choices={choices} onChange={(v) => setCtrl(i, v, false)} onCommit={(v) => setCtrl(i, v, true)} />
          })}
        </div>
        <div className="footRow">
          <div className="footUnit">
            <span className={`led${state & 1 ? ' on-a' : ''}`} />
            <button className={`foot${state & 1 ? ' on-a' : ''}`} onClick={() => setState(state & 1 ? 0 : 1)}>A</button>
            <span className="footLabel">Reverb</span>
          </div>
          <div className="footUnit">
            <span className={`led${state & 2 ? ' on-b' : ''}`} />
            <button className={`foot${state & 2 ? ' on-b' : ''}`} onClick={() => { if (state & 1) setState(state & 2 ? 1 : 3) }}>B</button>
            <span className="footLabel">Freeze</span>
          </div>
          <div className="footUnit">
            <span className={`led${state & 4 ? ' on-c' : ''}`} />
            <button className={`foot${state & 4 ? ' on-c' : ''}`} onClick={() => { if (state & 1) setState(state & 4 ? 1 : 5) }}>C</button>
            <span className="footLabel">Infinite</span>
          </div>
        </div>
      </section>
      <PresetPanel />
      {st.confirmPrompt && (
        <div className="noticeOverlay" role="alertdialog" aria-modal="true">
          <div className="noticeCard">
            <div className="noticeMsg">{st.confirmPrompt.msg}</div>
            <div className="noticeActions">
              <button onClick={() => { const p = st.confirmPrompt; st.set({ confirmPrompt: null }); p?.resolve(false) }}>Cancel</button>
              <button className="on" onClick={() => { const p = st.confirmPrompt; st.set({ confirmPrompt: null }); p?.resolve(true) }}>Continue</button>
            </div>
          </div>
        </div>
      )}
      {!st.confirmPrompt && st.notice && (
        <div className="noticeOverlay" role="alert">
          <div className="noticeCard">
            <div className="noticeMsg">{st.notice}</div>
            <div className="noticeActions">
              <button className="on" onClick={() => st.set({ notice: null })}>OK</button>
            </div>
          </div>
        </div>
      )}
    </main>
  )
}
