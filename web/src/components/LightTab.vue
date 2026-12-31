<script setup lang="ts">
import { computed } from 'vue'
import {
  BACK_LIGHT_MODE_ITEMS,
  BACK_LIGHT_SWATCHES,
  SCREEN_LIGHT_COLOR_ITEMS,
  SCREEN_LIGHT_MODE_ITEMS,
  SCREEN_LIGHT_TEMP_ITEMS,
  SOUND_OUTPUT_ITEMS,
} from '../types/monitor.ts'
import {
  capabilities,
  monitor,
  online,
  openRemote,
  setBackLight,
  setParam,
  setScreenLight,
} from '../stores/monitorStore.ts'

const visibleSoundOutputs = computed(() =>
  SOUND_OUTPUT_ITEMS.filter((item) => item.value !== 8 || capabilities.value.hasEarc),
)
</script>

<template>
  <div class="max-w-2xl mx-auto space-y-4">
    <!-- Lighting -->
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-4">
      <h2 class="text-base font-semibold text-[#F2F2F2]">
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
              'min-h-[44px] rounded-xl text-[15px] border transition cursor-pointer disabled:opacity-50',
              monitor.backLightMode === item.value
                ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
                : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
            ]"
            @click="setBackLight(item.value, monitor.backLightColor)"
          >
            {{ item.label }}
          </button>
        </div>
        <div v-if="monitor.backLightMode === 1 || monitor.backLightMode === 2" class="space-y-2">
          <span class="text-[13px] text-[#A8A8AE]">预设颜色（12 色）</span>
          <div class="grid grid-cols-6 gap-2">
            <button
              v-for="sw in BACK_LIGHT_SWATCHES"
              :key="sw.value"
              type="button"
              :title="sw.name"
              :disabled="!online"
              :class="[
                'h-11 rounded-xl flex items-center justify-center border transition cursor-pointer',
                monitor.backLightColor === sw.value
                  ? 'bg-[#4CC2FF]/15 border-[#4CC2FF] ring-1 ring-[#4CC2FF]/50'
                  : 'bg-[#353539] border-white/[0.07] hover:bg-[#3E3E43]',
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
              'min-h-[44px] rounded-xl text-[14px] whitespace-nowrap border transition cursor-pointer disabled:opacity-50',
              monitor.lightMode === item.value
                ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
                : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
            ]"
            @click="setScreenLight(item.value, monitor.lightBrightness, monitor.lightTemp, monitor.lightColor)"
          >
            {{ item.label }}
          </button>
        </div>

        <div v-if="monitor.lightMode === 0 || monitor.lightMode === 2" class="space-y-2">
          <div class="flex justify-between text-[14px]">
            <span class="text-[#A8A8AE]">灯效亮度</span>
            <span class="tabular-nums text-[#4CC2FF] font-semibold">{{ monitor.lightBrightness + 1 }} / 15</span>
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
              'min-h-[44px] rounded-xl text-[15px] border transition cursor-pointer disabled:opacity-50',
              monitor.lightTemp === t.value
                ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
                : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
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
              'min-h-[44px] rounded-xl text-[14px] whitespace-nowrap border transition cursor-pointer disabled:opacity-50',
              monitor.lightColor === c.value
                ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
                : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
            ]"
            @click="setScreenLight(2, monitor.lightBrightness, monitor.lightTemp, c.value)"
          >
            {{ c.label }}
          </button>
        </div>
      </template>
    </section>

    <!-- Sound Output -->
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-3">
      <h2 class="text-base font-semibold text-[#F2F2F2]">声音输出</h2>
      <div class="grid gap-2" :class="visibleSoundOutputs.length === 3 ? 'grid-cols-3' : 'grid-cols-2'">
        <button
          v-for="item in visibleSoundOutputs"
          :key="item.value"
          type="button"
          :disabled="!online"
          :class="[
            'min-h-[46px] rounded-xl text-[14px] whitespace-nowrap border transition cursor-pointer disabled:opacity-50',
            monitor.soundOutput === item.value
              ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
              : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
          ]"
          @click="setParam('sound_output', item.value)"
        >
          {{ item.label }}
        </button>
      </div>
    </section>

    <!-- Virtual Remote Entry -->
    <button
      type="button"
      class="w-full rounded-2xl bg-[#2B2B2E] border border-white/[0.08] hover:bg-[#323236] p-4 flex items-center justify-between gap-3 text-left transition cursor-pointer"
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
