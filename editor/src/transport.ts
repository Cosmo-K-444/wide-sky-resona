import { CMD, DEFAULT_LIM, Device, ERR, LEARN_EVENT_STATUS, LEARN_KIND, LEARN_NONE, Limiter, MidiLearnTable, Preset, clamp, decodeMidiLearn, defaultCtrls, defaultMidiLearn, encodeMidiLearn, f32, frame, parse, rf32, sleep } from './protocol'
import { Store, log, useStore } from './store'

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
export const activeDragKeys = new Set<string>() /* Authoritative local drag guard */
export const settleUntil = new Map<string, number>() /* Post-release echo settle lock (Item 4) */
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

export const connected = () => verified && !!(midiOut || bleChar)
function enqueue<T>(fn: () => Promise<T>): Promise<T> {
  const run = queue.then(fn, fn)
  queue = run.catch(() => {})
  return run
}
let bleChunkDelayMs = 15
export const getBleChunkDelayMs = () => bleChunkDelayMs
export const setBleChunkDelayMs = (ms: number) => { bleChunkDelayMs = clamp(Math.round(ms), 0, 100) }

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
      if (i + 1 < pkts.length && bleChunkDelayMs > 0) await sleep(bleChunkDelayMs)
    }
  } else if (midiOut) {
    midiOut.send(fr)
  } else throw new Error('Not connected')
}
export function sendCmd(cmd: number, raw: number[], allowUnverified = false): Promise<any> {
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
export function sendLive(idx: number, val: number, commit = false) {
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
export function sendLimiter(lim: Limiter, commit = false) {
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
  const f = parse(u, () => log('Checksum mismatch')); if (!f) return
  const st = useStore.getState()
  if (f.cmd === CMD.ACK) {
    const origCmd = f.raw[0], err = f.raw[1] ?? 1, p = pending.get(f.seq)
    if (origCmd === CMD.LIVE_PARAM && err === 0 && f.raw.length >= 8) {
      const idx = f.raw[2], v = rf32(f.raw, 4)
      if (!isLocked(`p_${idx}`)) {
        const live = { core: [...st.live.core], ctrls: [...st.live.ctrls] }
        if (idx < 6) live.core[idx] = v
        else if (idx === 11) live.core[6] = v
        else if (idx >= 6 && idx <= 10) live.ctrls[Math.round(live.core[0]) * 5 + idx - 6] = v
        st.set({ live })
      }
    }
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
    const inLvl = f.raw.length >= 11 ? clamp(f.raw[9], 0, 9) : st.inLvl
    const outLvl = f.raw.length >= 11 ? clamp(f.raw[10], 0, 9) : st.outLvl
    const update: Partial<Store> = { active: f.raw[2] === 127 ? -1 : f.raw[2], channel: f.raw[3], live, inLvl, outLvl }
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
  } else if (f.cmd === CMD.LEARN_DATA && f.raw.length >= 80) {
    st.set({ midiLearn: decodeMidiLearn(f.raw) })
  } else if (f.cmd === CMD.LEARN_EVENT && f.raw.length >= 6) {
    const [status, kind, idx, slot, isPc, num] = f.raw
    if (status === LEARN_EVENT_STATUS.WAITING) {
      st.set({ learnWait: { kind, idx, slot, route: 'direct' } })
    } else if (status === LEARN_EVENT_STATUS.CAPTURED) {
      st.set({ learnWait: null })
      log(`MIDI Learn captured ${isPc ? 'PC' : 'CC'} ${num}`)
    } else {
      st.set({ learnWait: null })
      log('MIDI Learn cancelled')
    }
  }
}

export async function readAll() {
  if (!connected()) return
  readingAll = true
  const gap = bleChar ? 40 : 10
  try {
    await sendCmd(CMD.GET_INFO, [])
    await sleep(gap)
    await sendCmd(CMD.READ_LIVE, [])
    await sleep(gap)
    for (let i = 0; i < 12; i++) {
      await sendCmd(CMD.READ_ONE, [i])
      await sleep(gap)
    }
    await sendCmd(CMD.GET_LEARN, []).catch(() => null)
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
  const period = bleChar ? 900 : 350
  infoPollTimer = setInterval(() => {
    if (!connected() || pollPaused || readingAll) return
    if (pending.size > 0 || activeDragKeys.size > 0 || liveInFlight || limInFlight) return
    if (Date.now() < pollBackoffUntil) return
    /* Keep idle BLE quiet (known FW 1.06 29 s BLE issue); USB polls smoothly for IN/OUT meters. */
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
export async function connectUsb() {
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
export async function selectDevice(d: Device) {
  clearUsb(); verified = false; stopInfoPoll()
  if (d.ambiguous) { useStore.getState().set({ status: 'Disconnected', isConn: false }); log('Same-device pairing ambiguous. Connection stopped.'); return }
  midiIn = d.input; midiOut = d.output
  midiIn.onmidimessage = (e: any) => { if (e.data?.[0] === 240) onSysex(e.data) }
  await verify(d.label)
}
export async function disconnectBle() {
  stopInfoPoll()
  clearPending()
  bleBuf = []
  if (bleDevice && bleDisconnectHandler) bleDevice.removeEventListener('gattserverdisconnected', bleDisconnectHandler)
  if (bleChar && bleValueHandler) bleChar.removeEventListener?.('characteristicvaluechanged', bleValueHandler)
  try { bleDevice?.gatt?.disconnect() } catch {}
  bleDevice = null; bleChar = null; bleDisconnectHandler = null; bleValueHandler = null
}
export async function disconnect() {
  await disconnectBle()
  clearUsb()
  verified = false
  useStore.getState().set({ status: 'Disconnected', isConn: false, inLvl: 0, outLvl: 0 })
  log('Disconnected')
}
export async function connectBle() {
  const nav: any = navigator
  if (!nav.bluetooth) { log('Bluetooth unavailable'); return }
  try {
    await disconnectBle(); clearUsb(); verified = false
    const dev = await nav.bluetooth.requestDevice({ filters: [{ services: ['03b80e5a-ede8-4b33-a751-6ce34ec4c700'] }] })
    bleDevice = dev
    bleDisconnectHandler = () => { bleChar = null; verified = false; bleBuf = []; stopInfoPoll(); clearPending(); useStore.getState().set({ status: 'Disconnected', isConn: false, inLvl: 0, outLvl: 0 }); log('BLE disconnected.') }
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

export async function writePreset(slot: number, rec: Preset, cmd = CMD.WRITE_ONE) {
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

export const isBle = () => !!bleChar

/* ---- MIDI Learn Commands & Phone Middleman Controller Forwarding --------- */
export async function saveMidiLearn(table: MidiLearnTable) {
  useStore.getState().set({ midiLearn: table })
  if (!connected()) return true
  try {
    const a = await sendCmd(CMD.SET_LEARN, encodeMidiLearn(table))
    return !!a && a.err === 0
  } catch { return false }
}

export async function startLearn(kind: number, idx: number, slot: number, route: 'direct' | 'middleman') {
  const st = useStore.getState()
  if (st.learnWait) await cancelLearn()
  if (route === 'middleman') {
    if (!st.ctrlConn) { log('Connect MIDI controller first'); return }
    st.set({ learnWait: { kind, idx, slot, route: 'middleman' } })
    log('Middleman Learn waiting...')
    return
  }
  if (!connected()) { log('Connect Resona Box first'); return }
  const a = await sendCmd(CMD.START_LEARN, [kind, idx, slot]).catch(() => null)
  if (a && a.err === 0) {
    st.set({ learnWait: { kind, idx, slot, route: 'direct' } })
    log('Pedal Learn waiting...')
  }
}

export async function cancelLearn() {
  const st = useStore.getState()
  const w = st.learnWait
  st.set({ learnWait: null })
  if (w?.route === 'direct' && connected()) {
    await sendCmd(CMD.CANCEL_LEARN, []).catch(() => {})
  }
}

export async function clearLearnOne(kind: number, idx: number) {
  const st = useStore.getState()
  const next: MidiLearnTable = {
    targets: st.midiLearn.targets.map((x) => ({ ...x })),
    presetPc: [...st.midiLearn.presetPc],
    direct: st.midiLearn.direct.map((x) => ({ ...x })),
  }
  if (kind === LEARN_KIND.CC_TARGET && idx < 20) next.targets[idx].cc = LEARN_NONE
  else if (kind === LEARN_KIND.PRESET_PC && idx < 12) next.presetPc[idx] = LEARN_NONE
  else if (kind === LEARN_KIND.DIRECT && idx < 12) next.direct[idx] = { used: false, slot: idx, mapped: false, isPc: false, num: LEARN_NONE }
  st.set({ midiLearn: next })
  if (connected()) {
    await sendCmd(CMD.CLEAR_LEARN, [kind, idx]).catch(() => {})
  }
}

export async function resetLearnAll() {
  const next = defaultMidiLearn()
  useStore.getState().set({ midiLearn: next, learnWait: null })
  if (connected()) {
    await sendCmd(CMD.RESET_LEARN, []).catch(() => {})
  }
  log('MIDI Learn reset')
}

async function forwardChannelMidiToResona(bytes: number[]) {
  if (!connected() || bytes.length < 2) return
  const st = useStore.getState()
  const out = [...bytes]
  if (st.channel >= 1 && st.channel <= 16) {
    out[0] = (out[0] & 0xF0) | ((st.channel - 1) & 0x0F)
  }
  try {
    if (bleChar) {
      await bleChar.writeValueWithoutResponse(new Uint8Array([0x80, 0x80, ...out]))
    } else if (midiOut) {
      midiOut.send(new Uint8Array(out))
    }
  } catch {}
}

function handleMiddlemanMidi(bytes: number[]) {
  if (bytes.length < 2) return
  const status = bytes[0] & 0xF0
  const isCc = status === 0xB0 && bytes.length >= 3
  const isPc = status === 0xC0 && bytes.length >= 2
  if (!isCc && !isPc) return

  const st = useStore.getState()
  const w = st.learnWait
  if (w && w.route === 'middleman') {
    const next: MidiLearnTable = {
      targets: st.midiLearn.targets.map((x) => ({ ...x })),
      presetPc: [...st.midiLearn.presetPc],
      direct: st.midiLearn.direct.map((x) => ({ ...x })),
    }
    let captured = false
    const num = bytes[1] & 0x7F
    if (w.kind === LEARN_KIND.CC_TARGET && isCc && w.idx < 20) {
      next.targets[w.idx].cc = num
      captured = true
    } else if (w.kind === LEARN_KIND.PRESET_PC && isPc && w.idx < 12) {
      next.presetPc[w.idx] = num
      captured = true
    } else if (w.kind === LEARN_KIND.DIRECT && w.idx < 12 && w.slot >= 0 && w.slot <= 11) {
      next.direct[w.idx] = { used: true, slot: w.slot, mapped: true, isPc, num }
      captured = true
    }
    if (captured) {
      st.set({ learnWait: null })
      log(`Middleman captured ${isPc ? 'PC' : 'CC'} ${num}`)
      void saveMidiLearn(next)
    }
    return
  }
  void forwardChannelMidiToResona(isCc ? [bytes[0], bytes[1] & 0x7F, bytes[2] & 0x7F] : [bytes[0], bytes[1] & 0x7F])
}

let ctrlMidiIn: any = null
let ctrlBleDevice: any = null
let ctrlBleChar: any = null
let ctrlBleDiscHandler: any = null
let ctrlBleValHandler: any = null

function parseBleMidiChannelMessages(pkt: Uint8Array) {
  if (pkt.length < 3 || (pkt[0] & 0x80) === 0) return
  let i = 1
  let running = 0
  while (i < pkt.length) {
    if ((pkt[i] & 0x80) !== 0) {
      i++ /* timestamp byte */
      if (i >= pkt.length) break
      if ((pkt[i] & 0x80) !== 0) {
        running = pkt[i++]
      }
    }
    if (running === 0xF0) break /* ignore SysEx from controller */
    const st = running & 0xF0
    if (st === 0xC0 || st === 0xD0) {
      if (i < pkt.length && pkt[i] < 128) handleMiddlemanMidi([running, pkt[i++]])
      else break
    } else if (st === 0x80 || st === 0x90 || st === 0xA0 || st === 0xB0 || st === 0xE0) {
      if (i + 1 < pkt.length && pkt[i] < 128 && pkt[i + 1] < 128) {
        const d1 = pkt[i++], d2 = pkt[i++]
        handleMiddlemanMidi([running, d1, d2])
      } else break
    } else {
      i++
    }
  }
}

export async function disconnectCtrl() {
  if (ctrlMidiIn) { ctrlMidiIn.onmidimessage = null; ctrlMidiIn = null }
  if (ctrlBleDevice && ctrlBleDiscHandler) ctrlBleDevice.removeEventListener('gattserverdisconnected', ctrlBleDiscHandler)
  if (ctrlBleChar && ctrlBleValHandler) ctrlBleChar.removeEventListener?.('characteristicvaluechanged', ctrlBleValHandler)
  try { ctrlBleDevice?.gatt?.disconnect() } catch {}
  ctrlBleDevice = null; ctrlBleChar = null; ctrlBleDiscHandler = null; ctrlBleValHandler = null
  const st = useStore.getState()
  if (st.learnWait?.route === 'middleman') st.set({ learnWait: null })
  st.set({ ctrlStatus: 'Disconnected', ctrlConn: false })
}

export async function connectCtrlUsb() {
  const nav: any = navigator
  if (!nav.requestMIDIAccess) { log('Web MIDI unavailable'); return }
  try {
    await disconnectCtrl()
    const access = await nav.requestMIDIAccess({ sysex: false })
    const inputs = [...access.inputs.values()].filter((p: any) => p !== midiIn)
    const chosen = inputs.find((p: any) => !/resona/i.test(p.name || '')) || inputs[0]
    if (!chosen) { log('No external MIDI controller found'); return }
    ctrlMidiIn = chosen
    ctrlMidiIn.onmidimessage = (e: any) => { if (e.data) handleMiddlemanMidi([...e.data]) }
    useStore.getState().set({ ctrlStatus: `USB: ${chosen.name || 'Controller'}`, ctrlConn: true })
    log(`Controller USB: ${chosen.name || 'Controller'}`)
  } catch (e: any) { log(`Controller USB error: ${e.message}`) }
}

export async function connectCtrlBle() {
  const nav: any = navigator
  if (!nav.bluetooth) { log('Bluetooth unavailable'); return }
  try {
    await disconnectCtrl()
    const dev = await nav.bluetooth.requestDevice({ filters: [{ services: ['03b80e5a-ede8-4b33-a751-6ce34ec4c700'] }] })
    ctrlBleDevice = dev
    ctrlBleDiscHandler = () => {
      ctrlBleChar = null
      const st = useStore.getState()
      if (st.learnWait?.route === 'middleman') st.set({ learnWait: null })
      st.set({ ctrlStatus: 'Disconnected', ctrlConn: false })
      log('Controller BLE disconnected.')
    }
    dev.addEventListener('gattserverdisconnected', ctrlBleDiscHandler)
    const srv = await dev.gatt.connect()
    const svc = await srv.getPrimaryService('03b80e5a-ede8-4b33-a751-6ce34ec4c700')
    const chr = await svc.getCharacteristic('7772e5db-3868-4112-a1a9-f2669d106bf3')
    ctrlBleValHandler = (e: any) => parseBleMidiChannelMessages(new Uint8Array(e.target.value.buffer))
    chr.addEventListener('characteristicvaluechanged', ctrlBleValHandler)
    await chr.startNotifications()
    ctrlBleChar = chr
    useStore.getState().set({ ctrlStatus: `BLE: ${dev.name || 'Controller'}`, ctrlConn: true })
    log(`Controller BLE: ${dev.name || 'Controller'}`)
  } catch (e: any) { log(`Controller BLE error: ${e.message}`) }
}
