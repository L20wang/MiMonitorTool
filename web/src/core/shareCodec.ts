import {
  defaultPictureSlotValues,
  defaultSharedValues,
  modelDisplayName,
  type MonitorModel,
  type PresetGroup,
  type PresetOptions,
  type ShareCodeMetadata,
  type SystemHdrAction,
} from '../types/monitor.ts'

// Bit-for-bit identical 39-entry table matching windows/PresetEngine.cpp and macos/Sources/Core/PresetEngine.swift
const SHARE_KEY_TABLE: ReadonlyArray<readonly [number, string]> = [
  [1, 'picture_mode'],
  [2, 'light_sensor'],
  [3, 'backlight'],
  [4, 'black_level'],
  [5, 'contrast'],
  [6, 'saturation'],
  [7, 'hue'],
  [8, 'sharpness'],
  [9, 'color_temp'],
  [10, 'red_gain'],
  [11, 'green_gain'],
  [12, 'blue_gain'],
  [13, 'local_dimming'],
  [14, 'hdr_tone_mapping'],
  [15, 'dynamic_definition'],
  [16, 'black_stretch'],
  [17, 'memc'],
  [18, 'response_time'],
  [19, 'gamut'],
  [32, 'source'],
  [33, 'freesync'],
  [34, 'mode_320'],
  [35, 'crosshair'],
  [36, 'dynamic_crosshair'],
  [37, 'sniper_scope'],
  [38, 'sniper_night'],
  [39, 'fps_counter'],
  [40, 'fps_counter_legacy'],
  [41, 'stopwatch'],
  [42, 'game_timer'],
  [43, 'light_mode'],
  [44, 'light_brightness'],
  [45, 'light_temp'],
  [46, 'light_color'],
  [47, 'back_light_mode'],
  [48, 'back_light_color'],
  [49, 'sound_output'],
  [50, 'volume'],
  [51, 'muted'],
]

const KEY_TO_ID = new Map<string, number>(SHARE_KEY_TABLE.map(([id, name]) => [name, id]))
const ID_TO_KEY = new Map<number, string>(SHARE_KEY_TABLE.map(([id, name]) => [id, name]))
const B64_ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_'
const PREFIX_LOWER = 'gprou:'
const textEncoder = new TextEncoder()
const textDecoder = new TextDecoder()

function modelToCode(model: MonitorModel): number {
  if (model === '27u_2025') return 1
  if (model === '27u_2026') return 2
  if (model === '32u_2026') return 3
  return 0
}

function codeToModel(code: number): { model: MonitorModel; unknown: boolean } {
  if (code === 0) return { model: 'auto', unknown: false }
  if (code === 1) return { model: '27u_2025', unknown: false }
  if (code === 2) return { model: '27u_2026', unknown: false }
  if (code === 3) return { model: '32u_2026', unknown: false }
  return { model: 'auto', unknown: code !== 255 }
}

function sysHdrToInt(action: SystemHdrAction): number {
  if (action === 'sdr') return 1
  if (action === 'hdr') return 2
  return 0
}

function intToSysHdr(value: number): SystemHdrAction {
  if (value === 1) return 'sdr'
  if (value === 2) return 'hdr'
  return 'unchanged'
}

function truncateUtf8Bytes(text: string, maxBytes: number): Uint8Array {
  const bytes = textEncoder.encode(text)
  if (bytes.length <= maxBytes) return bytes
  let len = maxBytes
  while (len > 0 && (bytes[len] & 0xc0) === 0x80) len--
  return bytes.slice(0, len)
}

function crc16CcittFalse(bytes: Uint8Array, length: number): number {
  let crc = 0xffff
  for (let i = 0; i < length; i++) {
    crc ^= bytes[i] << 8
    for (let b = 0; b < 8; b++) {
      if ((crc & 0x8000) !== 0) {
        crc = ((crc << 1) ^ 0x1021) & 0xffff
      } else {
        crc = (crc << 1) & 0xffff
      }
    }
  }
  return crc
}

function appendVarint(out: number[], value: number): void {
  let v = value >>> 0
  while (v >= 0x80) {
    out.push((v & 0x7f) | 0x80)
    v >>>= 7
  }
  out.push(v)
}

function readVarint(data: Uint8Array, state: { pos: number }, end: number): number | null {
  let result = 0
  let shift = 0
  for (let i = 0; i < 5; i++) {
    if (state.pos >= end) return null
    const b = data[state.pos++]
    if (shift === 28 && (b & 0xf0) !== 0) return null
    result = (result | ((b & 0x7f) << shift)) >>> 0
    if ((b & 0x80) === 0) return result
    shift += 7
  }
  return null
}

