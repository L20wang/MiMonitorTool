<script setup lang="ts">
import { computed } from 'vue'
import { SOURCE_ITEMS } from '../types/monitor.ts'
import { optionsSummaryText } from '../core/presetEngine.ts'
import {
  activePresetId,
  applyPreset,
  capabilities,
  monitor,
  online,
  presets,
  setBacklight,
  setVolume,
  switchSource,
  toggleMute,
} from '../stores/monitorStore.ts'

const visibleSources = computed(() =>
  SOURCE_ITEMS.filter((item) => item.id !== 30 || capabilities.value.hasUsbC),
)
</script>

<template>
  <div class="grid gap-4 md:grid-cols-2">
    <!-- Brightness & Volume -->
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-5">
      <h2 class="text-sm font-semibold text-slate-200">亮度与音量</h2>

      <div class="space-y-2">
        <div class="flex items-center justify-between text-sm">
          <span class="text-slate-300">背光亮度</span>
          <span class="font-mono text-blue-400 font-semibold">{{ monitor.backlight }}%</span>
        </div>
        <input
          type="range"
          min="1"
          max="100"
          :value="monitor.backlight"
          class="gpro-slider"
          @input="setBacklight(Number(($event.target as HTMLInputElement).value))"
        />
      </div>

      <div class="space-y-2">
        <div class="flex items-center justify-between text-sm">
          <span class="text-slate-300">音量</span>
          <div class="flex items-center gap-2">
            <span class="font-mono text-blue-400 font-semibold">
              {{ monitor.muted ? '已静音' : monitor.volume }}
            </span>
            <button
              type="button"
              :disabled="!online"
              :class="[
                'px-2.5 py-1 rounded-lg text-xs font-medium border transition cursor-pointer',
                monitor.muted
                  ? 'bg-rose-500/20 border-rose-400/50 text-rose-200'
                  : 'bg-[#1f2737] border-[#313e56] text-slate-300 hover:bg-[#273145]',
              ]"
              @click="toggleMute"
            >
              {{ monitor.muted ? '取消静音' : '静音' }}
            </button>
          </div>
        </div>
        <input
          type="range"
          min="0"
          max="100"
          :value="monitor.volume"
          class="gpro-slider"
          @input="setVolume(Number(($event.target as HTMLInputElement).value))"
        />
      </div>
    </section>

    <!-- Input Source -->
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 flex flex-col justify-between gap-4">
      <div class="flex items-center justify-between">
        <h2 class="text-sm font-semibold text-slate-200">信号源切换</h2>
        <span class="text-xs text-slate-500">当前：{{ visibleSources.find(s => s.id === monitor.source)?.name || '未知' }}</span>
      </div>
      <div class="grid grid-cols-2 sm:grid-cols-4 md:grid-cols-2 gap-2.5">
        <button
          v-for="item in visibleSources"
          :key="item.id"
          type="button"
          :disabled="!online"
          :class="[
            'min-h-[48px] rounded-xl px-3 text-sm font-medium border transition cursor-pointer disabled:opacity-50',
            monitor.source === item.id
              ? 'bg-blue-500 border-blue-400 text-white shadow-lg shadow-blue-900/30'
              : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
          ]"
          @click="switchSource(item.id)"
        >
          {{ item.name }}
        </button>
      </div>
    </section>

    <!-- Quick Presets -->
    <section class="md:col-span-2 rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-3">
      <div class="flex items-center justify-between">
        <h2 class="text-sm font-semibold text-slate-200">快捷预设</h2>
        <span class="text-xs text-slate-400">保存在显示器端，多设备共享</span>
      </div>

      <div class="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-4 gap-2.5">
        <button
          v-for="preset in presets"
          :key="preset.id"
          type="button"
          :disabled="!online"
          :class="[
            'text-left rounded-xl p-3.5 border transition cursor-pointer disabled:opacity-50 min-h-[76px] flex flex-col justify-between',
            activePresetId === preset.id
              ? 'bg-blue-500/15 border-blue-400/70 ring-1 ring-blue-400/40'
              : 'bg-[#1f2737] border-[#2d394f] hover:border-slate-500',
          ]"
          @click="applyPreset(preset.id)"
        >
          <div class="flex items-start justify-between gap-2">
            <span class="font-medium text-sm text-white truncate">{{ preset.name }}</span>
            <span
              v-if="activePresetId === preset.id"
              class="shrink-0 w-2 h-2 mt-1.5 rounded-full bg-blue-400"
            />
          </div>
          <p class="text-[11px] text-slate-400 truncate mt-1.5">
            {{ optionsSummaryText(preset.options) }}
          </p>
        </button>
      </div>
    </section>
  </div>
</template>
