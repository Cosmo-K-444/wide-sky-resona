import { create } from 'zustand'
import { DEFAULT_LIM, Device, Limiter, MidiLearnTable, Preset, defaultCtrls, defaultMidiLearn, factory } from './protocol'

export type LearnWait = { kind: number; idx: number; slot: number; route: 'direct' | 'middleman' }

export type Store = {
  live: { core: number[]; ctrls: number[] }
  lim: Limiter
  inLvl: number
  outLvl: number
  presets: Preset[]
  midiLearn: MidiLearnTable
  learnWait: LearnWait | null
  midiLearnOpen: boolean
  ctrlStatus: string
  ctrlConn: boolean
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
export const useStore = create<Store>((set) => ({
  live: { core: [0, 1200, 0, 30, 50, 30, 1], ctrls: defaultCtrls() },
  lim: { ...DEFAULT_LIM },
  inLvl: 0,
  outLvl: 0,
  presets: Array.from({ length: 12 }, (_, i) => factory(i)),
  midiLearn: defaultMidiLearn(),
  learnWait: null,
  midiLearnOpen: false,
  ctrlStatus: 'Disconnected',
  ctrlConn: false,
  selected: 0, active: 0, channel: 0, status: 'Disconnected', isConn: false,
  log: [], devices: [], deviceId: '', notice: null, confirmPrompt: null,
  set: (p) => set(p),
  addLog: (s) => set((st) => ({ log: [...st.log.slice(-199), `[${new Date().toLocaleTimeString()}] ${s}`] })),
}))

export const log = (s: string) => useStore.getState().addLog(s)
export const showNotice = (msg: string) => { log(msg); useStore.getState().set({ notice: msg }) }
export const askConfirm = (msg: string) => new Promise<boolean>((resolve) => {
  useStore.getState().set({ confirmPrompt: { msg, resolve } })
})