function base64UrlEncode(data: Uint8Array): string {
  let out = ''
  let i = 0
  while (i + 3 <= data.length) {
    const triple = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2]
    out +=
      B64_ALPHABET[(triple >>> 18) & 0x3f] +
      B64_ALPHABET[(triple >>> 12) & 0x3f] +
      B64_ALPHABET[(triple >>> 6) & 0x3f] +
      B64_ALPHABET[triple & 0x3f]
    i += 3
  }
  const rem = data.length - i
  if (rem === 1) {
    const triple = data[i] << 16
    out += B64_ALPHABET[(triple >>> 18) & 0x3f] + B64_ALPHABET[(triple >>> 12) & 0x3f]
  } else if (rem === 2) {
    const triple = (data[i] << 16) | (data[i + 1] << 8)
    out +=
      B64_ALPHABET[(triple >>> 18) & 0x3f] +
      B64_ALPHABET[(triple >>> 12) & 0x3f] +
      B64_ALPHABET[(triple >>> 6) & 0x3f]
  }
  return out
}

function b64CharValue(code: number): number {
  if (code >= 65 && code <= 90) return code - 65
  if (code >= 97 && code <= 122) return code - 97 + 26
  if (code >= 48 && code <= 57) return code - 48 + 52
  if (code === 45) return 62 // -
  if (code === 95) return 63 // _
  return -1
}

function isB64UrlOrPad(code: number): boolean {
  return b64CharValue(code) >= 0 || code === 61 // '='
}

function base64UrlDecode(raw: string): Uint8Array | null {
  let end = raw.length
  while (end > 0 && raw.charCodeAt(end - 1) === 61) end--
  if (end === 0 || end % 4 === 1) return null
  const out: number[] = []
  let i = 0
  while (i + 4 <= end) {
    const a = b64CharValue(raw.charCodeAt(i))
    const b = b64CharValue(raw.charCodeAt(i + 1))
    const c = b64CharValue(raw.charCodeAt(i + 2))
    const d = b64CharValue(raw.charCodeAt(i + 3))
    if (a < 0 || b < 0 || c < 0 || d < 0) return null
    const triple = (a << 18) | (b << 12) | (c << 6) | d
    out.push((triple >>> 16) & 0xff, (triple >>> 8) & 0xff, triple & 0xff)
    i += 4
  }
  const rem = end - i
  if (rem === 2) {
    const a = b64CharValue(raw.charCodeAt(i))
    const b = b64CharValue(raw.charCodeAt(i + 1))
    if (a < 0 || b < 0) return null
    const triple = (a << 18) | (b << 12)
    out.push((triple >>> 16) & 0xff)
  } else if (rem === 3) {
    const a = b64CharValue(raw.charCodeAt(i))
    const b = b64CharValue(raw.charCodeAt(i + 1))
    const c = b64CharValue(raw.charCodeAt(i + 2))
    if (a < 0 || b < 0 || c < 0) return null
    const triple = (a << 18) | (b << 12) | (c << 6)
    out.push((triple >>> 16) & 0xff, (triple >>> 8) & 0xff)
  }
  return Uint8Array.from(out)
}

function writeSection(out: number[], map: Record<string, number>): void {
  const entries: Array<{ keyId: number; keyName: string; value: number }> = []
  for (const [k, v] of Object.entries(map)) {
    if (!Number.isFinite(v) || v < 0) continue
    entries.push({ keyId: KEY_TO_ID.get(k) ?? 0xff, keyName: k, value: Math.trunc(v) })
  }
  entries.sort((a, b) => {
    if (a.keyId !== b.keyId) return a.keyId - b.keyId
    return a.keyName < b.keyName ? -1 : a.keyName > b.keyName ? 1 : 0
  })
  const capped = entries.slice(0, 64)
  out.push(capped.length)
  for (const e of capped) {
    out.push(e.keyId)
    if (e.keyId === 0xff) {
      const keyBytes = truncateUtf8Bytes(e.keyName, 255)
      out.push(keyBytes.length)
      for (const b of keyBytes) out.push(b)
    }
    appendVarint(out, e.value)
  }
}

function readSection(data: Uint8Array, state: { pos: number }, end: number): Record<string, number> | null {
  if (state.pos >= end) return null
  const count = data[state.pos++]
  if (count > 64) return null
  const out: Record<string, number> = {}
  for (let i = 0; i < count; i++) {
    if (state.pos >= end) return null
    const keyId = data[state.pos++]
    let keyName: string | undefined
    if (keyId === 0xff) {
      if (state.pos >= end) return null
      const keyLen = data[state.pos++]
      if (state.pos + keyLen > end) return null
      keyName = textDecoder.decode(data.subarray(state.pos, state.pos + keyLen))
      state.pos += keyLen
    } else {
      keyName = ID_TO_KEY.get(keyId)
    }
    const val = readVarint(data, state, end)
    if (val === null) return null
    if (keyName && val <= 0x7fffffff) {
      out[keyName] = val
    }
  }
  return out
}

