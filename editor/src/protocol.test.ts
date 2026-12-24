import { describe, expect, it } from 'vitest'
import { CMD, DEFAULT_LIM, MACHINES, clamp, dec7, defaultCtrls, enc7, f32, factory, fmt, frame, parse, rf32, validName } from './protocol'

describe('protocol.ts', () => {
  it('defines all 12 machines and 60 machine controls with expected flags', () => {
    expect(MACHINES).toHaveLength(12)
    expect(defaultCtrls()).toHaveLength(60)
    expect(MACHINES[1].facPre).toBe(10)
    expect(MACHINES[6].facPre).toBe(25)
    expect(MACHINES[6].max).toBe(50000)
    expect(MACHINES[11].name).toBe('Reflections')
    expect(MACHINES[11].modFixed).toBe(true)
    expect(MACHINES.filter((m) => m.modFixed)).toHaveLength(1)
  })

  it('round-trips 7-bit SysEx packing across boundary lengths', () => {
    for (const len of [0, 1, 2, 6, 7, 8, 15, 132, 164, 200]) {
      const src = Array.from({ length: len }, (_, i) => (i * 73 + 0xA5) & 0xFF)
      const packed = enc7(src)
      expect(packed.every((b) => b >= 0 && b <= 127)).toBe(true)
      const unpacked = dec7(packed)
      expect(unpacked).not.toBeNull()
      expect(unpacked!.slice(0, len)).toEqual(src)
    }
    expect(dec7([0, 128, 1])).toBeNull()
  })

  it('round-trips IEEE-754 little-endian floats', () => {
    for (const v of [0, 1, -12, 12.5, 35, 95, 50000, 0.125]) {
      const bytes = f32(v)
      expect(bytes).toHaveLength(4)
      expect(rf32(bytes, 0)).toBeCloseTo(v, 5)
    }
  })

  it('builds and parses SysEx frames within 256 bytes and rejects corrupted checksums', () => {
    const raw = Array.from({ length: 164 }, (_, i) => i & 0xFF)
    const fr = frame(CMD.PRESET_DATA, 42, raw)
    expect(fr.length).toBeLessThanOrEqual(256)
    expect(fr[0]).toBe(0xF0)
    expect(fr[fr.length - 1]).toBe(0xF7)

    let badChecksum = 0
    const parsed = parse(fr, () => { badChecksum++ })
    expect(parsed).not.toBeNull()
    expect(badChecksum).toBe(0)
    expect(parsed!.cmd).toBe(CMD.PRESET_DATA)
    expect(parsed!.seq).toBe(42)
    expect(parsed!.raw.slice(0, 164)).toEqual(raw)

    const corrupted = new Uint8Array(fr)
    corrupted[10] ^= 0x01
    expect(parse(corrupted, () => { badChecksum++ })).toBeNull()
    expect(badChecksum).toBe(1)

    expect(parse(new Uint8Array([0xF0, 0x7D, 0xF7]))).toBeNull()
  })

  it('validates preset names and builds factory presets with limiter OFF defaults', () => {
    expect(validName('WideSky_01-a+b')).toBe(true)
    expect(validName('')).toBe(true)
    expect(validName('1234567890123456')).toBe(true)
    expect(validName('12345678901234567')).toBe(false)
    expect(validName('Bad|Pipe')).toBe(false)
    expect(validName('Bad/Slash')).toBe(false)

    expect(DEFAULT_LIM).toEqual({ on: 0, ceil: 95, knee: 70 })
    const hall = factory(1)
    expect(hall.name).toBe('Hall')
    expect(hall.core[1]).toBe(3500)
    expect(hall.lim).toEqual({ on: 0, ceil: 95, knee: 70 })

    const swell = factory(4)
    expect(swell.ctrls[20]).toBe(300)

    const cloud = factory(6)
    expect(cloud.core[1]).toBe(12000)

    expect(clamp(150, 0, 100)).toBe(100)
    expect(fmt(12.5)).toBe('12.5')
  })
})
