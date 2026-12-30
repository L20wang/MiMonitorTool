import assert from 'node:assert/strict'
import { decodeShareCode, decodeShareCodes } from '../src/core/shareCodec.ts'
import {
  composePresetPayload,
  defaultPresets,
  encodeShareCode,
  exportPresetsJson,
  importPresetsJsonInto,
  importShareCodesInto,
} from '../src/core/presetEngine.ts'

let passed = 0
function check(cond, msg) {
  assert.ok(cond, msg)
  passed++
}

// 1. Exact cross-platform golden vector (bit-for-bit identical to C++ CoreTests.cpp & Swift main.swift)
const golden = {
  id: 'secret_id',
  name: '夜间护眼',
  systemHdr: 'sdr',
  options: {
    picture: true,
    displaySync: false,
    gameTools: false,
    screenLight: true,
    audio: false,
    inputSource: false,
  },
  sdr: {
    picture_mode: 14,
    backlight: 22,
    color_temp: 3,
    red_gain: 1020,
    green_gain: 1000,
    blue_gain: 950,
    local_dimming: 1,
    gamut: 3,
    hdr_tone_mapping: 1, // MUST be stripped from SDR slot
  },
  hdr: {
    picture_mode: 18,
    backlight: 40,
    local_dimming: 2,
    hdr_tone_mapping: 0,
  },
  shared: {
    light_mode: 0,
    light_brightness: 4,
    light_temp: 2,
    volume: 55, // audio=false -> MUST be stripped
  },
}

const expectedGolden = 'GPROU:EQMECQzlpJzpl7TmiqTnnLwIAQ4DFgkDCvwHC-gHDLYHDQETAwQBEgMoDQIOAAMrACwELQKakg'
const encoded = encodeShareCode(golden, '32u_2026', 4)
check(encoded === expectedGolden, `golden mismatch: ${encoded}`)

const prose = decodeShareCode(`我的32U调色作业：${encoded} 亲测很护眼！`)
check(prose.result !== null, 'prose decoded')
check(prose.result.meta.sourceModel === '32u_2026', 'golden model')
check(prose.result.meta.sourceOsMajor === 4, 'golden osMajor')
check(!prose.result.meta.unknownSourceModel, 'golden not unknown')
check(prose.result.preset.name === '夜间护眼', 'golden name')
check(prose.result.preset.systemHdr === 'sdr', 'golden systemHdr')
check(prose.result.preset.sdr.red_gain === 1020, 'golden red_gain')
check(prose.result.preset.sdr.hdr_tone_mapping === undefined, 'hdr_tone_mapping stripped from SDR')
check(prose.result.preset.shared.volume === undefined, 'disabled audio group stripped')

// 2. Wrapped & corrupted checks
const wrapped = encoded.slice(0, 28) + '\r\n  ' + encoded.slice(28)
check(decodeShareCode(`看这里：\n${wrapped}\n结束`).result?.preset.name === '夜间护眼', 'wrapped decoded')
const mutatedCrc = encoded.slice(0, -2) + (encoded[encoded.length - 2] === 'k' ? 'l' : 'k') + encoded.slice(-1)
check(decodeShareCode(mutatedCrc).result === null, 'mutated CRC rejected')
check(decodeShareCode('普通文本').error === '未找到 GPROU: 分享码', 'missing prefix error')

// 3. Future key, future TLV, unknown future model, future binary version
const futureKey = decodeShareCode('GPROU:EAMECQzlpJzpl7TmiqTnnLwDAQ4DFsgqAAErAMyH')
check(futureKey.result?.meta.sourceModel === '32u_2026' && futureKey.result?.meta.sourceOsMajor === 4, 'future key meta')
check(futureKey.result?.preset.sdr.backlight === 22 && futureKey.result?.preset.shared.light_mode === 0, 'future key skipped cleanly')

const futureTlv = decodeShareCode('GPROU:GQMECQzlpJzpl7TmiqTnnLwCAQ4DFgABKwABBG5vdGUCAgECIXs')
check(futureTlv.result !== null, 'future TLV decoded')
check(futureTlv.result.preset.systemHdr === 'sdr' && futureTlv.result.preset.sdr.backlight === 22, 'future TLV fields preserved')

const unknownModelCode = 'GPROU:EGMFCQzmnKrmnaXmnLrlnosCAQ4DFgABKwAgXw'
const unkDecoded = decodeShareCode(unknownModelCode)
check(unkDecoded.result?.meta.sourceModel === 'auto' && unkDecoded.result?.meta.unknownSourceModel && unkDecoded.result?.meta.sourceOsMajor === 5, 'unknown future model meta')

const futureVer = decodeShareCode('GPROU:IAMEAQAAAAA-JA')
check(futureVer.result === null && futureVer.error.includes('版本较新'), 'future version rejected cleanly')

// 4. Batch decode & capability filtering
const office = {
  id: 'o2',
  name: '日常办公',
  systemHdr: 'unchanged',
  options: { picture: true, displaySync: false, gameTools: true, screenLight: false, audio: false, inputSource: false },
  sdr: { picture_mode: 14, backlight: 45, black_stretch: 2 },
  hdr: {},
  shared: { game_timer: 60 },
}
const code2 = encodeShareCode(office, '32u_2026', 4)
const batch = decodeShareCodes(`办公：${code2}\n观影：${encoded}`)
check(batch.results.length === 2, 'batch decoded 2 presets')

const base = defaultPresets()
const imp = importShareCodesInto(base, `${code2} ${encoded}`, '27u_2025', 3)
check(imp.result.ok && imp.result.importedIds.length === 2, 'batch imported 2')
check(imp.result.modelMismatch && imp.result.sourceModel === '32u_2026', 'batch model mismatch')
check(imp.result.osMismatch && imp.result.sourceOsMajor === 4, 'batch os mismatch')
check(imp.result.droppedUnsupportedKeys >= 5, 'unsupported 32U keys dropped on 27U 2025')
check(imp.result.importedNames[0] === '日常办公 (2)' && imp.result.importedNames[1] === '夜间护眼 (2)', 'deduplicated names')

// 5. JSON export/import with sourceOs & unknown model
const expJson = exportPresetsJson(base, '32u_2026', 4)
check(expJson.includes('"sourceOs": "OS4"') && !expJson.includes('hotkey'), 'export includes sourceOs')
const unkImp = importPresetsJsonInto(
  base,
  JSON.stringify({
    format: 'gpro-presets',
    version: 2,
    sourceModel: '40u_2027',
    sourceOs: 5,
    presets: [{ name: '未来预设', systemHdr: 'unchanged', options: { picture: true }, sdr: { picture_mode: 14, backlight: 50 }, hdr: {}, shared: {} }],
  }),
  '27u_2025',
  3,
)
check(unkImp.result.ok && unkImp.result.unknownSourceModel && unkImp.result.modelMismatch && unkImp.result.osMismatch && unkImp.result.sourceOsMajor === 5, 'unknown JSON model & int sourceOs')

// 6. Payload composition (SDR vs HDR slot & option group gating)
const night = base.find((p) => p.id === 'night')
const sdrPayload = composePresetPayload(night, false)
const hdrPayload = composePresetPayload(night, true)
check(sdrPayload.backlight === 22 && sdrPayload.light_mode === 0 && sdrPayload.volume === undefined, 'SDR payload respects option groups')
check(hdrPayload.backlight === 35 && hdrPayload.picture_mode === 18, 'HDR payload uses HDR slot')

console.log(`ALL WEB SHARE-CODEC TESTS PASSED (${passed} assertions)`)
