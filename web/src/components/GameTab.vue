<script setup lang="ts">
import {
  BLACK_STRETCH_ITEMS,
  CROSSHAIR_ITEMS,
  FPS_COUNTER_ITEMS,
  GAME_TIMER_ITEMS,
  SNIPER_SCOPE_ITEMS,
} from '../types/monitor.ts'
import { capabilities, monitor, online, setParam } from '../stores/monitorStore.ts'
</script>

<template>
  <div class="max-w-2xl mx-auto">
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-4 space-y-4">
      <h2 class="text-[14px] font-semibold text-[#F2F2F2]">游戏与同步</h2>

      <div class="divide-y divide-white/[0.08] rounded-xl bg-[#232326] border border-white/[0.06] px-3.5">
        <div class="flex items-center justify-between gap-3 py-3">
          <div>
            <div class="text-[13px] text-[#F2F2F2]">320Hz 竞技模式</div>
            <div class="text-[11px] text-[#7A7A82] mt-0.5">切换双模分辨率 / 高刷 EDID</div>
          </div>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.mode320 ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('mode_320', monitor.mode320 ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.mode320 ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>

        <div class="flex items-center justify-between gap-3 py-3">
          <span class="text-[13px] text-[#F2F2F2]">FreeSync Premium Pro</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.freesync ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('freesync', monitor.freesync ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.freesync ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>

        <div class="flex items-center justify-between gap-3 py-3">
          <span class="text-[13px] text-[#F2F2F2]">动态准星</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.dynamicCrosshair ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('dynamic_crosshair', monitor.dynamicCrosshair ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.dynamicCrosshair ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>

        <div class="flex items-center justify-between gap-3 py-3">
          <span class="text-[13px] text-[#F2F2F2]">狙击夜视</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.sniperNight ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('sniper_night', monitor.sniperNight ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.sniperNight ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>

        <div v-if="capabilities.fpsBinaryOnly" class="flex items-center justify-between gap-3 py-3">
          <span class="text-[13px] text-[#F2F2F2]">FPS 帧率显示</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.fpsCounterLegacy ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('fps_counter_legacy', monitor.fpsCounterLegacy ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.fpsCounterLegacy ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>

        <div v-if="capabilities.hasStopwatch" class="flex items-center justify-between gap-3 py-3">
          <span class="text-[13px] text-[#F2F2F2]">屏幕秒表</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer shrink-0', monitor.stopwatch ? 'bg-[#4CC2FF]' : 'bg-[#45454A]']"
            @click="setParam('stopwatch', monitor.stopwatch ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full transition-transform', monitor.stopwatch ? 'translate-x-5 bg-[#0B1924]' : 'translate-x-0 bg-[#F2F2F2]']" />
          </button>
        </div>
      </div>

      <div class="grid grid-cols-2 gap-3">
        <label class="space-y-1.5 block">
          <span class="text-xs text-[#A8A8AE]">游戏准星</span>
          <select
            :value="monitor.crosshair"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#353539] border border-white/[0.08] text-[#F2F2F2] text-[13px] focus:border-[#4CC2FF]"
            @change="setParam('crosshair', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in CROSSHAIR_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label class="space-y-1.5 block">
          <span class="text-xs text-[#A8A8AE]">狙击镜</span>
          <select
            :value="monitor.sniperScope"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#353539] border border-white/[0.08] text-[#F2F2F2] text-[13px] focus:border-[#4CC2FF]"
            @change="setParam('sniper_scope', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in SNIPER_SCOPE_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label v-if="!capabilities.fpsBinaryOnly" class="space-y-1.5 block">
          <span class="text-xs text-[#A8A8AE]">FPS 计数器</span>
          <select
            :value="monitor.fpsCounter"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#353539] border border-white/[0.08] text-[#F2F2F2] text-[13px] focus:border-[#4CC2FF]"
            @change="setParam('fps_counter', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in FPS_COUNTER_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label v-if="capabilities.hasGameTimer" class="space-y-1.5 block">
          <span class="text-xs text-[#A8A8AE]">游戏定时器</span>
          <select
            :value="monitor.gameTimer"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#353539] border border-white/[0.08] text-[#F2F2F2] text-[13px] focus:border-[#4CC2FF]"
            @change="setParam('game_timer', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in GAME_TIMER_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <div v-if="capabilities.hasBlackStretch" class="space-y-1.5 col-span-2">
          <span class="text-xs text-[#A8A8AE]">暗场增强 Pro</span>
          <div class="grid grid-cols-4 gap-2">
            <button
              v-for="item in BLACK_STRETCH_ITEMS"
              :key="item.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[40px] rounded-xl text-[13px] border transition cursor-pointer disabled:opacity-50',
                monitor.blackStretch === item.value
                  ? 'bg-[#4CC2FF] border-[#4CC2FF] text-[#0B1924] font-semibold'
                  : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
              ]"
              @click="setParam('black_stretch', item.value)"
            >
              {{ item.label }}
            </button>
          </div>
        </div>
      </div>
    </section>
  </div>
</template>
