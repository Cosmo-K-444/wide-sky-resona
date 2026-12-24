import { useState } from 'react'
import { LEARN_KIND, LEARN_NONE, LEARN_TARGETS, MidiLearnTable } from '../protocol'
import { askConfirm, useStore } from '../store'
import { cancelLearn, clearLearnOne, connectCtrlBle, connectCtrlUsb, disconnectCtrl, resetLearnAll, saveMidiLearn, startLearn } from '../transport'

export function MidiLearnPanel() {
  const st = useStore()
  const [tab, setTab] = useState<'controls' | 'pc' | 'direct'>('controls')
  const [routeChoice, setRouteChoice] = useState<'direct' | 'middleman'>('direct')
  if (!st.midiLearnOpen) return null

  const activeRoute: 'direct' | 'middleman' = st.ctrlConn ? routeChoice : 'direct'
  const w = st.learnWait

  const cloneTable = (): MidiLearnTable => ({
    targets: st.midiLearn.targets.map((x) => ({ ...x })),
    presetPc: [...st.midiLearn.presetPc],
    direct: st.midiLearn.direct.map((x) => ({ ...x })),
  })

  const setTargetMode = (idx: number, mode: number) => {
    const next = cloneTable()
    next.targets[idx].mode = mode
    void saveMidiLearn(next)
  }

  const setDirectSlot = (di: number, slot: number) => {
    const next = cloneTable()
    next.direct[di] = { ...next.direct[di], used: true, slot }
    void saveMidiLearn(next)
  }

  const triggerLearn = (kind: number, idx: number, slot = LEARN_NONE) => {
    if (w && w.kind === kind && w.idx === idx) {
      void cancelLearn()
    } else {
      void startLearn(kind, idx, slot, activeRoute)
    }
  }

  const onResetAll = async () => {
    if (await askConfirm('Reset all MIDI Learn mappings?')) {
      await resetLearnAll()
    }
  }

  return (
    <div className="noticeOverlay" role="dialog" aria-modal="true" aria-label="MIDI Learn">
      <div className="learnModal">
        <div className="learnHeader">
          <div className="learnTitle">MIDI Learn</div>
          <div className="learnHeadBtns">
            {w && <button className="on" onClick={() => cancelLearn()}>Cancel Learn</button>}
            <button className="danger" onClick={onResetAll}>Reset All</button>
            <button onClick={() => { if (w) void cancelLearn(); st.set({ midiLearnOpen: false }) }}>Close</button>
          </div>
        </div>

        <div className="learnCtrlBar">
          <div className="learnCtrlBtns">
            <button disabled={st.ctrlConn} onClick={connectCtrlUsb}>Controller USB</button>
            <button disabled={st.ctrlConn} onClick={connectCtrlBle}>Controller BLE</button>
            <button className="danger" disabled={!st.ctrlConn} onClick={disconnectCtrl}>Disconnect</button>
          </div>
          <div className="learnRouteRow">
            <span className={`statusPad learnBadge${st.ctrlConn ? ' connected' : ''}`}>{st.ctrlStatus}</span>
            <select
              aria-label="Learn capture route"
              value={activeRoute}
              onChange={(e) => setRouteChoice(e.target.value as 'direct' | 'middleman')}
            >
              <option value="direct">Route: Pedal Direct</option>
              <option value="middleman" disabled={!st.ctrlConn}>Route: Phone Middleman</option>
            </select>
          </div>
        </div>

        <div className="learnTabs">
          <button className={tab === 'controls' ? 'on' : ''} onClick={() => setTab('controls')}>Controls</button>
          <button className={tab === 'pc' ? 'on' : ''} onClick={() => setTab('pc')}>Preset PC</button>
          <button className={tab === 'direct' ? 'on' : ''} onClick={() => setTab('direct')}>Direct Presets</button>
        </div>

        <div className="learnList">
          {tab === 'controls' && LEARN_TARGETS.map((def) => {
            const m = st.midiLearn.targets[def.idx]
            const waiting = !!w && w.kind === LEARN_KIND.CC_TARGET && w.idx === def.idx
            return (
              <div key={def.idx} className={`learnRow${waiting ? ' waiting' : ''}`}>
                <span className="learnName">{def.label}</span>
                <span className="learnVal">{waiting ? 'WAIT...' : (m.cc <= 127 ? `CC ${m.cc}` : '---')}</span>
                {def.kind === 'switch' ? (
                  <select aria-label={`${def.label} mode`} value={m.mode} onChange={(e) => setTargetMode(def.idx, Number(e.target.value))}>
                    <option value={0}>Follow</option>
                    <option value={1}>Toggle</option>
                  </select>
                ) : def.kind === 'knob' ? (
                  <select aria-label={`${def.label} type`} value={m.mode} onChange={(e) => setTargetMode(def.idx, Number(e.target.value))}>
                    <option value={0}>Absolute</option>
                    <option value={1}>Rel 65-63</option>
                    <option value={2}>Rel 1-127</option>
                  </select>
                ) : (
                  <span className="learnModeTag">Press</span>
                )}
                <button className={waiting ? 'on' : ''} onClick={() => triggerLearn(LEARN_KIND.CC_TARGET, def.idx)}>
                  {waiting ? 'Cancel' : 'Learn'}
                </button>
                <button className="danger" disabled={m.cc > 127} onClick={() => clearLearnOne(LEARN_KIND.CC_TARGET, def.idx)}>
                  Clear
                </button>
              </div>
            )
          })}

          {tab === 'pc' && st.presets.map((p, i) => {
            const pc = st.midiLearn.presetPc[i]
            const waiting = !!w && w.kind === LEARN_KIND.PRESET_PC && w.idx === i
            return (
              <div key={i} className={`learnRow pcRow${waiting ? ' waiting' : ''}`}>
                <span className="learnName">{String(i + 1).padStart(2, '0')} {p.used ? p.name : 'Empty'}</span>
                <span className="learnVal">{waiting ? 'WAIT...' : (pc <= 127 ? `PC ${pc}` : '---')}</span>
                <button className={waiting ? 'on' : ''} onClick={() => triggerLearn(LEARN_KIND.PRESET_PC, i)}>
                  {waiting ? 'Cancel' : 'Learn'}
                </button>
                <button className="danger" disabled={pc > 127} onClick={() => clearLearnOne(LEARN_KIND.PRESET_PC, i)}>
                  Clear
                </button>
              </div>
            )
          })}

          {tab === 'direct' && st.midiLearn.direct.map((d, di) => {
            const waiting = !!w && w.kind === LEARN_KIND.DIRECT && w.idx === di
            const slot = d.used ? d.slot : di
            return (
              <div key={di} className={`learnRow${waiting ? ' waiting' : ''}`}>
                <span className="learnName">Direct {String(di + 1).padStart(2, '0')}</span>
                <span className="learnVal">{waiting ? 'WAIT...' : (d.mapped ? `${d.isPc ? 'PC' : 'CC'} ${d.num}` : '---')}</span>
                <select aria-label={`Direct ${di + 1} preset`} value={slot} onChange={(e) => setDirectSlot(di, Number(e.target.value))}>
                  {st.presets.map((p, pi) => (
                    <option key={pi} value={pi}>P{String(pi + 1).padStart(2, '0')} {p.used ? p.name : 'Empty'}</option>
                  ))}
                </select>
                <button className={waiting ? 'on' : ''} onClick={() => triggerLearn(LEARN_KIND.DIRECT, di, slot)}>
                  {waiting ? 'Cancel' : 'Learn'}
                </button>
                <button className="danger" disabled={!d.used && !d.mapped} onClick={() => clearLearnOne(LEARN_KIND.DIRECT, di)}>
                  Clear
                </button>
              </div>
            )
          })}
        </div>
      </div>
    </div>
  )
}
