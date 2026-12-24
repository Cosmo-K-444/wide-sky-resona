import { useEffect, useLayoutEffect, useRef, useState } from 'react'
import { CMD, DEFAULT_LIM, Limiter, MACHINES, clamp, defaultCtrls, defaultMidiLearn, factory, fmt, parseLearnBackup, serializeLearnBackup, validName } from '../protocol'
import { askConfirm, log, showNotice, useStore } from '../store'
import { connectBle, connectUsb, connected, disconnect, readAll, saveMidiLearn, selectDevice, sendCmd, sendLimiter, writePreset } from '../transport'
import { Knob } from './Knob'

export function PresetPanel() {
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
      'version=3',
      'count=12',
      ...st.presets.map((p, i) => `preset=${i + 1}|used=${p.used ? 1 : 0}|name=${p.name}|lim=${p.lim.on ? 1 : 0},${p.lim.ceil},${p.lim.knee}|core=${p.core.map(fmt).join(',')}|ctrls=${p.ctrls.map(fmt).join(',')}`),
      serializeLearnBackup(st.midiLearn),
      'WIDESKY_BACKUP_END',
    ]
    const url = URL.createObjectURL(new Blob([lines.join('\n') + '\n'], { type: 'text/plain' }))
    const a = document.createElement('a')
    a.href = url
    a.download = 'widesky-backup-v3.txt'
    a.click()
    setTimeout(() => URL.revokeObjectURL(url), 1000)
    log('Export complete')
  }
  const imp = async (text: string) => {
    const lines = text.split(/\r?\n/).map((s) => s.trim()).filter(Boolean)
    if (lines[0] !== 'WIDESKY_BACKUP_BEGIN' || lines.at(-1) !== 'WIDESKY_BACKUP_END') { showNotice('Backup rejected'); return }
    const ver = Number(lines.find((l) => l.startsWith('version='))?.split('=')[1])
    const cnt = Number(lines.find((l) => l.startsWith('count='))?.split('=')[1])
    if (!Number.isInteger(ver) || ver < 1 || ver > 3 || cnt !== 12) { showNotice('Backup rejected'); return }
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
      if (ctrls.length !== 60 || ctrls.some((v: number) => !Number.isFinite(v))) { showNotice('Backup rejected'); return }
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
    const learnLine = lines.find((l) => l.startsWith('learn='))
    let parsedLearn = defaultMidiLearn()
    if (ver === 3) {
      if (learnLine) {
        const dec = parseLearnBackup(learnLine)
        if (!dec) { showNotice('Backup rejected'); return }
        parsedLearn = dec
      }
    } else {
      fill += 1
      if (!(await askConfirm(`Converted v${ver} to v3: fill=${fill}, drop=${drop}, clamp=${clampCount}, replace=${replace}`))) return
    }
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
      if (ver === 3 && learnLine) {
        const lok = await saveMidiLearn(parsedLearn)
        if (!lok) { log('MIDI Learn restore failed'); return }
      }
      st.set({ presets: parsed, ...(ver === 3 ? { midiLearn: parsedLearn } : {}) })
      log('Restore complete')
    } else {
      st.set({ presets: parsed, ...(ver === 3 ? { midiLearn: parsedLearn } : {}) })
      log('Backup validated')
    }
  }

  return (
    <section className="presets">
      <select value={st.deviceId} onChange={async (e) => { const d = st.devices.find((x) => x.id === e.target.value); st.set({ deviceId: e.target.value }); if (d) await selectDevice(d) }}>
        {st.devices.length ? st.devices.map((d) => <option key={d.id} value={d.id}>{d.label}</option>) : <option value="">Resona Box</option>}
      </select>
      <div className="presetActions">
        <button disabled={st.isConn} onClick={connectUsb}>Connect USB</button>
        <button disabled={st.isConn} onClick={connectBle}>Connect Bluetooth</button>
      </div>
      <button className="danger" disabled={!st.isConn} onClick={disconnect}>Disconnect</button>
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
        <div className="ioMeters" aria-label="Pedal input and output levels (0 to 9)">
          <div className="ioMeter">
            <span className="hitLabel">IN</span>
            <div className="hitTrack"><div className="ioFill" style={{ width: `${(clamp(st.inLvl, 0, 9) / 9) * 100}%` }} /></div>
            <span className="ioVal">{st.inLvl}/9</span>
          </div>
          <div className="ioMeter">
            <span className="hitLabel">OUT</span>
            <div className="hitTrack"><div className="ioFill out" style={{ width: `${(clamp(st.outLvl, 0, 9) / 9) * 100}%` }} /></div>
            <span className="ioVal">{st.outLvl}/9</span>
          </div>
        </div>
      </div>

      <div className="panelTitle">Global Pedal MIDI Channel</div>
      <select value={st.channel} onChange={(e) => changeChannel(Number(e.target.value))}>
        <option value={0}>All</option>
        {Array.from({ length: 16 }, (_, i) => <option key={i + 1} value={i + 1}>Channel {i + 1}</option>)}
      </select>
      <button className={st.learnWait ? 'on' : ''} onClick={() => st.set({ midiLearnOpen: true })}>MIDI Learn</button>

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
