import { useEffect, useState } from 'react'
import { CMD, MACHINES, clamp, fmt } from './protocol'
import { useStore } from './store'
import { connected, sendCmd, sendLive, settleUntil } from './transport'
import { CTRL_TOOLTIPS } from './tooltips'
import { Knob, setActiveKnobListener } from './components/Knob'
import { MidiLearnPanel } from './components/MidiLearnPanel'
import { PresetPanel } from './components/PresetPanel'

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
  useEffect(() => { setActiveKnobListener(setActiveKnob); return () => setActiveKnobListener(null) }, [])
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
          <Knob dragKey="p_5" label="Modulation" value={st.live.core[5]} min={0} max={100} unit="%" dimmed={!!ms.modFixed} disabled={!!ms.modFixed} tooltip={ms.modFixed ? 'Fixed on Reflections (value kept for other types)' : undefined} onChange={(v) => setCore(5, v, false)} onCommit={(v) => setCore(5, v, true)} />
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
      <MidiLearnPanel />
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
