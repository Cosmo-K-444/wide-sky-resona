/*
 * WideSky Companion Web Editor — Protocol & UI Logic
 * Synced with shared/widesky_spec.h & shared/widesky_sysex.h (v0.1.0).
 * Personal use only. No distribution.
 */
(() => {
  'use strict';

  const SYSEX_ID = [0x7D, 0x57, 0x53];
  const SYSEX_VER = 0x01;
  const PRESET_COUNT = 12;
  const CORE_COUNT = 7;
  const CTRL_TOTAL = 60;
  const CHUNK0_CTRLS = 28;
  const CHUNK1_CTRLS = 32;
  const TIMEOUT_MS = 2000;
  const BLE_MIDI_SVC = '03b80e5a-ede8-4b33-a751-6ce34ec4c700';
  const BLE_MIDI_CHR = '7772e5db-3868-4112-a1a9-f2669d106bf3';
  const SHIMMER_SEMI = [-12, -7, -5, 0, 5, 7, 12];
  const NL_SHAPES = ['Gated', 'Reverse', 'Swell'];
  const BACKUP_OPEN = 'WIDESKY_BACKUP_BEGIN';
  const BACKUP_CLOSE = 'WIDESKY_BACKUP_END';

  const CMD = {
    READ_ALL: 0x01, READ_ONE: 0x02, WRITE_ONE: 0x03, WRITE_ALL: 0x04,
    RENAME: 0x05, DELETE: 0x06, REORDER: 0x07, READ_LIVE: 0x08, WRITE_LIVE: 0x09,
    LIVE_PARAM: 0x0A, LOAD_PRESET: 0x0B, COPY_PRESET: 0x0C, GET_INFO: 0x0D,
    SET_MIDI_CH: 0x0E, SET_STATE: 0x0F,
    ACK: 0x40, PRESET_DATA: 0x41, LIVE_DATA: 0x42, INFO_DATA: 0x43
  };
  const ERR_NAMES = [
    'OK', 'BAD_FRAME', 'BAD_CHECKSUM', 'BAD_CMD', 'BAD_SLOT', 'BAD_CHUNK',
    'BAD_NAME', 'BAD_VALUE', 'STORAGE', 'MODULE', 'BUSY', 'BAD_MIDI_CH'
  ];

  const MACHINES = [
    { name:'Room', min:200, max:4000, def:1200, facPre:0, facMix:30, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Early level',0,100,60,'%'],['Room size',0,100,50,'%'],['Early spread',15,60,30,'ms'],['Diffusion amount',0,100,50,'%'],['Wall damping',0,100,50,'%']] },
    { name:'Hall', min:500, max:12000, def:2500, facPre:30, facMix:35, facTone:50, facMod:50, modFixed:false, approx:'',
      ctrls:[['Early level',0,100,40,'%'],['Hall size',0,100,60,'%'],['Early spread',30,120,85,'ms'],['Diffusion amount',0,100,60,'%'],['Wall damping',0,100,50,'%']] },
    { name:'Plate', min:500, max:10000, def:2000, facPre:20, facMix:35, facTone:60, facMod:30, modFixed:false, approx:'Reduced mono plate tank',
      ctrls:[['Plate size',0,100,50,'%'],['Diffusion amount',0,100,70,'%'],['Input bandwidth',0,100,60,'%'],['Tank damping',0,100,50,'%'],['Modulation depth trim',0,100,50,'%']] },
    { name:'Spring', min:800, max:10000, def:1800, facPre:10, facMix:30, facTone:50, facMod:30, modFixed:false, approx:'Dispersive approximation',
      ctrls:[['Drip amount',0,200,100,'%'],['Spring tension',0,100,50,'%'],['Spring length',0,100,50,'%'],['Input drive',0,100,50,'%'],['Flutter amount',0,100,40,'%']] },
    { name:'Swell', min:500, max:12000, def:4000, facPre:50, facMix:40, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Swell time',50,2000,400,'ms'],['Swell sensitivity',0,100,50,'%'],['Attack shape',0,100,50,'%'],['Diffusion amount',0,100,70,'%'],['Early level',0,100,30,'%']] },
    { name:'Bloom', min:500, max:12000, def:5000, facPre:50, facMix:40, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Bloom time',100,3000,600,'ms'],['Diffusion amount',0,100,80,'%'],['Bloom level',0,100,60,'%'],['Early level',0,100,20,'%'],['Modulation trim',0,100,50,'%']] },
    { name:'Cloud', min:1000, max:50000, def:8000, facPre:750, facMix:45, facTone:50, facMod:58, modFixed:false, approx:'',
      ctrls:[['Swell time',100,3000,800,'ms'],['Diffusion amount',0,100,90,'%'],['Cloud density',0,100,70,'%'],['Early level',0,100,10,'%'],['Modulation trim',0,100,50,'%']] },
    { name:'Chorale', min:500, max:12000, def:4000, facPre:40, facMix:40, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Vowel amount',0,100,60,'%'],['Resonance',0,100,50,'%'],['Vowel shape',0,100,50,'%'],['Formant rate',0,100,40,'%'],['Diffusion amount',0,100,70,'%']] },
    { name:'Shimmer', min:500, max:12000, def:5000, facPre:40, facMix:40, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Pitch step',-12,12,12,'st'],['Shimmer amount',0,100,50,'%'],['Pitch feedback',0,100,50,'%'],['Diffusion amount',0,100,70,'%'],['Brightness trim',0,100,50,'%']] },
    { name:'Magneto', min:200, max:1500, def:600, facPre:20, facMix:35, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Head spacing',0,100,50,'%'],['Feedback amount',0,100,50,'%'],['Head count',2,4,3,'int'],['Tape saturation',0,100,40,'%'],['Wow amount',0,100,40,'%']] },
    { name:'Nonlinear', min:50, max:2000, def:800, facPre:10, facMix:35, facTone:50, facMod:30, modFixed:false, approx:'',
      ctrls:[['Shape',0,2,0,'nl'],['Shape time',50,2000,400,'ms'],['Diffusion amount',0,100,60,'%'],['Early level',0,100,40,'%'],['Gate threshold',0,100,50,'%']] },
    { name:'Reflections', min:133, max:400, def:250, facPre:0, facMix:25, facTone:50, facMod:30, modFixed:true, approx:'',
      ctrls:[['Reflection level',0,100,80,'%'],['Wall distance',0,100,50,'%'],['Reflection spread',0,100,50,'%'],['Wall damping',0,100,50,'%'],['Diffusion amount',0,100,30,'%']] },
  ];

  function defaultCtrls() {
    const out = new Array(CTRL_TOTAL);
    for (let m = 0; m < 12; m++) for (let c = 0; c < 5; c++) out[m * 5 + c] = MACHINES[m].ctrls[c][3];
    return out;
  }
  function makeFactoryPreset(slot) {
    const ms = MACHINES[slot];
    const ctrls = defaultCtrls();
    if (slot === 4) ctrls[4 * 5] = 300;
    return {
      used: 1, name: ms.name,
      core: [slot, slot === 1 ? 3500 : slot === 6 ? 12000 : ms.def, ms.facPre, ms.facMix, ms.facTone, ms.facMod, 1],
      ctrls
    };
  }

  const state = {
    midiAccess: null, midiIn: null, midiOut: null,
    bleDevice: null, bleChar: null, bleBuf: [],
    seq: 0, pending: new Map(),
    selectedSlot: 0, activeSlot: 0, midiChannel: null,
    live: { core: [0, 1200, 0, 30, 50, 30, 1], ctrls: defaultCtrls() },
    presets: Array.from({ length: PRESET_COUNT }, (_, i) => makeFactoryPreset(i)),
    rxPreset: new Map(), rxLive: {}
  };

  const $ = id => document.getElementById(id);
  function log(msg) {
    const el = $('logBox');
    const ts = new Date().toLocaleTimeString();
    el.textContent += `[${ts}] ${msg}\n`;
    el.scrollTop = el.scrollHeight;
  }
  function isNameValid(s) {
    if (typeof s !== 'string' || s.length > 16) return false;
    return /^[A-Za-z0-9 _\-+]*$/.test(s);
  }
  function fmtNum(v) {
    if (!Number.isFinite(v)) return '0';
    return String(Number(v.toPrecision(7)));
  }

  /* ---- 8-in-7 Codec & Framing ---- */
  function enc7(raw) {
    const out = []; let acc = 0, bits = 0;
    for (const b of raw) {
      acc |= b << bits; bits += 8;
      while (bits >= 7) { out.push(acc & 0x7F); acc >>>= 7; bits -= 7; }
    }
    if (bits > 0) out.push(acc & 0x7F);
    return out;
  }
  function dec7(src) {
    const out = []; let acc = 0, bits = 0;
    for (const b of src) {
      if (b > 0x7F) return null;
      acc |= b << bits; bits += 7;
      if (bits >= 8) { out.push(acc & 0xFF); acc >>>= 8; bits -= 8; }
    }
    return out;
  }
  function f32ToBytes(v) {
    const buf = new ArrayBuffer(4);
    new DataView(buf).setFloat32(0, v, true);
    return Array.from(new Uint8Array(buf));
  }
  function bytesToF32(arr, off) {
    const buf = new Uint8Array(arr.slice(off, off + 4)).buffer;
    return new DataView(buf).getFloat32(0, true);
  }
  function buildFrame(cmd, seq, raw) {
    const e = enc7(raw);
    const body = [SYSEX_VER, cmd & 0x7F, seq & 0x7F, (e.length >> 7) & 0x7F, e.length & 0x7F, ...e];
    let chk = 0;
    for (const b of body) chk ^= b;
    return new Uint8Array([0xF0, ...SYSEX_ID, ...body, chk & 0x7F, 0xF7]);
  }
  function parseFrame(u8) {
    if (u8.length < 11 || u8[0] !== 0xF0 || u8[u8.length - 1] !== 0xF7) return null;
    if (u8[1] !== SYSEX_ID[0] || u8[2] !== SYSEX_ID[1] || u8[3] !== SYSEX_ID[2] || u8[4] !== SYSEX_VER) return null;
    const encLen = (u8[7] << 7) | u8[8];
    if (9 + encLen + 2 !== u8.length) return null;
    let chk = 0;
    for (let i = 4; i < 9 + encLen; i++) chk ^= u8[i];
    if ((chk & 0x7F) !== u8[9 + encLen]) { log('Checksum mismatch in incoming SysEx'); return null; }
    const raw = dec7(Array.from(u8.slice(9, 9 + encLen)));
    return { cmd: u8[5], seq: u8[6], raw: raw || [] };
  }

  /* ---- Transport Send (2 s timeout, NO auto-retry) ---- */
  function isConnected() { return !!(state.midiOut || state.bleChar); }
  function updateConnUI() {
    const p = $('connStatus');
    if (state.bleChar) { p.textContent = 'Connected (BLE)'; p.className = 'pill ok'; }
    else if (state.midiOut) { p.textContent = `Connected (${state.midiOut.name})`; p.className = 'pill ok'; }
    else { p.textContent = 'Disconnected'; p.className = 'pill bad'; }
  }
  async function sendRawFrame(frame) {
    if (state.bleChar) {
      // BLE-MIDI packetize: [0x80, 0x80, ...sysex..., 0x80, 0xF7] in 20-byte chunks
      const pkt = [0x80, 0x80, ...frame.slice(0, -1), 0x80, 0xF7];
      for (let i = 0; i < pkt.length; i += 20) {
        await state.bleChar.writeValueWithoutResponse(new Uint8Array(pkt.slice(i, i + 20)));
      }
    } else if (state.midiOut) {
      state.midiOut.send(frame);
    } else {
      throw new Error('Not connected');
    }
  }
  async function sendCmd(cmd, raw, waitAck = true) {
    if (!isConnected()) { log('Offline — connect USB or Bluetooth first.'); return null; }
    const seq = (state.seq = (state.seq + 1) & 0x7F);
    const frame = buildFrame(cmd, seq, raw);
    if (frame.length > 256) throw new Error(`Frame ${frame.length} B exceeds 256 B limit`);
    await sendRawFrame(frame);
    if (!waitAck) return { err: 0 };
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        state.pending.delete(seq);
        log(`TIMEOUT (2s) waiting for ACK cmd=0x${cmd.toString(16)} seq=${seq} (no retry)`);
        reject(new Error('Timeout'));
      }, TIMEOUT_MS);
      state.pending.set(seq, { resolve, timer });
    });
  }

  /* ---- Incoming SysEx Dispatcher ---- */
  function onSysex(u8) {
    const f = parseFrame(u8);
    if (!f) return;
    if (f.cmd === CMD.ACK) {
      const err = f.raw[1] ?? 1;
      const msg = ERR_NAMES[err] || `ERR_${err}`;
      const p = state.pending.get(f.seq);
      if (p) { clearTimeout(p.timer); state.pending.delete(f.seq); p.resolve({ orig: f.raw[0], err, d0: f.raw[2], d1: f.raw[3] }); }
      if (err !== 0) log(`ACK error: ${msg} (cmd=0x${(f.raw[0] ?? 0).toString(16)})`);
    } else if (f.cmd === CMD.INFO_DATA && f.raw.length >= 8) {
      state.activeSlot = f.raw[2] === 127 ? -1 : f.raw[2];
      state.midiChannel = f.raw[3];
      $('midiChReadout').textContent = state.midiChannel === 0 ? 'Omni (0)' : `Ch ${state.midiChannel}`;
      $('midiChSel').value = String(state.midiChannel);
      state.live.core[6] = f.raw[6];
      renderLive();
    } else if (f.cmd === CMD.LIVE_PARAM && f.raw.length >= 5) {
      const idx = f.raw[0];
      const val = bytesToF32(f.raw, 1);
      $('readbackBadge').textContent = `Readback P${idx}: ${fmtNum(val)}`;
      if (idx < CORE_COUNT - 1) state.live.core[idx] = val;
      else if (idx === 11) state.live.core[6] = val;
      else if (idx >= 6 && idx <= 10) state.live.ctrls[Math.round(state.live.core[0]) * 5 + (idx - 6)] = val;
      renderLive();
    } else if (f.cmd === CMD.PRESET_DATA) {
      const slot = f.raw[0], cidx = f.raw[2];
      let rec = state.rxPreset.get(slot) || { used: 0, name: '', core: new Array(CORE_COUNT).fill(0), ctrls: defaultCtrls() };
      if (cidx === 0 && f.raw.length >= 161) {
        rec.used = f.raw[4];
        rec.name = String.fromCharCode(...f.raw.slice(5, 21)).replace(/\0+$/, '');
        let off = 21;
        for (let i = 0; i < CORE_COUNT; i++) { rec.core[i] = bytesToF32(f.raw, off); off += 4; }
        for (let i = 0; i < CHUNK0_CTRLS; i++) { rec.ctrls[i] = bytesToF32(f.raw, off); off += 4; }
        state.rxPreset.set(slot, rec);
      } else if (cidx === 1 && f.raw.length >= 132) {
        let off = 4;
        for (let i = 0; i < CHUNK1_CTRLS; i++) { rec.ctrls[CHUNK0_CTRLS + i] = bytesToF32(f.raw, off); off += 4; }
        state.presets[slot] = rec;
        state.rxPreset.delete(slot);
        renderPresets();
      }
    } else if (f.cmd === CMD.LIVE_DATA) {
      const cidx = f.raw[0];
      if (cidx === 0 && f.raw.length >= 143) {
        state.activeSlot = f.raw[2] === 127 ? -1 : f.raw[2];
        state.rxLive.core = [];
        let off = 3;
        for (let i = 0; i < CORE_COUNT; i++) { state.rxLive.core[i] = bytesToF32(f.raw, off); off += 4; }
        state.rxLive.ctrls = defaultCtrls();
        for (let i = 0; i < CHUNK0_CTRLS; i++) { state.rxLive.ctrls[i] = bytesToF32(f.raw, off); off += 4; }
      } else if (cidx === 1 && f.raw.length >= 130 && state.rxLive.core) {
        let off = 2;
        for (let i = 0; i < CHUNK1_CTRLS; i++) { state.rxLive.ctrls[CHUNK0_CTRLS + i] = bytesToF32(f.raw, off); off += 4; }
        state.live = { core: state.rxLive.core, ctrls: state.rxLive.ctrls };
        renderLive(); renderPresets();
      }
    }
  }

  /* ---- Send 2-Chunk Preset Write ---- */
  async function writePresetToBox(slot, rec, cmd = CMD.WRITE_ONE) {
    const nm = new Array(16).fill(0);
    for (let i = 0; i < Math.min(16, rec.name.length); i++) nm[i] = rec.name.charCodeAt(i);
    const c0 = [slot, PRESET_COUNT, 0, 2, rec.used ? 1 : 0, ...nm];
    for (let i = 0; i < CORE_COUNT; i++) c0.push(...f32ToBytes(rec.core[i]));
    for (let i = 0; i < CHUNK0_CTRLS; i++) c0.push(...f32ToBytes(rec.ctrls[i]));
    const a0 = await sendCmd(cmd, c0);
    if (!a0 || a0.err !== 0) return false;
    const c1 = [slot, PRESET_COUNT, 1, 2];
    for (let i = 0; i < CHUNK1_CTRLS; i++) c1.push(...f32ToBytes(rec.ctrls[CHUNK0_CTRLS + i]));
    const a1 = await sendCmd(cmd, c1);
    return !!(a1 && a1.err === 0);
  }

  /* ---- USB Web MIDI ---- */
  async function connectUsb() {
    if (!navigator.requestMIDIAccess) { log('Web MIDI not supported in this browser.'); return; }
    try {
      state.midiAccess = await navigator.requestMIDIAccess({ sysex: true });
      const inSel = $('midiInSel'), outSel = $('midiOutSel');
      inSel.innerHTML = ''; outSel.innerHTML = '';
      for (const inp of state.midiAccess.inputs.values()) {
        const o = document.createElement('option'); o.value = inp.id; o.textContent = inp.name; inSel.appendChild(o);
      }
      for (const outp of state.midiAccess.outputs.values()) {
        const o = document.createElement('option'); o.value = outp.id; o.textContent = outp.name; outSel.appendChild(o);
      }
      if (inSel.options.length) selectMidiPorts();
      state.midiAccess.onstatechange = () => {
        if (state.midiOut && state.midiOut.state === 'disconnected') {
          state.midiOut = null; updateConnUI(); log('MIDI device disconnected.');
        }
      };
    } catch (e) { log(`USB MIDI error: ${e.message}`); }
  }
  function selectMidiPorts() {
    if (!state.midiAccess) return;
    if (state.midiIn) state.midiIn.onmidimessage = null;
    state.midiIn = state.midiAccess.inputs.get($('midiInSel').value) || null;
    state.midiOut = state.midiAccess.outputs.get($('midiOutSel').value) || null;
    if (state.midiIn) state.midiIn.onmidimessage = ev => { if (ev.data && ev.data[0] === 0xF0) onSysex(ev.data); };
    updateConnUI();
    if (state.midiOut) log(`USB/MIDI selected: ${state.midiOut.name}`);
  }

  /* ---- Direct Web Bluetooth MIDI (requires http://localhost or https://) ---- */
  async function connectBle() {
    if (!navigator.bluetooth) {
      log('Web Bluetooth unavailable here. Open via http://localhost (run python editor/serve.py) in Chrome.');
      return;
    }
    try {
      const dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [BLE_MIDI_SVC] }] });
      dev.addEventListener('gattserverdisconnected', () => { state.bleChar = null; updateConnUI(); log('BLE disconnected.'); });
      const srv = await dev.gatt.connect();
      const svc = await srv.getPrimaryService(BLE_MIDI_SVC);
      const chr = await svc.getCharacteristic(BLE_MIDI_CHR);
      await chr.startNotifications();
      chr.addEventListener('characteristicvaluechanged', ev => {
        const d = new Uint8Array(ev.target.value.buffer);
        // Reassemble BLE-MIDI SysEx
        for (let i = 1; i < d.length; i++) {
          const b = d[i];
          if (b === 0xF0) state.bleBuf = [0xF0];
          else if (b === 0xF7 && state.bleBuf.length) { state.bleBuf.push(0xF7); onSysex(new Uint8Array(state.bleBuf)); state.bleBuf = []; }
          else if (b < 0x80 && state.bleBuf.length) state.bleBuf.push(b);
        }
      });
      state.bleDevice = dev; state.bleChar = chr;
      updateConnUI(); log(`BLE MIDI connected: ${dev.name}`);
    } catch (e) { log(`Web Bluetooth error: ${e.message}`); }
  }

  /* ---- Live Control Sending ---- */
  async function sendLiveParam(idx, val) {
    if (!isConnected()) return;
    try {
      const raw = [idx & 0x7F, ...f32ToBytes(val)];
      await sendCmd(CMD.LIVE_PARAM, raw);
    } catch (e) { /* timeout already logged */ }
  }

  /* ---- Backup Export / Guard 9 Import ---- */
  function exportBackup() {
    const lines = [BACKUP_OPEN, 'version=1', `count=${PRESET_COUNT}`];
    for (let s = 0; s < PRESET_COUNT; s++) {
      const p = state.presets[s];
      lines.push(`preset=${s + 1}|used=${p.used ? 1 : 0}|name=${p.name}|core=${p.core.map(fmtNum).join(',')}|ctrls=${p.ctrls.map(fmtNum).join(',')}`);
    }
    lines.push(BACKUP_CLOSE);
    const blob = new Blob([lines.join('\n') + '\n'], { type: 'text/plain' });
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = 'widesky-backup-v1.txt';
    a.click();
    log('Exported readable text backup (12 presets, 67 exact values each).');
  }

  async function importBackup(text) {
    const lines = text.split(/\r?\n/).map(s => s.trim()).filter(Boolean);
    if (lines[0] !== BACKUP_OPEN || lines[lines.length - 1] !== BACKUP_CLOSE) {
      alert('Backup rejected: missing opening or ending marker.'); return;
    }
    const verLine = lines.find(l => l.startsWith('version='));
    const cntLine = lines.find(l => l.startsWith('count='));
    const ver = verLine ? Number(verLine.split('=')[1]) : NaN;
    const cnt = cntLine ? Number(cntLine.split('=')[1]) : NaN;
    if (!Number.isInteger(ver)) { alert('Backup rejected: invalid version.'); return; }
    if (ver > 1) { alert(`Backup rejected: newer unknown version (${ver}). Presets untouched.`); return; }
    if (ver === 1 && cnt !== PRESET_COUNT) { alert(`Backup rejected: expected count=${PRESET_COUNT}, got ${cnt}.`); return; }

    let fill = 0, drop = 0, clamp = 0, replace = 0;
    const parsed = Array.from({ length: PRESET_COUNT }, (_, i) => { fill++; return makeFactoryPreset(i); });
    const pLines = lines.filter(l => l.startsWith('preset='));
    for (const l of pLines) {
      const kv = {};
      for (const part of l.split('|')) { const eq = part.indexOf('='); kv[part.slice(0, eq)] = part.slice(eq + 1); }
      const slot = Number(kv.preset) - 1;
      if (!Number.isInteger(slot) || slot < 0 || slot >= PRESET_COUNT) { drop++; continue; }
      const nm = kv.name || '';
      if (!isNameValid(nm)) { alert(`Backup rejected: invalid preset name "${nm}" at slot ${slot + 1}.`); return; }
      const core = (kv.core || '').split(',').map(Number);
      const ctrls = (kv.ctrls || '').split(',').map(Number);
      if (core.length !== CORE_COUNT || core.some(v => !Number.isFinite(v))) {
        if (ver < 1) { clamp++; } else { alert(`Backup rejected: corrupt core values at slot ${slot + 1}.`); return; }
      }
      if (ver === 1 && (ctrls.length !== CTRL_TOTAL || ctrls.some(v => !Number.isFinite(v)))) {
        alert(`Backup rejected: expected ${CTRL_TOTAL} control values at slot ${slot + 1}.`); return;
      }
      const m = Math.max(0, Math.min(11, Math.round(core[0])));
      if (m !== core[0]) clamp++;
      core[0] = m;
      const ms = MACHINES[m];
      if (core[1] < ms.min || core[1] > ms.max) {
        if (ver < 1) { core[1] = Math.max(ms.min, Math.min(ms.max, core[1])); clamp++; }
        else { alert(`Backup rejected: decay out of range at slot ${slot + 1}.`); return; }
      }
      const st = Math.round(core[6]);
      if (st < 0 || st > 5) {
        if (ver < 1) { core[6] = 1; clamp++; }
        else { alert(`Backup rejected: forbidden packed state ${st} at slot ${slot + 1}.`); return; }
      }
      const cArr = defaultCtrls();
      for (let i = 0; i < Math.min(CTRL_TOTAL, ctrls.length); i++) cArr[i] = Number.isFinite(ctrls[i]) ? ctrls[i] : cArr[i];
      if (ctrls.length < CTRL_TOTAL) fill += (CTRL_TOTAL - ctrls.length);
      parsed[slot] = { used: kv.used === '1' ? 1 : 0, name: nm, core, ctrls: cArr };
      fill--; replace++;
    }
    if (ver < 1) {
      if (!confirm(`Older backup v${ver} converted to v1:\nfill=${fill}, drop=${drop}, clamp=${clamp}, replace=${replace}\nProceed to restore?`)) return;
    }
    state.presets = parsed;
    renderPresets();
    if (isConnected()) {
      for (let s = 0; s < PRESET_COUNT; s++) {
        const ok = await writePresetToBox(s, state.presets[s], CMD.WRITE_ALL);
        if (!ok) { log(`Restore stopped at slot ${s + 1}.`); return; }
      }
      log(`Restored all ${PRESET_COUNT} presets to Box (verified by ACK).`);
    } else {
      log(`Validated backup locally (fill=${fill}, drop=${drop}, clamp=${clamp}, replace=${replace}). Connect to write to Box.`);
    }
  }

  /* ---- UI Rendering ---- */
  function renderPresets() {
    const list = $('presetList'); list.innerHTML = '';
    const dst = $('copyDstSel'); const prevDst = dst.value || '0'; dst.innerHTML = '';
    for (let i = 0; i < PRESET_COUNT; i++) {
      const p = state.presets[i];
      const div = document.createElement('div');
      div.className = 'preset-item' + (i === state.selectedSlot ? ' sel' : '');
      const mname = MACHINES[Math.round(p.core[0]) || 0].name;
      div.innerHTML = `<span class="idx">${String(i + 1).padStart(2, '0')}</span>
        <span class="nm">${p.used ? p.name : '(empty)'}</span>
        <span class="mtag">${i === state.activeSlot ? 'ACTIVE · ' : ''}${mname}</span>`;
      div.onclick = async () => {
        state.selectedSlot = i;
        $('renameInput').value = p.name;
        renderPresets();
        if (isConnected()) {
          await sendCmd(CMD.LOAD_PRESET, [i]);
          log(`Loaded preset ${i + 1} (${p.name}) on Box.`);
        }
      };
      list.appendChild(div);
      const opt = document.createElement('option'); opt.value = i; opt.textContent = `Slot ${i + 1}`; dst.appendChild(opt);
    }
    dst.value = prevDst;
  }

  function makeSlider(parent, label, val, min, max, step, unit, dimmed, onChange) {
    const d = document.createElement('div');
    d.className = 'ctrl' + (dimmed ? ' dim' : '');
    const lbl = document.createElement('label');
    const nm = document.createElement('span'); nm.textContent = label;
    const vs = document.createElement('strong'); vs.textContent = `${fmtNum(val)} ${unit}`;
    lbl.append(nm, vs);
    const inp = document.createElement('input');
    inp.type = 'range'; inp.min = min; inp.max = max; inp.step = step; inp.value = val;
    inp.oninput = () => { const v = Number(inp.value); vs.textContent = `${fmtNum(v)} ${unit}`; onChange(v); };
    d.append(lbl, inp);
    parent.appendChild(d);
  }

  function renderLive() {
    const m = Math.max(0, Math.min(11, Math.round(state.live.core[0])));
    const ms = MACHINES[m];
    $('machineSel').value = String(m);
    const ab = $('approxBadge');
    if (ms.approx) { ab.style.display = 'inline-block'; ab.textContent = ms.approx; } else { ab.style.display = 'none'; }

    const st = Math.round(state.live.core[6]) & 7;
    const on = !!(st & 1), frz = !!(st & 2), inf = !!(st & 4);
    $('btnReverb').textContent = `Reverb: ${on ? 'ON' : 'OFF'}`;
    $('btnReverb').className = on ? 'active-on' : '';
    $('btnFreeze').textContent = `Freeze: ${frz ? 'ON' : 'OFF'}`;
    $('btnFreeze').className = frz ? 'active-frz' : '';
    $('btnInfinite').textContent = `Infinite: ${inf ? 'ON' : 'OFF'}`;
    $('btnInfinite').className = inf ? 'active-inf' : '';

    const cg = $('coreGrid'); cg.innerHTML = '';
    makeSlider(cg, 'Decay (RT60)', state.live.core[1], ms.min, ms.max, state.live.core[1] < 1000 ? 10 : 50, 'ms', false, v => {
      state.live.core[1] = v; sendLiveParam(1, v);
    });
    makeSlider(cg, 'Pre-delay', state.live.core[2], 0, 1500, 1, 'ms', false, v => {
      state.live.core[2] = v; sendLiveParam(2, v);
    });
    makeSlider(cg, 'Mix (75% = equal)', state.live.core[3], 0, 100, 1, '%', false, v => {
      state.live.core[3] = v; sendLiveParam(3, v);
    });
    makeSlider(cg, 'Tone (50% balanced)', state.live.core[4], 0, 100, 1, '%', false, v => {
      state.live.core[4] = v; sendLiveParam(4, v);
    });
    makeSlider(cg, ms.modFixed ? 'Modulation (Fixed)' : 'Modulation', state.live.core[5], 0, 100, 1, '%', ms.modFixed, v => {
      state.live.core[5] = v; sendLiveParam(5, v);
    });

    const mg = $('ctrlGrid'); mg.innerHTML = '';
    for (let c = 0; c < 5; c++) {
      const [name, min, max, , unit] = ms.ctrls[c];
      const cur = state.live.ctrls[m * 5 + c];
      if (unit === 'st' || unit === 'nl' || unit === 'int') {
        const d = document.createElement('div'); d.className = 'ctrl';
        const lbl = document.createElement('label'); lbl.innerHTML = `<span>${name}</span><strong>${cur}</strong>`;
        const sel = document.createElement('select'); sel.style.width = '100%';
        const opts = unit === 'st' ? SHIMMER_SEMI.map(x => [x, `${x > 0 ? '+' : ''}${x} st`])
                   : unit === 'nl' ? NL_SHAPES.map((x, i) => [i, x])
                   : [[2, '2 heads'], [3, '3 heads'], [4, '4 heads']];
        for (const [val, txt] of opts) {
          const o = document.createElement('option'); o.value = val; o.textContent = txt;
          if (Math.round(cur) === val) o.selected = true;
          sel.appendChild(o);
        }
        sel.onchange = () => { const v = Number(sel.value); state.live.ctrls[m * 5 + c] = v; sendLiveParam(6 + c, v); };
        d.append(lbl, sel); mg.appendChild(d);
      } else {
        makeSlider(mg, name, cur, min, max, 1, unit, false, v => {
          state.live.ctrls[m * 5 + c] = v; sendLiveParam(6 + c, v);
        });
      }
    }
  }

  /* ---- Wire Controls ---- */
  function init() {
    const msel = $('machineSel');
    MACHINES.forEach((m, i) => {
      const o = document.createElement('option'); o.value = i; o.textContent = `${i + 1}. ${m.name}`; msel.appendChild(o);
    });
    msel.onchange = () => {
      const nm = Number(msel.value);
      state.live.core[0] = nm;
      state.live.core[1] = Math.max(MACHINES[nm].min, Math.min(MACHINES[nm].max, state.live.core[1]));
      state.live.core[2] = MACHINES[nm].facPre;
      renderLive(); sendLiveParam(0, nm);
    };
    $('btnUsb').onclick = connectUsb;
    $('midiInSel').onchange = selectMidiPorts;
    $('midiOutSel').onchange = selectMidiPorts;
    $('btnBle').onclick = connectBle;
    $('btnSync').onclick = async () => {
      try {
        await sendCmd(CMD.GET_INFO, []);
        await sendCmd(CMD.READ_LIVE, []);
        for (let i = 0; i < PRESET_COUNT; i++) {
          await sendCmd(CMD.READ_ONE, [i]);
          await new Promise(r => setTimeout(r, 150));
        }
        log('Synced info, live state, and 12 presets from Box.');
      } catch (e) {}
    };
    $('btnReverb').onclick = async () => {
      const st = (Math.round(state.live.core[6]) & 7) ^ 1;
      state.live.core[6] = st; renderLive();
      if (isConnected()) await sendCmd(CMD.SET_STATE, [st]);
    };
    $('btnFreeze').onclick = async () => {
      let st = Math.round(state.live.core[6]) & 7;
      st = (st & 2) ? (st & ~2) : ((st & ~4) | 2);
      state.live.core[6] = st; renderLive();
      if (isConnected()) await sendCmd(CMD.SET_STATE, [st]);
    };
    $('btnInfinite').onclick = async () => {
      let st = Math.round(state.live.core[6]) & 7;
      st = (st & 4) ? (st & ~4) : ((st & ~2) | 4);
      state.live.core[6] = st; renderLive();
      if (isConnected()) await sendCmd(CMD.SET_STATE, [st]);
    };
    $('btnLoad').onclick = async () => {
      await sendCmd(CMD.LOAD_PRESET, [state.selectedSlot]);
      state.activeSlot = state.selectedSlot; renderPresets();
    };
    $('btnSave').onclick = async () => {
      const p = state.presets[state.selectedSlot];
      p.used = 1;
      p.core = [...state.live.core];
      p.ctrls = [...state.live.ctrls];
      renderPresets();
      if (isConnected()) {
        const ok = await writePresetToBox(state.selectedSlot, p, CMD.WRITE_ONE);
        if (ok) { await sendCmd(CMD.READ_ONE, [state.selectedSlot]); log(`Saved slot ${state.selectedSlot + 1} (direct overwrite) & read back.`); }
      }
    };
    $('btnRename').onclick = async () => {
      const nm = $('renameInput').value;
      if (!isNameValid(nm)) { alert('Invalid name: max 16 chars, allowed A-Z a-z 0-9 space - _ +'); return; }
      state.presets[state.selectedSlot].name = nm; renderPresets();
      if (isConnected()) {
        const raw = [state.selectedSlot, nm.length, ...Array.from(nm).map(c => c.charCodeAt(0))];
        await sendCmd(CMD.RENAME, raw);
        await sendCmd(CMD.READ_ONE, [state.selectedSlot]);
      }
    };
    $('btnDelete').onclick = async () => {
      state.presets[state.selectedSlot].used = 0; state.presets[state.selectedSlot].name = ''; renderPresets();
      if (isConnected()) await sendCmd(CMD.DELETE, [state.selectedSlot]);
    };
    $('btnCopy').onclick = async () => {
      const dst = Number($('copyDstSel').value);
      state.presets[dst] = JSON.parse(JSON.stringify(state.presets[state.selectedSlot]));
      renderPresets();
      if (isConnected()) { await sendCmd(CMD.COPY_PRESET, [state.selectedSlot, dst]); await sendCmd(CMD.READ_ONE, [dst]); }
    };
    $('btnUp').onclick = async () => {
      if (state.selectedSlot <= 0) return;
      const from = state.selectedSlot, to = from - 1;
      const t = state.presets[from]; state.presets[from] = state.presets[to]; state.presets[to] = t;
      state.selectedSlot = to; renderPresets();
      if (isConnected()) await sendCmd(CMD.REORDER, [from, to]);
    };
    $('btnDown').onclick = async () => {
      if (state.selectedSlot >= PRESET_COUNT - 1) return;
      const from = state.selectedSlot, to = from + 1;
      const t = state.presets[from]; state.presets[from] = state.presets[to]; state.presets[to] = t;
      state.selectedSlot = to; renderPresets();
      if (isConnected()) await sendCmd(CMD.REORDER, [from, to]);
    };
    $('btnSetMidiCh').onclick = async () => {
      const ch = Number($('midiChSel').value);
      const label = ch === 0 ? 'Omni (0)' : `Channel ${ch}`;
      if (!confirm(`WARNING: This writes the Resona pedal's GLOBAL MIDI channel setting (RESONA_SETTING_MIDI_CHANNEL) to ${label}. This affects all apps on the pedal. Continue?`)) return;
      await sendCmd(CMD.SET_MIDI_CH, [ch]);
      await sendCmd(CMD.GET_INFO, []);
    };
    $('btnExport').onclick = exportBackup;
    $('fileImport').onchange = async ev => {
      const f = ev.target.files && ev.target.files[0];
      if (f) await importBackup(await f.text());
      ev.target.value = '';
    };
    $('renameInput').value = state.presets[0].name;
    renderPresets(); renderLive(); updateConnUI();
    log('WideSky Companion Editor ready. Connect USB/MIDI or Web Bluetooth (via http://localhost).');
  }
  init();
})();
