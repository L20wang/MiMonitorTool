import {
  capabilitiesFor,
  defaultPictureSlotValues,
  defaultSharedValues,
  isGamePictureMode,
  isHdrPictureMode,
  isValidSource,
  parseOsMajorVersion,
  primaryPictureMode,
  targetPictureModeFor,
  type MonitorModel,
  type MonitorState,
  type PresetDocument,
  type PresetGroup,
  type PresetImportResult,
  type PresetOptions,
  type SystemHdrAction,
} from '../types/monitor.ts'
import { decodeShareCodes, encodeShareCodeRaw, formatShareText } from './shareCodec.ts'

export { defaultPictureSlotValues, defaultSharedValues, formatShareText }

const VALID_COLOR_TEMPS = new Set([0, 1, 2, 3, 4, 5, 8])
const VALID_SNIPER_SCOPES = new Set([0, 1, 3, 5, 7, 10])
const VALID_GAME_TIMERS = new Set([0, 60, 300, 1800, 3600])
const VALID_SOUND_OUTPUTS = new Set([0, 5, 8])

function clamp(v: number, lo: number, hi: number): number {
  return Math.min(Math.max(Math.trunc(v), lo), hi)
}

export function keyOptionGroup(key: string): keyof PresetOptions {
  if (key === 'source') return 'inputSource'
  if (key === 'freesync' || key === 'mode_320') return 'displaySync'
  if (
    key === 'crosshair' ||
    key === 'dynamic_crosshair' ||
    key === 'sniper_scope' ||
    key === 'sniper_night' ||
    key === 'fps_counter' ||
    key === 'fps_counter_legacy' ||
    key === 'black_stretch' ||
    key === 'stopwatch' ||
    key === 'game_timer'
  ) {
    return 'gameTools'
  }
  if (
    key === 'light_mode' ||
    key === 'light_brightness' ||
    key === 'light_temp' ||
    key === 'light_color' ||
    key === 'back_light_mode' ||
    key === 'back_light_color'
  ) {
    return 'screenLight'
  }
  if (key === 'sound_output' || key === 'volume' || key === 'muted') return 'audio'
  return 'picture'
}

export function isPictureKey(key: string): boolean {
  return keyOptionGroup(key) === 'picture'
}

export function sanitizePresetValue(key: string, raw: number): number | null {
  if (!Number.isFinite(raw)) return null
  const v = Math.trunc(raw)
  switch (key) {
    case 'picture_mode': return v >= 0 && v <= 76 ? v : null
    case 'light_sensor':
    case 'dynamic_definition':
    case 'freesync':
    case 'mode_320':
    case 'dynamic_crosshair':
    case 'sniper_night':
    case 'fps_counter_legacy':
    case 'stopwatch':
    case 'muted':
      return clamp(v, 0, 1)
    case 'backlight': return clamp(v, 1, 100)
    case 'black_level':
    case 'contrast':
    case 'saturation':
    case 'hue':
    case 'sharpness':
    case 'volume':
      return clamp(v, 0, 100)
    case 'color_temp': return VALID_COLOR_TEMPS.has(v) ? v : null
    case 'red_gain':
    case 'green_gain':
    case 'blue_gain':
      return clamp(v, 524, 1524)
    case 'local_dimming':
    case 'hdr_tone_mapping':
    case 'black_stretch':
      return clamp(v, 0, 3)
    case 'memc':
    case 'light_mode':
    case 'light_color':
      return clamp(v, 0, 4)
    case 'response_time': return clamp(v, 1, 3)
    case 'gamut': return clamp(v, 0, 7)
    case 'source': return isValidSource(v) ? v : null
    case 'crosshair':
    case 'back_light_mode':
      return clamp(v, 0, 5)
    case 'sniper_scope': return VALID_SNIPER_SCOPES.has(v) ? v : null
    case 'fps_counter':
    case 'light_temp':
      return clamp(v, 0, 2)
    case 'game_timer': return VALID_GAME_TIMERS.has(v) ? v : null
    case 'light_brightness': return clamp(v, 0, 14)
    case 'back_light_color': return clamp(v, 0, 11)
    case 'sound_output': return VALID_SOUND_OUTPUTS.has(v) ? v : null
    default: return null
  }
}

