import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..')
const specText = fs.readFileSync(path.join(root, 'shared', 'widesky_spec.h'), 'utf8')
const edCandidate = fs.existsSync(path.join(root, 'editor', 'src', 'protocol.ts'))
  ? path.join(root, 'editor', 'src', 'protocol.ts')
  : path.join(root, 'editor', 'src', 'App.tsx')
const edText = fs.readFileSync(edCandidate, 'utf8')

// Parse C kWsMachines entries from shared/widesky_spec.h
const cBlockMatch = specText.match(/kWsMachines\[WIDESKY_MACHINE_COUNT\]\s*=\s*\{([\s\S]*?)\n\};/)
if (!cBlockMatch) throw new Error('Could not locate kWsMachines in shared/widesky_spec.h')
const cMachines = []
const mRe = /\{\s*"([^"]+)",\s*([\d.-]+)f,\s*([\d.-]+)f,\s*([\d.-]+)f,[^\n]*\n\s*([\d.-]+)f,\s*([\d.-]+)f,\s*([\d.-]+)f,\s*([\d.-]+)f,\s*([\d.-]+)f,\s*\{([\s\S]*?)\}\s*\}/g
let cm
while ((cm = mRe.exec(cBlockMatch[1])) !== null) {
  const ctrls = []
  const cRe = /\{\s*"([^"]+)",\s*"[^"]*",\s*([\d.-]+)f,\s*([\d.-]+)f,\s*([\d.-]+)f/g
  let cc
  while ((cc = cRe.exec(cm[10])) !== null) {
    ctrls.push({ name: cc[1], min: Number(cc[2]), max: Number(cc[3]), def: Number(cc[4]) })
  }
  cMachines.push({
    name: cm[1], min: Number(cm[2]), max: Number(cm[3]), def: Number(cm[4]),
    facPre: Number(cm[6]), facMix: Number(cm[7]), facTone: Number(cm[8]), facMod: Number(cm[9]),
    ctrls,
  })
}

// Parse TS MACHINES entries from protocol.ts (or App.tsx before modularization)
const tsBlockMatch = edText.match(/const MACHINES:\s*Machine\[\]\s*=\s*\[([\s\S]*?)\n\]/)
if (!tsBlockMatch) throw new Error(`Could not locate MACHINES in ${edCandidate}`)
const tsMachines = []
const tmRe = /\{\s*name:\s*'([^']+)',\s*min:\s*([\d.-]+),\s*max:\s*([\d.-]+),\s*def:\s*([\d.-]+),\s*facPre:\s*([\d.-]+),\s*facMix:\s*([\d.-]+),\s*facTone:\s*([\d.-]+),\s*facMod:\s*([\d.-]+)[^[]*ctrls:\s*(\[[\s\S]*?\])\s*\}/g
let tm
while ((tm = tmRe.exec(tsBlockMatch[1])) !== null) {
  const ctrls = []
  const tcRe = /\['([^']+)',\s*([\d.-]+),\s*([\d.-]+),\s*([\d.-]+),\s*'[^']*'\]/g
  let tc
  while ((tc = tcRe.exec(tm[9])) !== null) {
    ctrls.push({ name: tc[1], min: Number(tc[2]), max: Number(tc[3]), def: Number(tc[4]) })
  }
  tsMachines.push({
    name: tm[1], min: Number(tm[2]), max: Number(tm[3]), def: Number(tm[4]),
    facPre: Number(tm[5]), facMix: Number(tm[6]), facTone: Number(tm[7]), facMod: Number(tm[8]),
    ctrls,
  })
}

const diffs = []
if (cMachines.length !== 12 || tsMachines.length !== 12) {
  diffs.push(`Machine count mismatch: spec.h=${cMachines.length}, editor=${tsMachines.length}`)
}
for (let i = 0; i < Math.min(cMachines.length, tsMachines.length); i++) {
  const a = cMachines[i], b = tsMachines[i]
  for (const k of ['name', 'min', 'max', 'def', 'facPre', 'facMix', 'facTone', 'facMod']) {
    if (a[k] !== b[k]) diffs.push(`Machine ${i} (${a.name}).${k}: spec.h=${a[k]} vs editor=${b[k]}`)
  }
  if (a.ctrls.length !== 5 || b.ctrls.length !== 5) {
    diffs.push(`Machine ${i} (${a.name}) ctrl count: spec.h=${a.ctrls.length} vs editor=${b.ctrls.length}`)
  }
  for (let c = 0; c < Math.min(a.ctrls.length, b.ctrls.length); c++) {
    for (const k of ['name', 'min', 'max', 'def']) {
      if (a.ctrls[c][k] !== b.ctrls[c][k]) {
        diffs.push(`Machine ${i} (${a.name}) ctrl[${c}].${k}: spec.h=${a.ctrls[c][k]} vs editor=${b.ctrls[c][k]}`)
      }
    }
  }
}

if (diffs.length > 0) {
  console.error('DRIFT DETECTED:')
  for (const d of diffs) console.error('  -', d)
  process.exit(1)
}
console.log(`MACHINE DRIFT CHECK OK: 12 machines, 60 controls match (${path.relative(root, edCandidate)})`)
