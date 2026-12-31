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
    <!-- 1. Quick Presets -->
    <section class="md:col-span-2 rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-3">
      <div class="flex items-center justify-between gap-2">
        <h2 class="text-[14px] font-semibold text-[#F2F2F2]">快捷预设</h2>
        <span class="text-xs text-[#A8A8AE]">Web 端共享</span>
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
              ? 'bg-[#4CC2FF]/12 border-[#4CC2FF]/60 ring-1 ring-[#4CC2FF]/30'
              : 'bg-[#353539] border-white/[0.07] hover:bg-[#3E3E43]',
          ]"
          @click="applyPreset(preset.id)"
        >
          <div class="flex items-start justify-between gap-2">
            <span class="font-medium text-[13px] text-[#F2F2F2] truncate">{{ preset.name }}</span>
            <span
              v-if="activePresetId === preset.id"
              class="shrink-0 w-2 h-2 mt-1.5 rounded-full bg-[#4CC2FF]"
            />
          </div>
          <p class="text-[11px] text-[#A8A8AE] truncate mt-1.5">
            {{ optionsSummaryText(preset.options) }}
          </p>
        </button>
      </div>
    </section>

    <!-- 2. Brightness & Volume -->
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-5">
      <h2 class="text-[14px] font-semibold text-[#F2F2F2]">亮度与音量</h2>

      <div class="space-y-2">
        <div class="flex items-center justify-between text-[13px]">
          <span class="text-[#A8A8AE]">背光亮度</span>
          <span class="tabular-nums text-[#4CC2FF] font-semibold">{{ monitor.backlight }}%</span>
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
        <div class="flex items-center justify-between text-[13px]">
          <span class="text-[#A8A8AE]">音量</span>
          <div class="flex items-center gap-2">
            <span class="tabular-nums text-[#4CC2FF] font-semibold">
              {{ monitor.muted ? '已静音' : monitor.volume }}
            </span>
            <button
              type="button"
              :disabled="!online"
              :class="[
                'px-2.5 py-1 rounded-lg text-xs font-medium border transition cursor-pointer disabled:opacity-50',
                monitor.muted
                  ? 'bg-[#FF99A4]/15 border-[#FF99A4]/40 text-[#FFD6DB]'
                  : 'bg-[#353539] border-white/[0.08] text-[#F2F2F2] hover:bg-[#3E3E43]',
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

    <!-- 3. Input Source -->
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 flex flex-col justify-between gap-4">
      <div class="flex items-center justify-between gap-2">
        <h2 class="text-[14px] font-semibold text-[#F2F2F2]">信号源切换</h2>
        <span class="text-xs text-[#A8A8AE]">当前：{{ visibleSources.find(s => s.id === monitor.source)?.name || '未知' }}</span>
      </div>
      <div class="grid grid-cols-2 sm:grid-cols-4 md:grid-cols-2 gap-2.5">
        <button
          v-for="item in visibleSources"
          :key="item.id"
          type="button"
          :disabled="!online"
          :class="[
            'min-h-[46px] rounded-xl px-3 text-[13px] font-medium border transition cursor-pointer disabled:opacity-50',
            monitor.source === item.id
              ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
              : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
          ]"
          @click="switchSource(item.id)"
        >
          {{ item.name }}
        </button>
      </div>
    </section>
  </div>
</template>
