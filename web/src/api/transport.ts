import {
  createDefaultMonitorState,
  type MonitorState,
  type PresetDocument,
} from '../types/monitor.ts'
import { defaultPresets, normalizePresetDocument } from '../core/presetEngine.ts'

export interface DeviceInfoReply {
  ok: boolean
  modelName: string
  version: string
  webHash?: string
  requiresAuth: boolean
}

export interface ApiReply extends Record<string, unknown> {
  ok: boolean
  cmd?: string
  err?: string
}

/**
 * Clean transport abstraction so web/dist can later be wrapped directly in Capacitor
 * or an Android WebView shell (changing baseUrl or swapping in a BLE/UDP native bridge)
 * without touching any Vue UI component.
 */
export interface MonitorTransport {
  setBaseUrl(url: string): void
  setToken(token: string): void
  getInfo(): Promise<DeviceInfoReply>
  pair(code: string): Promise<{ ok: boolean; token?: string; err?: string }>
  verifyToken(token: string): Promise<{ ok: boolean; err?: string; status: number }>
  getState(): Promise<ApiReply>
  getFullState(): Promise<ApiReply>
  sendCommand(line: string): Promise<ApiReply>
  getPresets(): Promise<PresetDocument>
  savePresets(doc: PresetDocument): Promise<{ ok: boolean; err?: string }>
}

export class HttpError extends Error {
  status: number
  code?: string
  constructor(status: number, message: string, code?: string) {
    super(message)
    this.status = status
    this.code = code
  }
}

export class HttpTransport implements MonitorTransport {
  private baseUrl: string
  private token = ''

  constructor(baseUrl = '') {
    this.baseUrl = baseUrl.replace(/\/+$/, '')
  }

  setBaseUrl(url: string): void {
    this.baseUrl = url.replace(/\/+$/, '')
  }

  setToken(token: string): void {
    this.token = token
  }

  private async request(path: string, init: RequestInit = {}, auth = true): Promise<Response> {
    const headers: Record<string, string> = {
      ...(init.headers as Record<string, string> | undefined),
    }
    if (auth && this.token) {
      headers.Authorization = `Bearer ${this.token}`
    }
    const controller = new AbortController()
    const timer = window.setTimeout(() => controller.abort(), 13_000)
    try {
      return await fetch(`${this.baseUrl}${path}`, {
        ...init,
        headers,
        signal: controller.signal,
        cache: 'no-store',
      })
    } finally {
      window.clearTimeout(timer)
    }
  }

  async getInfo(): Promise<DeviceInfoReply> {
    const res = await this.request('/api/info', {}, false)
    const data = await res.json()
    return data as DeviceInfoReply
  }

  async pair(code: string): Promise<{ ok: boolean; token?: string; err?: string }> {
    const res = await this.request(
      '/api/pair',
      {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ code }),
      },
      false,
    )
    const data = (await res.json()) as { ok: boolean; token?: string; err?: string }
    if (res.status === 429) return { ok: false, err: 'rate_limited' }
    return data
  }

  async verifyToken(token: string): Promise<{ ok: boolean; err?: string; status: number }> {
    const res = await this.request(
      '/api/auth',
      {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
          Authorization: `Bearer ${token}`,
        },
        body: JSON.stringify({ token }),
      },
      false,
    )
    const data = (await res.json().catch(() => ({ ok: false }))) as { ok?: boolean; err?: string }
    return { ok: res.ok && data.ok === true, err: data.err, status: res.status }
  }

  private async checkedJson(path: string, init?: RequestInit): Promise<ApiReply> {
    const res = await this.request(path, init, true)
    const data = (await res.json().catch(() => ({ ok: false, err: 'invalid_json' }))) as ApiReply
    if (res.status === 401 || res.status === 403 || res.status === 429) {
      throw new HttpError(res.status, data.err || `HTTP ${res.status}`, data.err)
    }
    return data
  }

  getState(): Promise<ApiReply> {
    return this.checkedJson('/api/state')
  }

  getFullState(): Promise<ApiReply> {
    return this.checkedJson('/api/fullstate')
  }

  sendCommand(line: string): Promise<ApiReply> {
    return this.checkedJson('/api/cmd', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ line }),
    })
  }

  async getPresets(): Promise<PresetDocument> {
    const data = await this.checkedJson('/api/presets')
    return normalizePresetDocument(data)
  }

  async savePresets(doc: PresetDocument): Promise<{ ok: boolean; err?: string }> {
    const res = await this.request(
      '/api/presets',
      {
        method: 'PUT',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(doc),
      },
      true,
    )
    const data = (await res.json().catch(() => ({ ok: false }))) as { ok: boolean; err?: string }
    if (res.status === 401 || res.status === 403 || res.status === 429) {
      throw new HttpError(res.status, data.err || `HTTP ${res.status}`, data.err)
    }
    return data
  }
}

export class MockTransport implements MonitorTransport {
  private state: MonitorState = {
    ...createDefaultMonitorState(),
    source: 29,
    backlight: 68,
    volume: 42,
    localDimming: 2,
    colorTemp: 1,
    gamut: 3,
    responseTime: 2,
    mode320: 1,
    freesync: 1,
    blackStretch: 1,
    lightMode: 0,
    lightBrightness: 9,
    lightTemp: 1,
    marketName: 'REDMI G Pro 32U',
    modelId: '32u_2026',
    osMajor: 4,
    fullStateLoaded: true,
  }
  private doc: PresetDocument = {
    version: 2,
    activePresetId: '',
    presets: defaultPresets('32u_2026'),
  }