export function isKeySupportedByModel(key: string, value: number, targetModel: MonitorModel): boolean {
  if (targetModel === 'auto') return true
  const caps = capabilitiesFor(targetModel)
  if (key === 'dynamic_definition') return caps.hasDynamicDefinition
  if (key === 'black_stretch') return caps.hasBlackStretch
  if (key === 'game_timer') return caps.hasGameTimer
  if (key === 'stopwatch') return caps.hasStopwatch
  if (key === 'fps_counter') return !caps.fpsBinaryOnly
  if (key === 'fps_counter_legacy') return caps.fpsBinaryOnly
  if (key === 'light_mode' || key === 'light_brightness' || key === 'light_temp' || key === 'light_color') {
    return !caps.hasBackRgbLight
  }
  if (key === 'back_light_mode' || key === 'back_light_color') return caps.hasBackRgbLight
  if (key === 'source' && value === 30) return caps.hasUsbC
  if (key === 'sound_output' && value === 8) return caps.hasEarc
  return true
}

export function pruneInactiveSharedSubkeys(shared: Record<string, number>): void {
  if (shared.light_mode !== undefined) {
    const lm = shared.light_mode
    if (lm !== 0 && lm !== 2) delete shared.light_brightness
    if (lm !== 0) delete shared.light_temp
    if (lm !== 2) delete shared.light_color
  } else {
    delete shared.light_brightness
    delete shared.light_temp
    delete shared.light_color
  }

  if (shared.back_light_mode !== undefined) {
    const blm = shared.back_light_mode
    if (blm !== 1 && blm !== 2) delete shared.back_light_color
  } else {
    delete shared.back_light_color
  }
}

export function sanitizePresetForExport(
  preset: PresetGroup,
  sourceModel: MonitorModel = 'auto',
): PresetGroup {
  const cleanSlot = (src: Record<string, number>, isHdr: boolean): Record<string, number> => {
    const dst: Record<string, number> = {}
    if (!preset.options.picture) return dst
    for (const [k, v] of Object.entries(src)) {
      if (!isPictureKey(k)) continue
      const clamped = sanitizePresetValue(k, v)
      if (clamped !== null && isKeySupportedByModel(k, clamped, sourceModel)) dst[k] = clamped
    }
    if (!isHdr) delete dst.hdr_tone_mapping
    if (dst.color_temp !== 3) {
      delete dst.red_gain
      delete dst.green_gain
      delete dst.blue_gain
    }
    return dst
  }

  const shared: Record<string, number> = {}
  for (const [k, v] of Object.entries(preset.shared)) {
    const group = keyOptionGroup(k)
    if (group === 'picture' || !preset.options[group]) continue
    const clamped = sanitizePresetValue(k, v)
    if (clamped !== null && isKeySupportedByModel(k, clamped, sourceModel)) shared[k] = clamped
  }
  pruneInactiveSharedSubkeys(shared)

  return {
    id: '',
    name: preset.name.trim() || '未命名预设',
    systemHdr: preset.systemHdr,
    options: { ...preset.options },
    sdr: cleanSlot(preset.sdr, false),
    hdr: cleanSlot(preset.hdr, true),
    shared,
  }
}

export function encodeShareCode(
  preset: PresetGroup,
  sourceModel: MonitorModel,
  sourceOsMajor = 0,
): string {
  return encodeShareCodeRaw(sanitizePresetForExport(preset, sourceModel), sourceModel, sourceOsMajor)
}

export function encodeShareText(
  preset: PresetGroup,
  sourceModel: MonitorModel,
  sourceOsMajor = 0,
): string {
  const code = encodeShareCode(preset, sourceModel, sourceOsMajor)
  return formatShareText(preset.name, code, sourceModel)
}