type BinaryDecodeResult =
  | { status: 'ok'; preset: PresetGroup; meta: ShareCodeMetadata }
  | { status: 'corrupt' }
  | { status: 'futureVersion' }

function decodeBinary(data: Uint8Array): BinaryDecodeResult {
  if (data.length < 10) return { status: 'corrupt' }
  const end = data.length - 2
  const expectedCrc = (data[end] << 8) | data[end + 1]
  const actualCrc = crc16CcittFalse(data, end)
  if (actualCrc !== expectedCrc) return { status: 'corrupt' }

  const state = { pos: 0 }
  const header = data[state.pos++]
  const version = (header >>> 4) & 0x0f
  if (version === 0) return { status: 'corrupt' }
  if (version > 1) return { status: 'futureVersion' }

  const hasExt = (header & 0x08) !== 0
  const sysHdr = header & 0x03
  if (sysHdr > 2) return { status: 'corrupt' }

  const modelCode = data[state.pos++]
  const osMajor = data[state.pos++]
  const optMask = data[state.pos++]
  const nameLen = data[state.pos++]
  if (nameLen > 60 || state.pos + nameLen > end) return { status: 'corrupt' }

  const name = textDecoder.decode(data.subarray(state.pos, state.pos + nameLen)) || '导入预设'
  state.pos += nameLen

  const sdrDiff = readSection(data, state, end)
  const hdrDiff = readSection(data, state, end)
  const sharedDiff = readSection(data, state, end)
  if (!sdrDiff || !hdrDiff || !sharedDiff) return { status: 'corrupt' }

  if (hasExt) {
    while (state.pos < end) {
      state.pos++ // TLV tag (unknown tags safely skipped)
      const extLen = readVarint(data, state, end)
      if (extLen === null || extLen > end - state.pos) return { status: 'corrupt' }
      state.pos += extLen
    }
  } else if (state.pos !== end) {
    return { status: 'corrupt' }
  }

  const { model, unknown } = codeToModel(modelCode)
  const options: PresetOptions = {
    picture: (optMask & 0x01) !== 0,
    displaySync: (optMask & 0x02) !== 0,
    gameTools: (optMask & 0x04) !== 0,
    screenLight: (optMask & 0x08) !== 0,
    audio: (optMask & 0x10) !== 0,
    inputSource: (optMask & 0x20) !== 0,
  }
  let sdr: Record<string, number> = {}
  let hdr: Record<string, number> = {}
  if (options.picture) {
    sdr = { ...defaultPictureSlotValues(model, false), ...sdrDiff }
    hdr = { ...defaultPictureSlotValues(model, true), ...hdrDiff }
  }
  const shared: Record<string, number> = { ...defaultSharedValues(model, options), ...sharedDiff }

  const preset: PresetGroup = {
    id: '',
    name,
    systemHdr: intToSysHdr(sysHdr),
    options,
    sdr,
    hdr,
    shared,
  }
  return {
    status: 'ok',
    preset,
    meta: { sourceModel: model, sourceOsMajor: osMajor, unknownSourceModel: unknown },
  }
}

function diffFromDefaults(
  full: Record<string, number>,
  defaults: Record<string, number>,
): Record<string, number> {
  const diff: Record<string, number> = {}
  for (const [k, v] of Object.entries(full)) {
    if (defaults[k] !== v) {
      diff[k] = v
    }
  }
  return diff
}