  setBaseUrl(_url: string): void {}
  setToken(_token: string): void {}

  async getInfo(): Promise<DeviceInfoReply> {
    return { ok: true, modelName: 'REDMI G Pro 32U (演示模式)', version: '1.4.0-dev', webHash: 'mock', requiresAuth: false }
  }

  async pair(_code: string) {
    return { ok: true, token: 'MOCKTOKEN1' }
  }

  async verifyToken(_token: string) {
    return { ok: true, status: 200 }
  }

  async getState(): Promise<ApiReply> {
    return { ok: true, cmd: 'STATE', ...this.state }
  }

  async getFullState(): Promise<ApiReply> {
    return { ok: true, cmd: 'FULLSTATE', ...this.state }
  }

  async sendCommand(line: string): Promise<ApiReply> {
    const sp = line.indexOf(' ')
    const verb = sp >= 0 ? line.slice(0, sp) : line
    const arg = sp >= 0 ? line.slice(sp + 1).trim() : ''
    if (verb === 'BACKLIGHT') this.state.backlight = Number(arg)
    else if (verb === 'VOLUME') { this.state.volume = Number(arg); if (this.state.volume > 0) this.state.muted = false }
    else if (verb === 'MUTE') this.state.muted = arg === '' ? !this.state.muted : arg === '1'
    else if (verb === 'SOURCE') this.state.source = Number(arg)
    else if (verb === 'SET') {
      const [k, rawV] = arg.split(' ')
      const v = Number(rawV)
      this.applyParam(k, v)
    } else if (verb === 'COLORGAINS') {
      const [r, g, b] = arg.split(' ').map(Number)
      this.state.colorTemp = 3
      this.state.redGain = r
      this.state.greenGain = g
      this.state.blueGain = b
    } else if (verb === 'LIGHT') {
      const [m, br, t, c] = arg.split(' ').map(Number)
      this.state.lightMode = m
      this.state.lightBrightness = br
      this.state.lightTemp = t
      this.state.lightColor = c
    } else if (verb === 'ATMOS') {
      const [m, c] = arg.split(' ').map(Number)
      this.state.backLightMode = m
      this.state.backLightColor = c
    } else if (verb === 'PRESET') {
      const payload = JSON.parse(arg) as Record<string, number>
      for (const [k, v] of Object.entries(payload)) this.applyParam(k, v)
    } else if (verb === 'RESETPIC') {
      this.state.backlight = 50
      this.state.contrast = 50
      this.state.blackLevel = 50
      this.state.saturation = 50
      this.state.hue = 50
      this.state.sharpness = 50
    }
    return { ok: true, cmd: verb, ...this.state }
  }

  private applyParam(key: string, v: number): void {
    const map: Record<string, keyof MonitorState> = {
      picture_mode: 'pictureMode',
      light_sensor: 'lightSensor',
      backlight: 'backlight',
      black_level: 'blackLevel',
      contrast: 'contrast',
      saturation: 'saturation',
      hue: 'hue',
      sharpness: 'sharpness',
      color_temp: 'colorTemp',
      red_gain: 'redGain',
      green_gain: 'greenGain',
      blue_gain: 'blueGain',
      local_dimming: 'localDimming',
      hdr_tone_mapping: 'hdrToneMapping',
      dynamic_definition: 'dynamicDefinition',
      black_stretch: 'blackStretch',
      memc: 'memc',
      response_time: 'responseTime',
      gamut: 'gamut',
      freesync: 'freesync',
      mode_320: 'mode320',
      crosshair: 'crosshair',
      dynamic_crosshair: 'dynamicCrosshair',
      sniper_scope: 'sniperScope',
      sniper_night: 'sniperNight',
      fps_counter: 'fpsCounter',
      fps_counter_legacy: 'fpsCounterLegacy',
      stopwatch: 'stopwatch',
      game_timer: 'gameTimer',
      light_mode: 'lightMode',
      light_brightness: 'lightBrightness',
      light_temp: 'lightTemp',
      light_color: 'lightColor',
      back_light_mode: 'backLightMode',
      back_light_color: 'backLightColor',
      sound_output: 'soundOutput',
      volume: 'volume',
      source: 'source',
    }
    if (key === 'muted') { this.state.muted = v !== 0; return }
    const field = map[key]
    if (field) {
      ;(this.state as unknown as Record<string, unknown>)[field] = v
    }
  }

  async getPresets(): Promise<PresetDocument> {
    return JSON.parse(JSON.stringify(this.doc)) as PresetDocument
  }

  async savePresets(doc: PresetDocument): Promise<{ ok: boolean }> {
    this.doc = JSON.parse(JSON.stringify(doc)) as PresetDocument
    return { ok: true }
  }
}

export function createTransport(): { transport: MonitorTransport; isMock: boolean } {
  const params = new URLSearchParams(window.location.search)
  if (params.get('mock') === '1') {
    return { transport: new MockTransport(), isMock: true }
  }
  return { transport: new HttpTransport(''), isMock: false }
}