export function composePresetPayload(
  preset: PresetGroup,
  isHdr: boolean,
  model: MonitorModel = 'auto',
): Record<string, number> {
  const out: Record<string, number> = {}
  if (preset.options.picture) {
    const primary = isHdr ? preset.hdr : preset.sdr
    const fallback = isHdr ? preset.sdr : preset.hdr
    const hasPrimary = Object.keys(primary).length > 0
    if (hasPrimary) {
      for (const [k, v] of Object.entries(primary)) {
        out[k] = k === 'picture_mode' ? resolveTargetPictureMode(v, isHdr) : v
      }
    } else if (Object.keys(fallback).length > 0) {
      if (fallback.picture_mode !== undefined) {
        out.picture_mode = resolveTargetPictureMode(fallback.picture_mode, isHdr)
      }
      if (fallback.backlight !== undefined) out.backlight = fallback.backlight
      if (fallback.local_dimming !== undefined) out.local_dimming = fallback.local_dimming
      if (fallback.color_temp !== undefined) out.color_temp = fallback.color_temp
      if (fallback.gamut !== undefined) out.gamut = fallback.gamut
      if (fallback.response_time !== undefined) out.response_time = fallback.response_time
    }
    if (!isHdr) delete out.hdr_tone_mapping
    const effectiveMode = out.picture_mode ?? (isHdr ? 18 : 14)
    if (!isGamePictureMode(effectiveMode)) {
      // Picture modes outside game keep crosshair/scope skipped inside MonitorController too
    }
  }
  for (const [k, v] of Object.entries(preset.shared)) {
    const group = keyOptionGroup(k)
    if (group === 'picture' || !preset.options[group]) continue
    out[k] = v
  }
  if (model !== 'auto') {
    for (const [k, v] of Object.entries(out)) {
      if (!isKeySupportedByModel(k, v, model)) delete out[k]
    }
  }
  return out
}

export function resolveTargetPictureMode(mode: number, isHdr: boolean): number {
  const kind = primaryPictureMode(mode)
  if (kind) return targetPictureModeFor(kind, isHdr)
  return isHdr ? (isHdrPictureMode(mode) ? mode : 18) : (isHdrPictureMode(mode) ? 14 : mode)
}

export function optionsSummaryText(opts: PresetOptions): string {
  const labels: string[] = []
  if (opts.picture) labels.push('画面')
  if (opts.displaySync) labels.push('同步')
  if (opts.gameTools) labels.push('游戏')
  if (opts.screenLight) labels.push('灯效')
  if (opts.audio) labels.push('音频')
  if (opts.inputSource) labels.push('信号源')
  return labels.length > 0 ? labels.join(' · ') : '无'
}