export function encodeShareCodeRaw(
  cleanPreset: PresetGroup,
  sourceModel: MonitorModel,
  sourceOsMajor = 0,
): string {
  const bin: number[] = []
  const sysHdr = sysHdrToInt(cleanPreset.systemHdr) & 0x03
  bin.push((1 << 4) | sysHdr)
  bin.push(modelToCode(sourceModel))
  bin.push(Math.min(Math.max(Math.trunc(sourceOsMajor), 0), 255))

  let optMask = 0
  if (cleanPreset.options.picture) optMask |= 0x01
  if (cleanPreset.options.displaySync) optMask |= 0x02
  if (cleanPreset.options.gameTools) optMask |= 0x04
  if (cleanPreset.options.screenLight) optMask |= 0x08
  if (cleanPreset.options.audio) optMask |= 0x10
  if (cleanPreset.options.inputSource) optMask |= 0x20
  bin.push(optMask)

  const nameBytes = truncateUtf8Bytes(cleanPreset.name, 60)
  bin.push(nameBytes.length)
  for (const b of nameBytes) bin.push(b)

  const sdrDiff = cleanPreset.options.picture
    ? diffFromDefaults(cleanPreset.sdr, defaultPictureSlotValues(sourceModel, false))
    : {}
  const hdrDiff = cleanPreset.options.picture
    ? diffFromDefaults(cleanPreset.hdr, defaultPictureSlotValues(sourceModel, true))
    : {}
  const sharedDiff = diffFromDefaults(
    cleanPreset.shared,
    defaultSharedValues(sourceModel, cleanPreset.options),
  )

  writeSection(bin, sdrDiff)
  writeSection(bin, hdrDiff)
  writeSection(bin, sharedDiff)

  const tmp = Uint8Array.from(bin)
  const crc = crc16CcittFalse(tmp, tmp.length)
  bin.push((crc >>> 8) & 0xff, crc & 0xff)
  return 'GPROU:' + base64UrlEncode(Uint8Array.from(bin))
}

export function formatShareText(
  presetName: string,
  shareCode: string,
  sourceModel: MonitorModel,
): string {
  if (!shareCode) return ''
  const singleLine = presetName.replace(/[\r\n]+/g, ' ').trim()
  const cleanName = singleLine || '未命名预设'
  if (sourceModel !== 'auto') {
    return `【${modelDisplayName(sourceModel)} · ${cleanName}】 ${shareCode}`
  }
  return `【${cleanName}】 ${shareCode}`
}

function matchesPrefixAt(text: string, idx: number): boolean {
  if (idx + PREFIX_LOWER.length > text.length) return false
  for (let j = 0; j < PREFIX_LOWER.length; j++) {
    let ch = text.charCodeAt(idx + j)
    if (ch >= 65 && ch <= 90) ch += 32
    if (ch !== PREFIX_LOWER.charCodeAt(j)) return false
  }
  return true
}

export function decodeShareCodes(text: string): {
  results: Array<{ preset: PresetGroup; meta: ShareCodeMetadata }>
  error: string
} {
  const results: Array<{ preset: PresetGroup; meta: ShareCodeMetadata }> = []
  let foundPrefix = false
  let sawFutureVersion = false
  let searchPos = 0

  while (searchPos + PREFIX_LOWER.length <= text.length) {
    let matchIdx = -1
    for (let i = searchPos; i + PREFIX_LOWER.length <= text.length; i++) {
      if (matchesPrefixAt(text, i)) {
        matchIdx = i
        break
      }
    }
    if (matchIdx < 0) break
    foundPrefix = true
    const payloadStart = matchIdx + PREFIX_LOWER.length
    searchPos = payloadStart

    const tryCandidate = (cand: string): { preset: PresetGroup; meta: ShareCodeMetadata } | null => {
      if (!cand) return null
      const decoded = base64UrlDecode(cand)
      if (!decoded) return null
      const res = decodeBinary(decoded)
      if (res.status === 'ok') return { preset: res.preset, meta: res.meta }
      if (res.status === 'futureVersion') sawFutureVersion = true
      return null
    }

    let contiguous = ''
    let c1End = payloadStart
    while (c1End < text.length && isB64UrlOrPad(text.charCodeAt(c1End))) {
      contiguous += text[c1End++]
    }
    const firstTry = tryCandidate(contiguous)
    if (firstTry) {
      results.push(firstTry)
      searchPos = c1End
      continue
    }

    let wrapped = ''
    let c2End = payloadStart
    for (let j = payloadStart; j < text.length; j++) {
      const code = text.charCodeAt(j)
      if (code === 32 || code === 9 || code === 13 || code === 10) continue
      if (matchesPrefixAt(text, j)) break
      if (!isB64UrlOrPad(code)) break
      wrapped += text[j]
      c2End = j + 1
    }
    if (wrapped !== contiguous) {
      const secondTry = tryCandidate(wrapped)
      if (secondTry) {
        results.push(secondTry)
        searchPos = c2End
        continue
      }
    }
  }

  if (results.length === 0) {
    if (!foundPrefix) return { results: [], error: '未找到 GPROU: 分享码' }
    if (sawFutureVersion) return { results: [], error: '分享码版本较新，请升级伴侣端后导入' }
    return { results: [], error: '分享码不完整或已损坏，请检查是否复制完整' }
  }
  return { results, error: '' }
}

export function decodeShareCode(text: string): {
  result: { preset: PresetGroup; meta: ShareCodeMetadata } | null
  error: string
} {
  const all = decodeShareCodes(text)
  return { result: all.results[0] ?? null, error: all.error }
}
