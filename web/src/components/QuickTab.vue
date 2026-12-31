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
  openRemote,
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
        <h2 class="text-base font-semibold text-[#F2F2F2]">快捷预设</h2>
        <span class="text-[13px] text-[#A8A8AE]">Web 端共享</span>
      </div>

      <div class="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-4 gap-2.5">
        <button
          v-for="preset in presets"
          :key="preset.id"
          type="button"
          :disabled="!online"
          :class="[
            'text-left rounded-xl p-3.5 border transition cursor-pointer disabled:opacity-50 min-h-[82px] flex flex-col justify-between',
            activePresetId === preset.id
              ? 'bg-[#4CC2FF]/12 border-[#4CC2FF]/60 ring-1 ring-[#4CC2FF]/30'
              : 'bg-[#353539] border-white/[0.07] hover:bg-[#3E3E43]',
          ]"
          @click="applyPreset(preset.id)"
        >
          <div class="flex items-start justify-between gap-2">
            <span class="font-medium text-[15px] text-[#F2F2F2] truncate">{{ preset.name }}</span>
            <span
              v-if="activePresetId === preset.id"
              class="shrink-0 w-2 h-2 mt-2 rounded-full bg-[#4CC2FF]"
            />
          </div>
          <p class="text-xs text-[#A8A8AE] truncate mt-1.5">
            {{ optionsSummaryText(preset.options) }}
          </p>
        </button>
      </div>
    </section>

    <!-- 2. Brightness & Volume -->
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-5">
      <h2 class="text-base font-semibold text-[#F2F2F2]">亮度与音量</h2>

      <div class="space-y-2.5">
        <div class="flex items-center justify-between text-[15px]">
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

      <div class="space-y-2.5">
        <div class="flex items-center justify-between text-[15px]">
          <span class="text-[#A8A8AE]">音量</span>
          <div class="flex items-center gap-2.5">
            <span class="tabular-nums text-[#4CC2FF] font-semibold">
              {{ monitor.muted ? '已静音' : monitor.volume }}
            </span>
            <button
              type="button"
              :disabled="!online"
              :class="[
                'px-3 py-1 rounded-lg text-[13px] font-medium border transition cursor-pointer disabled:opacity-50',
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
        <h2 class="text-base font-semibold text-[#F2F2F2]">信号源切换</h2>
        <span class="text-[13px] text-[#A8A8AE]">当前：{{ visibleSources.find(s => s.id === monitor.source)?.name || '未知' }}</span>
      </div>
      <div class="grid grid-cols-2 sm:grid-cols-4 md:grid-cols-2 gap-2.5">
        <button
          v-for="item in visibleSources"
          :key="item.id"
          type="button"
          :disabled="!online"
          :class="[
            'min-h-[48px] rounded-xl px-3 text-[15px] font-medium border transition cursor-pointer disabled:opacity-50',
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

    <!-- 4. Virtual Remote Entry -->
    <button
      type="button"
      class="md:col-span-2 w-full rounded-2xl bg-[#2B2B2E] border border-white/[0.08] hover:bg-[#323236] p-4 flex items-center justify-between gap-3 text-left transition cursor-pointer"
      @click="openRemote"
    >
      <div class="flex items-center gap-3 min-w-0">
        <span class="w-10 h-10 rounded-xl bg-[#353539] border border-white/[0.08] text-[#4CC2FF] flex items-center justify-center shrink-0">
          <svg class="w-5 h-5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <rect x="7" y="2.5" width="10" height="19" rx="3" />
            <circle cx="12" cy="9" r="2.2" />
            <path d="M10 15h.01M14 15h.01M10 18h4" />
          </svg>
        </span>
        <div class="min-w-0">
          <div class="text-base font-semibold text-[#F2F2F2]">虚拟遥控器</div>
          <div class="text-[13px] text-[#A8A8AE] truncate">方向键、菜单、返回与电源息屏</div>
        </div>
      </div>
      <svg class="w-5 h-5 text-[#A8A8AE] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
        <path d="M9 18l6-6-6-6" />
      </svg>
    </button>
  </div>
</template>