export function defaultPresets(model: MonitorModel = 'auto'): PresetGroup[] {
  const makePreset = (
    id: string,
    name: string,
    systemHdr: SystemHdrAction,
    options: PresetOptions,
    sdrOverrides: Record<string, number>,
    hdrOverrides: Record<string, number>,
    sharedOverrides: Record<string, number>,
  ): PresetGroup => {
    const sdr = { ...defaultPictureSlotValues(model, false), ...sdrOverrides }
    const hdr = { ...defaultPictureSlotValues(model, true), ...hdrOverrides }
    const shared = { ...defaultSharedValues(model, options), ...sharedOverrides }
    pruneInactiveSharedSubkeys(shared)
    return {
      id,
      name,
      showInQuickPanel: true,
      systemHdr,
      options: { ...options },
      sdr,
      hdr,
      shared,
    }
  }

  const knownModel = model !== 'auto'
  const caps = capabilitiesFor(model)

  const officeOpts: PresetOptions = {
    picture: true, displaySync: true, gameTools: true, screenLight: true, audio: false, inputSource: false,
  }
  const officeShared: Record<string, number> = {}
  if (knownModel && !caps.hasBackRgbLight) {
    officeShared.light_mode = 0
    officeShared.light_brightness = 8
    officeShared.light_temp = 1
  }

  const fpsOpts: PresetOptions = {
    picture: true, displaySync: true, gameTools: true, screenLight: true, audio: false, inputSource: false,
  }
  const fpsShared: Record<string, number> = { freesync: 1, crosshair: 1, dynamic_crosshair: 1 }
  if (knownModel) {
    if (caps.fpsBinaryOnly) fpsShared.fps_counter_legacy = 1
    else fpsShared.fps_counter = 1
    if (caps.hasBackRgbLight) fpsShared.back_light_mode = 5
    else fpsShared.light_mode = 1
  }

  const cinemaOpts: PresetOptions = {
    picture: true, displaySync: true, gameTools: true, screenLight: true, audio: false, inputSource: false,
  }
  const cinemaShared: Record<string, number> = {}
  if (knownModel) {
    if (caps.hasBackRgbLight) cinemaShared.back_light_mode = 5
    else cinemaShared.light_mode = 1
  }

  const nightOpts: PresetOptions = {
    picture: true, displaySync: false, gameTools: false, screenLight: true, audio: false, inputSource: false,
  }
  const nightShared: Record<string, number> = {}
  if (knownModel) {
    if (!caps.hasBackRgbLight) {
      nightShared.light_mode = 0
      nightShared.light_brightness = 4
      nightShared.light_temp = 2
    } else {
      nightShared.back_light_mode = 1
      nightShared.back_light_color = 6
    }
  }

  return [
    makePreset(
      'office',
      '日常办公',
      'unchanged',
      officeOpts,
      { backlight: 45, gamut: 3 },
      { backlight: 65 },
      officeShared,
    ),
    makePreset(
      'fps',
      'FPS 竞技',
      'unchanged',
      fpsOpts,
      {
        picture_mode: 10, backlight: 80, local_dimming: 1,
        color_temp: 0, response_time: 3,
        black_level: 55, contrast: 55, saturation: 55,
      },
      {
        picture_mode: 16, backlight: 100, local_dimming: 3,
        response_time: 3, hdr_tone_mapping: 1,
      },
      fpsShared,
    ),
    makePreset(
      'cinema',
      'HDR 影院',
      'hdr',
      cinemaOpts,
      {
        picture_mode: 9, backlight: 65, local_dimming: 3,
        color_temp: 2, gamut: 6, memc: 1,
      },
      {
        picture_mode: 17, backlight: 100, local_dimming: 3, color_temp: 2,
      },
      cinemaShared,
    ),
    makePreset(
      'night',
      '夜间护眼',
      'unchanged',
      nightOpts,
      {
        backlight: 18, local_dimming: 1, color_temp: 2,
        gamut: 3, black_level: 48, contrast: 48,
      },
      {
        backlight: 30, color_temp: 2,
      },
      nightShared,
    ),
  ]
}

export function generateUniqueId(existing: PresetGroup[], prefix = 'preset'): string {
  const used = new Set(existing.map((p) => p.id))
  for (let i = 1; i < 10000; i++) {
    const cand = `${prefix}_${i}`
    if (!used.has(cand)) return cand
  }
  return `${prefix}_${Date.now()}`
}

export function makeUniqueName(existing: PresetGroup[], baseName: string): string {
  const trimmed = baseName.trim() || '导入预设'
  const used = new Set(existing.map((p) => p.name))
  if (!used.has(trimmed)) return trimmed
  for (let i = 2; i < 1000; i++) {
    const cand = `${trimmed} (${i})`
    if (!used.has(cand)) return cand
  }
  return `${trimmed} (新)`
}

