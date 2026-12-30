<script setup lang="ts">
import { computed, reactive, ref } from 'vue'
import {
  BACK_LIGHT_MODE_ITEMS,
  BACK_LIGHT_SWATCHES,
  MODEL_OPTIONS,
  SCREEN_LIGHT_COLOR_ITEMS,
  SCREEN_LIGHT_MODE_ITEMS,
  SCREEN_LIGHT_TEMP_ITEMS,
  SOUND_OUTPUT_ITEMS,
  type MonitorModel,
  type PresetGroup,
  type PresetOptions,
} from '../types/monitor.ts'
import { optionsSummaryText } from '../core/presetEngine.ts'
import {
  activePresetId,
  applyPreset,
  buildExportJson,
  buildShareCode,
  capabilities,
  captureNewPreset,
  deletePreset,
  effectiveModelLabel,
  importPresetsFromJson,
  importShareCodes,
  logout,
  modelOverride,
  monitor,
  online,
  presets,
  setBackLight,
  setModelOverride,
  setParam,
  setScreenLight,
  showToast,
  updatePresetOptions,
} from '../stores/monitorStore.ts'

const visibleSoundOutputs = computed(() =>
  SOUND_OUTPUT_ITEMS.filter((item) => item.value !== 8 || capabilities.value.hasEarc),
)

const newPresetName = ref('')
const newPresetOptions = reactive<PresetOptions>({
  picture: true,
  displaySync: false,
  gameTools: false,
  screenLight: false,
  audio: false,
  inputSource: false,
})

const showShareImport = ref(false)
const shareCodeInput = ref('')
const expandedOptionsId = ref<string | null>(null)
const fileInputRef = ref<HTMLInputElement | null>(null)

async function copyText(text: string): Promise<boolean> {
  if (navigator.clipboard?.writeText) {
    try {
      await navigator.clipboard.writeText(text)
      return true
    } catch {
      // Fallback below for non-HTTPS LAN origins
    }
  }
  const ta = document.createElement('textarea')
  ta.value = text
  ta.setAttribute('readonly', '')
  ta.style.position = 'fixed'
  ta.style.opacity = '0'
  document.body.appendChild(ta)
  ta.select()
  let ok = false
  try {
    ok = document.execCommand('copy')
  } catch {
    ok = false
  }
  document.body.removeChild(ta)
  return ok
}

async function onCopyShareCode(preset: PresetGroup): Promise<void> {
  const code = buildShareCode(preset.id)
  if (!code) {
    showToast('生成分享码失败。', 'error')
    return
  }
  const ok = await copyText(code)
  if (ok) {
    showToast(`已复制「${preset.name}」分享码（${code.length} 字符）`, 'success')
  } else {
    shareCodeInput.value = code
    showShareImport.value = true
    showToast('浏览器限制自动复制，已填入下方文本框供手动复制。', 'warning', 4500)
  }
}

async function onImportShare(): Promise<void> {
  const res = await importShareCodes(shareCodeInput.value)
  if (res.ok) {
    shareCodeInput.value = ''
    showShareImport.value = false
  }
}

async function onSaveNewPreset(): Promise<void> {
  const ok = await captureNewPreset(newPresetName.value || '自定义预设', { ...newPresetOptions })
  if (ok) newPresetName.value = ''
}

function onExportJson(): void {
  const text = buildExportJson()
  const blob = new Blob([text], { type: 'application/json;charset=utf-8' })
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = 'gpro-presets.json'
  document.body.appendChild(a)
  a.click()
  document.body.removeChild(a)
  URL.revokeObjectURL(url)
  showToast(`已导出 ${presets.value.length} 条预设。`, 'success')
}

async function onFileSelected(ev: Event): Promise<void> {
  const input = ev.target as HTMLInputElement
  const file = input.files?.[0]
  input.value = ''
  if (!file) return
  if (file.size > 262_144) {
    showToast('文件过大（上限 256 KB）。', 'error')
    return
  }
  const text = await file.text()
  await importPresetsFromJson(text)
}

function togglePresetOption(preset: PresetGroup, key: keyof PresetOptions): void {
  const next: PresetOptions = { ...preset.options, [key]: !preset.options[key] }
  void updatePresetOptions(preset.id, next)
}
</script>

