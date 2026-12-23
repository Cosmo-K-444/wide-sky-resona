import { useRef, useState } from 'react'
import { create } from 'zustand'

const machines = ['Room','Hall','Plate','Spring','Swell','Bloom','Cloud','Chorale','Shimmer','Magneto','Nonlinear','Reflections']
const controls: Record<string,string[]> = {
  Room:['Early level','Room size','Early spread','Diffusion','Wall damping'],
  Hall:['Early level','Hall size','Early spread','Diffusion','Wall damping'],
  Plate:['Plate size','Diffusion','Input bandwidth','Tank damping','Modulation trim'],
  Spring:['Drip','Tension','Length','Input drive','Flutter'],
  Swell:['Swell time','Sensitivity','Attack shape','Diffusion','Early level'],
  Bloom:['Bloom time','Diffusion','Bloom level','Early level','Modulation trim'],
  Cloud:['Swell time','Diffusion','Cloud density','Early level','Modulation trim'],
  Chorale:['Vowel amount','Resonance','Vowel shape','Formant rate','Diffusion'],
  Shimmer:['Pitch step','Shimmer amount','Pitch feedback','Diffusion','Brightness trim'],
  Magneto:['Head spacing','Feedback','Head count','Tape saturation','Wow'],
  Nonlinear:['Shape','Shape time','Diffusion','Early level','Gate threshold'],
  Reflections:['Reflection level','Wall distance','Reflection spread','Wall damping','Diffusion'],
}
type State = { machine:number; preset:number; values:Record<string,number>; set:(k:string,v:number)=>void; setMachine:(v:number)=>void; setPreset:(v:number)=>void }
const useStore = create<State>((set)=>({
  machine:3, preset:3,
  values:{Decay:1800,'Pre-delay':10,Mix:30,Tone:50,Modulation:30,Drip:100,Tension:50,Length:50,'Input drive':50,Flutter:40},
  set:(k,v)=>set(s=>({values:{...s.values,[k]:v}})),
  setMachine:(machine)=>set({machine}),
  setPreset:(preset)=>set({preset,machine:preset}),
}))

function Knob({label,min=0,max=100,unit='%'}:{label:string;min?:number;max?:number;unit?:string}) {
  const value = useStore(s=>s.values[label] ?? 50)
  const set = useStore(s=>s.set)
  const start = useRef<{y:number;v:number}|null>(null)
  const norm = (value-min)/(max-min)
  const angle = -135 + norm*270
  return <div className="knobWrap">
    <div className="knob" style={{transform:`rotate(${angle}deg)`}}
      onPointerDown={e=>{start.current={y:e.clientY,v:value};(e.target as HTMLElement).setPointerCapture(e.pointerId)}}
      onPointerMove={e=>{if(!start.current)return;const dv=(start.current.y-e.clientY)/150*(max-min);set(label,Math.max(min,Math.min(max,Math.round(start.current.v+dv))))}}
      onPointerUp={()=>{start.current=null}}><span/></div>
    <div className="knobLabel">{label}</div><div className="knobValue">{value}{unit}</div>
  </div>
}


function PresetPanel(){
  const preset = useStore(s=>s.preset); const setPreset = useStore(s=>s.setPreset)
  const [names,setNames]=useState(machines); const [selected,setSelected]=useState(preset); const [name,setName]=useState(machines[preset]); const [copySlot,setCopySlot]=useState(0); const [channel,setChannel]=useState(0)
  const choose=(i:number)=>{setSelected(i);setName(names[i])}
  return <section className="presets">
    <select><option>Resona Box</option><option>Akai Network - MIDI</option><option>Focusrite USB MIDI</option></select>
    <div className="presetActions three"><button>Connect USB</button><button>Connect Bluetooth</button><button>Read All</button></div>
    <button>Disconnected</button>
    <select value={selected} onChange={e=>choose(Number(e.target.value))}>{names.map((m,i)=><option key={i} value={i}>{String(i+1).padStart(2,'0')} {m}</option>)}</select>
    <div className="presetActions three">
      <button onClick={()=>setPreset(selected)}>Load on Box</button>
      <button onClick={()=>setNames(names.map((n,i)=>i===selected?name||n:n))}>Save (Direct)</button>
      <button className="danger" onClick={()=>setNames(names.map((n,i)=>i===selected?'Empty':n))}>Delete</button>
    </div>
    <div className="nameRow"><input value={name} maxLength={16} onChange={e=>setName(e.target.value)}/><button onClick={()=>setNames(names.map((n,i)=>i===selected?name||n:n))}>Rename</button></div>
    <div className="presetActions three">
      <button onClick={()=>setNames(names.map((n,i)=>i===copySlot?names[selected]:n))}>Copy to slot</button>
      <select value={copySlot} onChange={e=>setCopySlot(Number(e.target.value))}>{names.map((m,i)=><option key={i} value={i}>Slot {i+1}</option>)}</select>
      <button onClick={()=>{if(selected>0){const n=[...names];[n[selected-1],n[selected]]=[n[selected],n[selected-1]];setNames(n);choose(selected-1)}}}>Move Up</button>
      <button onClick={()=>{if(selected<11){const n=[...names];[n[selected+1],n[selected]]=[n[selected],n[selected+1]];setNames(n);choose(selected+1)}}}>Move Down</button>
    </div>
    <div className="panelTitle">GLOBAL PEDAL MIDI CHANNEL</div>
    <div className="presetActions three">
      <button>Omni (0)</button>
      <select value={channel} onChange={e=>setChannel(Number(e.target.value))}><option value={0}>Omni (0)</option>{Array.from({length:16},(_,i)=><option key={i+1} value={i+1}>Channel {i+1}</option>)}</select>
      <button className="danger">Write Global Ch</button>
    </div>
    <div className="panelTitle">BACKUP & RESTORE (ADDITIONAL)</div>
    <div className="presetActions two"><button>Export Backup (.txt)</button><button>Import Backup (.txt)</button></div>
  </section>
}

export default function App(){
  const {machine,preset,values,setMachine,setPreset} = useStore()
  const name = machines[machine]
  return <main>
    <section className="pedal">
      <div className="topRow">
        <div className="display">{name.toUpperCase()}<small>{values.Decay} ms</small></div>
        <Knob label="Decay" min={50} max={50000} unit=" ms"/>
        <Knob label="Pre-delay" min={0} max={1500} unit=" ms"/>
        <Knob label="Mix"/>
      </div>
      <div className="midRow">
        <div className="typeBox">
          <div className="typeGrid">{machines.map((m,i)=><button key={m} className={i===machine?'on':''} onClick={()=>setMachine(i)}>{m}</button>)}</div>
          <div className="typeLabel">TYPE</div>
        </div>
        <div className="brand">WideSky</div>
        <Knob label="Tone"/><Knob label="Modulation"/>
      </div>
      <div className="ctrlRow">{controls[name].map(c=><Knob key={c} label={c}/>)}</div>
    </section>
    <PresetPanel/>
  </main>
}