export function captureSnapshotPreset(
  existing: PresetGroup[],
  name: string,
  state: MonitorState,
  isHdr: boolean,
  options: PresetOptions,
  model: MonitorModel = 'auto',
): PresetGroup {
  const slot: Record<string, number> = {
    picture_mode: resolveTargetPictureMode(state.pictureMode, isHdr),
    light_sensor: state.lightSensor ? 1 : 0,
    backlight: clamp(state.backlight > 0 ? state.backlight : 50, 1, 100),
    black_level: clamp(state.blackLevel, 0, 100),
    contrast: clamp(state.contrast, 0, 100),
    saturation: clamp(state.saturation, 0, 100),
    hue: clamp(state.hue, 0, 100),
    sharpness: clamp(state.sharpness, 0, 100),
    color_temp: state.colorTemp,
    local_dimming: clamp(state.localDimming, 0, 3),
    dynamic_definition: state.dynamicDefinition ? 1 : 0,
    memc: clamp(state.memc, 0, 4),
    response_time: clamp(state.responseTime, 1, 3),
    gamut: clamp(state.gamut, 0, 7),
  }
  if (state.colorTemp === 3) {
    slot.red_gain = clamp(state.redGain, 524, 1524)
    slot.green_gain = clamp(state.greenGain, 524, 1524)
    slot.blue_gain = clamp(state.blueGain, 524, 1524)
  }
  if (isHdr || isHdrPictureMode(slot.picture_mode)) {
    slot.hdr_tone_mapping = clamp(state.hdrToneMapping, 0, 3)
  }

  const shared: Record<string, number> = {
    freesync: state.freesync ? 1 : 0,
    mode_320: state.mode320 ? 1 : 0,
    crosshair: clamp(state.crosshair, 0, 5),
    dynamic_crosshair: state.dynamicCrosshair ? 1 : 0,
    sniper_scope: state.sniperScope,
    sniper_night: state.sniperNight ? 1 : 0,
    fps_counter: clamp(state.fpsCounter, 0, 2),
    fps_counter_legacy: state.fpsCounterLegacy ? 1 : 0,
    stopwatch: state.stopwatch ? 1 : 0,
    game_timer: state.gameTimer,
    light_mode: clamp(state.lightMode, 0, 4),
    light_brightness: clamp(state.lightBrightness, 0, 14),
    light_temp: clamp(state.lightTemp, 0, 2),
    light_color: clamp(state.lightColor, 0, 4),
    back_light_mode: clamp(state.backLightMode, 0, 5),
    back_light_color: clamp(state.backLightColor, 0, 11),
    sound_output: state.soundOutput,
    volume: clamp(state.volume, 0, 100),
    muted: state.muted ? 1 : 0,
  }
  if (state.blackStretch >= 0) {
    shared.black_stretch = clamp(state.blackStretch, 0, 3)
  }
  if (isValidSource(state.source)) shared.source = state.source

  if (model !== 'auto') {
    for (const [k, v] of Object.entries(slot)) {
      if (!isKeySupportedByModel(k, v, model)) delete slot[k]
    }
    for (const [k, v] of Object.entries(shared)) {
      if (!isKeySupportedByModel(k, v, model)) delete shared[k]
    }
  }
  pruneInactiveSharedSubkeys(shared)

  const oppositeDefaults = defaultPictureSlotValues(model, !isHdr)

  return {
    id: generateUniqueId(existing, 'preset'),
    name: makeUniqueName(existing, name.trim() || '自定义预设'),
    showInQuickPanel: true,
    systemHdr: 'unchanged',
    options: { ...options },
    sdr: isHdr ? oppositeDefaults : slot,
    hdr: isHdr ? slot : oppositeDefaults,
    shared,
  }
}

function normalizeIntMap(raw: unknown): Record<string, number> {
  const out: Record<string, number> = {}
  if (!raw || typeof raw !== 'object' || Array.isArray(raw)) return out
  for (const [k, v] of Object.entries(raw as Record<string, unknown>)) {
    if (typeof v === 'number' && Number.isFinite(v)) out[k] = Math.trunc(v)
    else if (typeof v === 'boolean') out[k] = v ? 1 : 0
  }
  return out
}

function parseSystemHdr(raw: unknown): SystemHdrAction {
  if (raw === 'sdr' || raw === 1) return 'sdr'
  if (raw === 'hdr' || raw === 2) return 'hdr'
  return 'unchanged'
}

