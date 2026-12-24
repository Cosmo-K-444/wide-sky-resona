import { useRef, useState } from 'react'
import { clamp, fmt } from '../protocol'
import { activeDragKeys, isBle, settleUntil } from '../transport'

/* Authoritative local-drag Knob — ZERO stutter from in-flight readbacks! */
let activeKnobListener: ((text: string) => void) | null = null
export const setActiveKnobListener = (fn: ((text: string) => void) | null) => { activeKnobListener = fn }
export function Knob({ dragKey, label, value, min, max, unit, step = 1, small = false, dimmed = false, disabled = false, tooltip, choices, onChange, onCommit }: {
  dragKey: string; label: string; value: number; min: number; max: number; unit: string
  step?: number; small?: boolean; dimmed?: boolean; disabled?: boolean; tooltip?: string; choices?: { v: number; t: string }[]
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
    <div className={`knobWrap${small ? ' small' : ''}${dimmed ? ' dim' : ''}${disabled ? ' disabled' : ''}`} title={tooltip}>
      <div
        className="knob"
        role="slider"
        tabIndex={disabled ? -1 : 0}
        aria-label={label}
        aria-disabled={disabled ? 'true' : undefined}
        aria-valuemin={choices ? 0 : min}
        aria-valuemax={choices ? choices.length - 1 : max}
        aria-valuenow={choices ? idx : displayVal}
        aria-valuetext={choices ? choices[idx].t : `${fmt(displayVal)}${unit}`}
        style={{ transform: `rotate(${-135 + norm * 270}deg)` }}
        onKeyDown={(e) => {
          if (disabled) return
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
            settleUntil.set(dragKey, Date.now() + (isBle() ? 1500 : 600))
            showActive(nv)
            onChange(nv)
            if (onCommit) onCommit(nv)
          }
        }}
        onPointerDown={(e) => {
          if (disabled) return
          activeDragKeys.add(dragKey)
          start.current = { y: e.clientY, n: norm, step }
          latestRef.current = displayVal
          setDragVal(displayVal)
          showActive(displayVal)
          ;(e.currentTarget as HTMLElement).setPointerCapture(e.pointerId)
        }}
        onPointerMove={(e) => {
          if (disabled || !start.current) return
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
          if (disabled) return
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
              settleUntil.set(dragKey, now + (isBle() ? 1500 : 600))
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