<template>
  <div class="grid gap-4 lg:grid-cols-2">
    <!-- Lighting & Audio Output -->
    <div class="space-y-4">
      <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-4">
        <h2 class="text-sm font-semibold text-slate-200">
          {{ capabilities.hasBackRgbLight ? '背部氛围灯' : '屏幕炫彩灯' }}
        </h2>

        <!-- 27U 2025 Back RGB Light -->
        <template v-if="capabilities.hasBackRgbLight">
          <div class="grid grid-cols-3 gap-2">
            <button
              v-for="item in BACK_LIGHT_MODE_ITEMS"
              :key="item.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[42px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
                monitor.backLightMode === item.value
                  ? 'bg-blue-500 border-blue-400 text-white font-medium'
                  : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
              ]"
              @click="setBackLight(item.value, monitor.backLightColor)"
            >
              {{ item.label }}
            </button>
          </div>
          <div v-if="monitor.backLightMode === 1 || monitor.backLightMode === 2" class="space-y-2">
            <span class="text-xs text-slate-400">预设颜色（12 色）</span>
            <div class="grid grid-cols-6 gap-2">
              <button
                v-for="sw in BACK_LIGHT_SWATCHES"
                :key="sw.value"
                type="button"
                :title="sw.name"
                :disabled="!online"
                :class="[
                  'h-10 rounded-xl flex items-center justify-center border transition cursor-pointer',
                  monitor.backLightColor === sw.value
                    ? 'bg-blue-500/20 border-blue-400 ring-1 ring-blue-400'
                    : 'bg-[#1f2737] border-[#2d394f]',
                ]"
                @click="setBackLight(monitor.backLightMode, sw.value)"
              >
                <span class="w-5 h-5 rounded-full" :style="{ backgroundColor: sw.color }" />
              </button>
            </div>
          </div>
        </template>

        <!-- 32U / 27U 2026 Bottom Screen Light -->
        <template v-else>
          <div class="grid grid-cols-5 gap-1.5">
            <button
              v-for="item in SCREEN_LIGHT_MODE_ITEMS"
              :key="item.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[42px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
                monitor.lightMode === item.value
                  ? 'bg-blue-500 border-blue-400 text-white font-medium'
                  : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
              ]"
              @click="setScreenLight(item.value, monitor.lightBrightness, monitor.lightTemp, monitor.lightColor)"
            >
              {{ item.label }}
            </button>
          </div>

          <div v-if="monitor.lightMode === 0 || monitor.lightMode === 2" class="space-y-1.5">
            <div class="flex justify-between text-xs">
              <span class="text-slate-300">灯效亮度</span>
              <span class="font-mono text-blue-400">{{ monitor.lightBrightness + 1 }} / 15</span>
            </div>
            <input
              type="range"
              min="0"
              max="14"
              :value="monitor.lightBrightness"
              class="gpro-slider"
              @input="setScreenLight(monitor.lightMode, Number(($event.target as HTMLInputElement).value), monitor.lightTemp, monitor.lightColor, true)"
            />
          </div>

          <div v-if="monitor.lightMode === 0" class="grid grid-cols-3 gap-2">
            <button
              v-for="t in SCREEN_LIGHT_TEMP_ITEMS"
              :key="t.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
                monitor.lightTemp === t.value
                  ? 'bg-blue-500 border-blue-400 text-white font-medium'
                  : 'bg-[#1f2737] border-[#2d394f] text-slate-200',
              ]"
              @click="setScreenLight(0, monitor.lightBrightness, t.value, monitor.lightColor)"
            >
              {{ t.label }}
            </button>
          </div>

          <div v-if="monitor.lightMode === 2" class="grid grid-cols-5 gap-1.5">
            <button
              v-for="c in SCREEN_LIGHT_COLOR_ITEMS"
              :key="c.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
                monitor.lightColor === c.value
                  ? 'bg-blue-500 border-blue-400 text-white font-medium'
                  : 'bg-[#1f2737] border-[#2d394f] text-slate-200',
              ]"
              @click="setScreenLight(2, monitor.lightBrightness, monitor.lightTemp, c.value)"
            >
              {{ c.label }}
            </button>
          </div>
        </template>
      </section>

      <!-- Sound Output -->
      <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-3">
        <h2 class="text-sm font-semibold text-slate-200">声音输出</h2>
        <div class="grid gap-2" :class="visibleSoundOutputs.length === 3 ? 'grid-cols-3' : 'grid-cols-2'">
          <button
            v-for="item in visibleSoundOutputs"
            :key="item.value"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[44px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
              monitor.soundOutput === item.value
                ? 'bg-blue-500 border-blue-400 text-white font-medium'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200',
            ]"
            @click="setParam('sound_output', item.value)"
          >
            {{ item.label }}
          </button>
        </div>
      </section>

      <!-- Device & Auth Settings -->
      <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-3">
        <div class="flex items-center justify-between">
          <h2 class="text-sm font-semibold text-slate-200">机型与连接</h2>
          <span v-if="monitor.osMajor > 0" class="text-[11px] text-slate-400">HyperOS {{ monitor.osMajor }}</span>
        </div>

        <label class="block space-y-1.5">
          <span class="text-xs text-slate-400">显示器型号（当前生效：{{ effectiveModelLabel }}）</span>
          <select
            :value="modelOverride"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setModelOverride(($event.target as HTMLSelectElement).value as MonitorModel)"
          >
            <option v-for="opt in MODEL_OPTIONS" :key="opt.value" :value="opt.value">{{ opt.label }}</option>
          </select>
        </label>

        <button
          type="button"
          class="w-full h-10 rounded-xl bg-rose-500/15 border border-rose-500/35 text-rose-200 hover:bg-rose-500/25 text-xs font-medium cursor-pointer"
          @click="logout"
        >
          清除本机登录凭据
        </button>
      </section>
    </div>

    <!-- Presets & GPROU Share Codes -->
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-4">
      <div class="flex items-center justify-between">
        <h2 class="text-sm font-semibold text-slate-200">预设管理与分享码</h2>
        <span class="text-[11px] text-slate-400">存显示器端 (v2)</span>
      </div>

      <!-- Capture New Preset -->
      <div class="rounded-xl bg-[#111622] border border-[#232d3f] p-3 space-y-2.5">
        <div class="flex gap-2">
          <input
            v-model="newPresetName"
            type="text"
            maxlength="24"
            placeholder="新预设名称（快照当前显示器）"
            class="flex-1 h-9 px-3 rounded-lg bg-[#0d1117] border border-[#2d394f] text-sm text-white focus:outline-none focus:border-blue-400"
          />
          <button
            type="button"
            :disabled="!online"
            class="h-9 px-3 rounded-lg bg-blue-500 hover:bg-blue-400 text-white text-xs font-medium cursor-pointer disabled:opacity-50 shrink-0"
            @click="onSaveNewPreset"
          >
            快照新建
          </button>
        </div>
        <div class="grid grid-cols-3 gap-x-2 gap-y-1.5 text-xs text-slate-300">
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.picture" type="checkbox" class="accent-blue-500" />画面</label>
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.displaySync" type="checkbox" class="accent-blue-500" />320Hz/同步</label>
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.gameTools" type="checkbox" class="accent-blue-500" />游戏</label>
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.screenLight" type="checkbox" class="accent-blue-500" />灯效</label>
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.audio" type="checkbox" class="accent-blue-500" />音频</label>
          <label class="flex items-center gap-1.5"><input v-model="newPresetOptions.inputSource" type="checkbox" class="accent-blue-500" />信号源</label>
        </div>
      </div>

      <!-- Import/Export Action Row -->
      <div class="flex flex-wrap gap-2">
        <button
          type="button"
          class="h-9 px-3 rounded-lg bg-[#1f2737] border border-[#2d394f] text-xs font-medium text-slate-200 hover:border-slate-500 cursor-pointer"
          @click="showShareImport = !showShareImport"
        >
          导入 GPROU 分享码
        </button>
        <button
          type="button"
          class="h-9 px-3 rounded-lg bg-[#1f2737] border border-[#2d394f] text-xs font-medium text-slate-200 hover:border-slate-500 cursor-pointer"
          @click="fileInputRef?.click()"
        >
          导入 JSON
        </button>
        <button
          type="button"
          :disabled="presets.length === 0"
          class="h-9 px-3 rounded-lg bg-[#1f2737] border border-[#2d394f] text-xs font-medium text-slate-200 hover:border-slate-500 cursor-pointer disabled:opacity-50"
          @click="onExportJson"
        >
          导出 JSON
        </button>
        <input ref="fileInputRef" type="file" accept=".json,application/json" class="hidden" @change="onFileSelected" />
      </div>

      <!-- Share Code Paste Box -->
      <div v-if="showShareImport" class="rounded-xl bg-[#0f141e] border border-[#2d394f] p-3 space-y-2.5">
        <p class="text-[11px] text-slate-400">
          支持粘贴整段评论文本或一次粘贴多条 <span class="font-mono text-slate-200">GPROU:...</span> 分享码批量导入。
        </p>
        <textarea
          v-model="shareCodeInput"
          rows="3"
          placeholder="例如：GPROU:..."
          class="w-full p-2.5 rounded-lg bg-[#0d1117] border border-[#2d394f] text-xs font-mono text-slate-100 focus:outline-none focus:border-blue-400"
        />
        <div class="flex gap-2">
          <button
            type="button"
            class="h-9 px-3.5 rounded-lg bg-blue-500 hover:bg-blue-400 text-white text-xs font-medium cursor-pointer"
            @click="onImportShare"
          >
            确认导入
          </button>
          <button
            type="button"
            class="h-9 px-3 rounded-lg bg-[#1f2737] border border-[#2d394f] text-slate-300 text-xs cursor-pointer"
            @click="shareCodeInput = ''; showShareImport = false"
          >
            取消
          </button>
        </div>
      </div>

      <!-- Preset List -->
      <div class="space-y-2.5">
        <div
          v-for="preset in presets"
          :key="preset.id"
          :class="[
            'rounded-xl p-3 border space-y-2.5',
            activePresetId === preset.id
              ? 'bg-blue-500/10 border-blue-400/50'
              : 'bg-[#111622] border-[#232d3f]',
          ]"
        >
          <div class="flex flex-col gap-2.5">
            <div class="min-w-0">
              <div class="text-sm font-medium text-white truncate">{{ preset.name }}</div>
              <div class="text-[11px] text-slate-400 mt-0.5 leading-relaxed">
                {{ optionsSummaryText(preset.options) }} · SDR {{ Object.keys(preset.sdr).length }} · HDR {{ Object.keys(preset.hdr).length }}
              </div>
            </div>
            <div class="flex flex-wrap items-center gap-1.5">
              <button
                type="button"
                :disabled="!online"
                class="h-8 px-2.5 rounded-lg bg-blue-500/20 border border-blue-400/40 text-blue-200 text-xs font-medium cursor-pointer disabled:opacity-50"
                @click="applyPreset(preset.id)"
              >
                应用
              </button>
              <button
                type="button"
                class="h-8 px-2.5 rounded-lg bg-[#1f2737] border border-[#2d394f] text-slate-200 text-xs cursor-pointer"
                @click="onCopyShareCode(preset)"
              >
                分享码
              </button>
              <button
                type="button"
                class="h-8 px-2.5 rounded-lg bg-[#1f2737] border border-[#2d394f] text-slate-300 text-xs cursor-pointer"
                @click="expandedOptionsId = expandedOptionsId === preset.id ? null : preset.id"
              >
                {{ expandedOptionsId === preset.id ? '收起' : '分组' }}
              </button>
              <button
                v-if="!['office', 'fps', 'cinema', 'night'].includes(preset.id)"
                type="button"
                class="h-8 px-2 rounded-lg bg-rose-500/15 border border-rose-500/30 text-rose-300 text-xs cursor-pointer"
                @click="deletePreset(preset.id)"
              >
                删
              </button>
            </div>
          </div>

          <div
            v-if="expandedOptionsId === preset.id"
            class="grid grid-cols-3 gap-x-2 gap-y-1.5 pt-2 border-t border-[#232d3f] text-xs text-slate-300"
          >
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.picture" class="accent-blue-500" @change="togglePresetOption(preset, 'picture')" />画面</label>
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.displaySync" class="accent-blue-500" @change="togglePresetOption(preset, 'displaySync')" />同步</label>
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.gameTools" class="accent-blue-500" @change="togglePresetOption(preset, 'gameTools')" />游戏</label>
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.screenLight" class="accent-blue-500" @change="togglePresetOption(preset, 'screenLight')" />灯效</label>
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.audio" class="accent-blue-500" @change="togglePresetOption(preset, 'audio')" />音频</label>
            <label class="flex items-center gap-1.5"><input type="checkbox" :checked="preset.options.inputSource" class="accent-blue-500" @change="togglePresetOption(preset, 'inputSource')" />信号源</label>
          </div>
        </div>
      </div>
    </section>
  </div>
</template>