export function normalizePresetObject(raw: Record<string, unknown>): PresetGroup {
  const sdr = normalizeIntMap(raw.sdr ?? raw.sdrPicture)
  const hdr = normalizeIntMap(raw.hdr ?? raw.hdrPicture)
  const shared = normalizeIntMap(raw.shared)

  let options: PresetOptions
  if (raw.options && typeof raw.options === 'object' && !Array.isArray(raw.options)) {
    const o = raw.options as Record<string, unknown>
    options = {
      picture: o.picture !== false,
      displaySync: o.displaySync === true,
      gameTools: o.gameTools === true,
      screenLight: o.screenLight === true,
      audio: o.audio === true,
      inputSource: o.inputSource === true,
    }
  } else {
    options = {
      picture: Object.keys(sdr).length > 0 || Object.keys(hdr).length > 0,
      displaySync: false,
      gameTools: false,
      screenLight: false,
      audio: false,
      inputSource: false,
    }
    for (const k of Object.keys(shared)) {
      const g = keyOptionGroup(k)
      if (g !== 'picture') options[g] = true
    }
  }

  return {
    id: typeof raw.id === 'string' ? raw.id : '',
    name: typeof raw.name === 'string' && raw.name.trim() ? raw.name.trim() : '导入预设',
    showInQuickPanel: raw.showInQuickPanel !== false,
    systemHdr: parseSystemHdr(raw.systemHdr),
    options,
    sdr,
    hdr,
    shared,
  }
}

function filterForImport(
  raw: PresetGroup,
  targetModel: MonitorModel,
): { preset: PresetGroup | null; dropped: number; error: string } {
  const total = Object.keys(raw.sdr).length + Object.keys(raw.hdr).length + Object.keys(raw.shared).length
  if (total === 0) return { preset: null, dropped: 0, error: '预设不包含有效参数' }

  let dropped = 0
  const filterSlot = (src: Record<string, number>, isHdr: boolean): Record<string, number> => {
    const dst: Record<string, number> = {}
    for (const [k, v] of Object.entries(src)) {
      if (!isPictureKey(k)) continue
      const clamped = sanitizePresetValue(k, v)
      if (clamped === null) continue
      if (raw.options.picture && !isKeySupportedByModel(k, clamped, targetModel)) {
        dropped++
        continue
      }
      if (!raw.options.picture) continue
      dst[k] = clamped
    }
    if (!isHdr) delete dst.hdr_tone_mapping
    if (dst.color_temp !== 3) {
      delete dst.red_gain
      delete dst.green_gain
      delete dst.blue_gain
    }
    return dst
  }

  const sdr = filterSlot(raw.sdr, false)
  const hdr = filterSlot(raw.hdr, true)
  const shared: Record<string, number> = {}
  for (const [k, v] of Object.entries(raw.shared)) {
    const group = keyOptionGroup(k)
    if (group === 'picture' || !raw.options[group]) continue
    const clamped = sanitizePresetValue(k, v)
    if (clamped === null) continue
    if (!isKeySupportedByModel(k, clamped, targetModel)) {
      dropped++
      continue
    }
    shared[k] = clamped
  }
  pruneInactiveSharedSubkeys(shared)

  const kept = Object.keys(sdr).length + Object.keys(hdr).length + Object.keys(shared).length
  if (kept === 0) {
    return {
      preset: null,
      dropped,
      error: dropped > 0 ? '当前机型不支持该预设中的任何参数' : '预设不包含有效参数',
    }
  }
  return {
    preset: { ...raw, showInQuickPanel: true, sdr, hdr, shared },
    dropped,
    error: '',
  }
}

export function importShareCodesInto(
  current: PresetGroup[],
  text: string,
  targetModel: MonitorModel,
  targetOsMajor = 0,
): { nextPresets: PresetGroup[]; result: PresetImportResult } {
  const result: PresetImportResult = {
    ok: false,
    error: '',
    importedIds: [],
    importedNames: [],
    sourceModel: 'auto',
    sourceOsMajor: 0,
    modelMismatch: false,
    osMismatch: false,
    unknownSourceModel: false,
    droppedUnsupportedKeys: 0,
  }
  const decoded = decodeShareCodes(text)
  if (decoded.results.length === 0) {
    result.error = decoded.error
    return { nextPresets: current, result }
  }

  const nextPresets = [...current]
  let firstNonAutoModel: MonitorModel = 'auto'
  let firstMismatchModel: MonitorModel = 'auto'
  let anyUnknownModel = false
  let firstNonZeroOs = 0
  let firstMismatchOs = 0
  let lastError = ''

  for (const { preset, meta } of decoded.results) {
    if (meta.unknownSourceModel) {
      anyUnknownModel = true
      if (targetModel !== 'auto') result.modelMismatch = true
    }
    if (meta.sourceModel !== 'auto' && firstNonAutoModel === 'auto') {
      firstNonAutoModel = meta.sourceModel
    }
    if (meta.sourceModel !== 'auto' && targetModel !== 'auto' && meta.sourceModel !== targetModel) {
      result.modelMismatch = true
      if (firstMismatchModel === 'auto') firstMismatchModel = meta.sourceModel
    }
    if (meta.sourceOsMajor > 0 && firstNonZeroOs === 0) firstNonZeroOs = meta.sourceOsMajor
    if (meta.sourceOsMajor > 0 && targetOsMajor > 0 && meta.sourceOsMajor !== targetOsMajor) {
      result.osMismatch = true
      if (firstMismatchOs === 0) firstMismatchOs = meta.sourceOsMajor
    }

    const filtered = filterForImport(preset, targetModel)
    result.droppedUnsupportedKeys += filtered.dropped
    if (!filtered.preset) {
      lastError = filtered.error
      continue
    }
    const clean: PresetGroup = {
      ...filtered.preset,
      id: generateUniqueId(nextPresets, 'preset'),
      name: makeUniqueName(nextPresets, filtered.preset.name),
    }
    result.importedIds.push(clean.id)
    result.importedNames.push(clean.name)
    nextPresets.push(clean)
  }

  result.unknownSourceModel = anyUnknownModel && firstMismatchModel === 'auto'
  result.sourceModel = firstMismatchModel !== 'auto' ? firstMismatchModel : firstNonAutoModel
  result.sourceOsMajor = firstMismatchOs > 0 ? firstMismatchOs : firstNonZeroOs
  if (result.importedIds.length === 0) {
    result.error = lastError || '未找到有效的分享码预设'
    return { nextPresets: current, result }
  }
  result.ok = true
  return { nextPresets, result }
}

export function exportPresetsJson(
  presets: PresetGroup[],
  sourceModel: MonitorModel,
  sourceOsMajor = 0,
): string {
  const doc: Record<string, unknown> = {
    format: 'gpro-presets',
    version: 2,
    sourceModel,
  }
  if (sourceOsMajor > 0) doc.sourceOs = `OS${clamp(sourceOsMajor, 1, 255)}`
  doc.presets = presets.map((p) => sanitizePresetForExport(p, sourceModel))
  return JSON.stringify(doc, null, 2)
}

export function importPresetsJsonInto(
  current: PresetGroup[],
  jsonText: string,
  targetModel: MonitorModel,
  targetOsMajor = 0,
): { nextPresets: PresetGroup[]; result: PresetImportResult } {
  const result: PresetImportResult = {
    ok: false,
    error: '',
    importedIds: [],
    importedNames: [],
    sourceModel: 'auto',
    sourceOsMajor: 0,
    modelMismatch: false,
    osMismatch: false,
    unknownSourceModel: false,
    droppedUnsupportedKeys: 0,
  }
  let parsed: unknown
  try {
    parsed = JSON.parse(jsonText)
  } catch {
    result.error = 'JSON 格式无效，无法解析预设文件'
    return { nextPresets: current, result }
  }
  if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) {
    result.error = 'JSON 格式无效，无法解析预设文件'
    return { nextPresets: current, result }
  }
  const obj = parsed as Record<string, unknown>
  if (typeof obj.sourceModel === 'string' && obj.sourceModel.length > 0) {
    if (obj.sourceModel === '27u_2025' || obj.sourceModel === '27u_2026' || obj.sourceModel === '32u_2026' || obj.sourceModel === 'auto') {
      result.sourceModel = obj.sourceModel
    } else {
      result.sourceModel = 'auto'
      result.unknownSourceModel = true
    }
  }
  if (typeof obj.sourceOs === 'string') {
    result.sourceOsMajor = parseOsMajorVersion(obj.sourceOs)
  } else if (typeof obj.sourceOs === 'number' && Number.isFinite(obj.sourceOs)) {
    result.sourceOsMajor = clamp(obj.sourceOs, 0, 255)
  }

  const rawList: PresetGroup[] = []
  if ('presets' in obj) {
    if (!Array.isArray(obj.presets)) {
      result.error = 'JSON 格式无效：presets 字段不是数组'
      return { nextPresets: current, result }
    }
    for (const item of obj.presets) {
      if (item && typeof item === 'object' && !Array.isArray(item)) {
        rawList.push(normalizePresetObject(item as Record<string, unknown>))
      }
    }
  } else if (obj.sdr || obj.sdrPicture || obj.hdr || obj.hdrPicture || obj.shared) {
    rawList.push(normalizePresetObject(obj))
  }
  if (rawList.length === 0) {
    result.error = '文件中未找到有效的预设数据'
    return { nextPresets: current, result }
  }

  result.modelMismatch =
    (result.unknownSourceModel && targetModel !== 'auto') ||
    (result.sourceModel !== 'auto' && targetModel !== 'auto' && result.sourceModel !== targetModel)
  result.osMismatch = result.sourceOsMajor > 0 && targetOsMajor > 0 && result.sourceOsMajor !== targetOsMajor

  const nextPresets = [...current]
  let lastError = ''
  for (const raw of rawList) {
    const filtered = filterForImport(raw, targetModel)
    result.droppedUnsupportedKeys += filtered.dropped
    if (!filtered.preset) {
      lastError = filtered.error
      continue
    }
    const clean: PresetGroup = {
      ...filtered.preset,
      id: generateUniqueId(nextPresets, 'preset'),
      name: makeUniqueName(nextPresets, filtered.preset.name),
    }
    result.importedIds.push(clean.id)
    result.importedNames.push(clean.name)
    nextPresets.push(clean)
  }
  if (result.importedIds.length === 0) {
    result.error = lastError || '文件中未找到有效的预设数据'
    return { nextPresets: current, result }
  }
  result.ok = true
  return { nextPresets, result }
}

export function normalizePresetDocument(raw: unknown, fallbackModel: MonitorModel = 'auto'): PresetDocument {
  if (!raw || typeof raw !== 'object' || Array.isArray(raw)) {
    return { version: 2, activePresetId: '', presets: defaultPresets(fallbackModel) }
  }
  const obj = raw as Record<string, unknown>
  const list = Array.isArray(obj.presets) ? obj.presets : []
  const seen = new Set<string>()
  const presets: PresetGroup[] = []
  for (const item of list) {
    if (!item || typeof item !== 'object' || Array.isArray(item)) continue
    const p = normalizePresetObject(item as Record<string, unknown>)
    if (!p.id) p.id = generateUniqueId(presets, 'preset')
    if (seen.has(p.id)) continue
    seen.add(p.id)
    presets.push(p)
  }
  if (presets.length === 0) {
    return { version: 2, activePresetId: '', presets: defaultPresets(fallbackModel) }
  }
  const activeId = typeof obj.activePresetId === 'string' && seen.has(obj.activePresetId) ? obj.activePresetId : ''
  return { version: 2, activePresetId: activeId, presets }
}
