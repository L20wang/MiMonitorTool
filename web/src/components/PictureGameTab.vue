<script setup lang="ts">
import { computed, ref } from 'vue'
import {
  BLACK_STRETCH_ITEMS,
  COLOR_TEMP_ITEMS,
  CROSSHAIR_ITEMS,
  FPS_COUNTER_ITEMS,
  GAME_TIMER_ITEMS,
  GAMUT_ITEMS,
  HDR_TONE_ITEMS,
  LOCAL_DIMMING_ITEMS,
  MEMC_ITEMS,
  RESPONSE_TIME_ITEMS,
  SNIPER_SCOPE_ITEMS,
  primaryPictureMode,
} from '../types/monitor.ts'
import {
  capabilities,
  isHdr,
  monitor,
  online,
  resetPictureMode,
  setColorGains,
  setParam,
  setPictureModeKind,
} from '../stores/monitorStore.ts'

const showFineTune = ref(false)
const currentModeKind = computed(() => primaryPictureMode(monitor.pictureMode))
</script>

<template>
  <div class="grid gap-4 lg:grid-cols-2">
    <!-- Picture Controls -->
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-4">
      <div class="flex items-center justify-between">
        <h2 class="text-sm font-semibold text-slate-200">画质调节</h2>
        <span class="text-[11px] px-2 py-0.5 rounded-full bg-slate-800 text-slate-300">
          {{ isHdr ? 'HDR 槽位' : 'SDR 槽位' }} · #{{ monitor.pictureMode }}
        </span>
      </div>

      <!-- Picture Mode -->
      <div class="space-y-1.5">
        <span class="text-xs text-slate-400">画面模式</span>
        <div class="grid grid-cols-3 gap-2">
          <button
            v-for="m in ([['standard', '标准'], ['game', '游戏'], ['movie', '电影']] as const)"
            :key="m[0]"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[42px] rounded-xl text-sm font-medium border transition cursor-pointer disabled:opacity-50',
              currentModeKind === m[0]
                ? 'bg-blue-500 border-blue-400 text-white'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
            ]"
            @click="setPictureModeKind(m[0])"
          >
            {{ m[1] }}
          </button>
        </div>
      </div>

      <!-- Local Dimming -->
      <div class="space-y-1.5">
        <span class="text-xs text-slate-400">精密控光</span>
        <div class="grid grid-cols-4 gap-2">
          <button
            v-for="item in LOCAL_DIMMING_ITEMS"
            :key="item.value"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
              monitor.localDimming === item.value
                ? 'bg-blue-500 border-blue-400 text-white font-medium'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
            ]"
            @click="setParam('local_dimming', item.value)"
          >
            {{ item.label }}
          </button>
        </div>
      </div>

      <!-- Color Temp -->
      <div class="space-y-2">
        <span class="text-xs text-slate-400">色温</span>
        <div class="grid grid-cols-5 gap-1.5">
          <button
            v-for="item in COLOR_TEMP_ITEMS"
            :key="item.value"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[40px] rounded-xl text-xs sm:text-sm border transition cursor-pointer disabled:opacity-50',
              monitor.colorTemp === item.value
                ? 'bg-blue-500 border-blue-400 text-white font-medium'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
            ]"
            @click="item.value === 3 ? setColorGains(monitor.redGain, monitor.greenGain, monitor.blueGain) : setParam('color_temp', item.value)"
          >
            {{ item.label }}
          </button>
        </div>

        <div v-if="monitor.colorTemp === 3" class="rounded-xl bg-[#0f141e] border border-[#232d3f] p-3 space-y-2.5">
          <div class="space-y-1">
            <div class="flex justify-between text-xs"><span class="text-rose-300">红增益 (R)</span><span class="font-mono text-slate-300">{{ monitor.redGain }}</span></div>
            <input type="range" min="524" max="1524" :value="monitor.redGain" class="gpro-slider" @input="setColorGains(Number(($event.target as HTMLInputElement).value), monitor.greenGain, monitor.blueGain)" />
          </div>
          <div class="space-y-1">
            <div class="flex justify-between text-xs"><span class="text-emerald-300">绿增益 (G)</span><span class="font-mono text-slate-300">{{ monitor.greenGain }}</span></div>
            <input type="range" min="524" max="1524" :value="monitor.greenGain" class="gpro-slider" @input="setColorGains(monitor.redGain, Number(($event.target as HTMLInputElement).value), monitor.blueGain)" />
          </div>
          <div class="space-y-1">
            <div class="flex justify-between text-xs"><span class="text-sky-300">蓝增益 (B)</span><span class="font-mono text-slate-300">{{ monitor.blueGain }}</span></div>
            <input type="range" min="524" max="1524" :value="monitor.blueGain" class="gpro-slider" @input="setColorGains(monitor.redGain, monitor.greenGain, Number(($event.target as HTMLInputElement).value))" />
          </div>
        </div>
      </div>

      <!-- Response Time -->
      <div class="space-y-1.5">
        <span class="text-xs text-slate-400">灰阶响应时间</span>
        <div class="grid grid-cols-3 gap-2">
          <button
            v-for="item in RESPONSE_TIME_ITEMS"
            :key="item.value"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
              monitor.responseTime === item.value
                ? 'bg-blue-500 border-blue-400 text-white font-medium'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
            ]"
            @click="setParam('response_time', item.value)"
          >
            {{ item.label }}
          </button>
        </div>
      </div>

      <!-- HDR Tone Mapping -->
      <div v-if="isHdr" class="space-y-1.5">
        <span class="text-xs text-amber-300">HDR 色调映射</span>
        <div class="grid grid-cols-4 gap-2">
          <button
            v-for="item in HDR_TONE_ITEMS"
            :key="item.value"
            type="button"
            :disabled="!online"
            :class="[
              'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
              monitor.hdrToneMapping === item.value
                ? 'bg-amber-500 border-amber-400 text-slate-950 font-semibold'
                : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
            ]"
            @click="setParam('hdr_tone_mapping', item.value)"
          >
            {{ item.label }}
          </button>
        </div>
      </div>

      <!-- Gamut & MEMC selects -->
      <div class="grid grid-cols-2 gap-3">
        <label class="space-y-1.5 block">
          <span class="text-xs text-slate-400">色域</span>
          <select
            :value="monitor.gamut"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('gamut', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in GAMUT_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>
        <label class="space-y-1.5 block">
          <span class="text-xs text-slate-400">运动补偿 (MEMC)</span>
          <select
            :value="monitor.memc"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('memc', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in MEMC_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>
      </div>

      <!-- Switches -->
      <div class="divide-y divide-[#232d3f] rounded-xl bg-[#111622] px-3">
        <div class="flex items-center justify-between py-2.5">
          <span class="text-sm text-slate-200">自动光感</span>
          <button
            type="button"
            :disabled="!online"
            :class="[
              'w-12 h-7 rounded-full p-0.5 transition cursor-pointer',
              monitor.lightSensor ? 'bg-blue-500' : 'bg-slate-700',
            ]"
            @click="setParam('light_sensor', monitor.lightSensor ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.lightSensor ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>
        <div v-if="capabilities.hasDynamicDefinition" class="flex items-center justify-between py-2.5">
          <span class="text-sm text-slate-200">动态清晰度</span>
          <button
            type="button"
            :disabled="!online"
            :class="[
              'w-12 h-7 rounded-full p-0.5 transition cursor-pointer',
              monitor.dynamicDefinition ? 'bg-blue-500' : 'bg-slate-700',
            ]"
            @click="setParam('dynamic_definition', monitor.dynamicDefinition ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.dynamicDefinition ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>
      </div>

      <!-- Collapsible fine-tune sliders -->
      <div class="space-y-3">
        <button
          type="button"
          class="w-full flex items-center justify-between px-3 py-2.5 rounded-xl bg-[#1f2737] border border-[#2d394f] text-sm text-slate-200 cursor-pointer"
          @click="showFineTune = !showFineTune"
        >
          <span>画面微调（黑电平 / 对比度 / 饱和度 / 色调 / 锐度）</span>
          <span class="text-xs text-slate-400">{{ showFineTune ? '收起' : '展开' }}</span>
        </button>

        <div v-if="showFineTune" class="rounded-xl bg-[#0f141e] border border-[#232d3f] p-3.5 space-y-3.5">
          <div
            v-for="s in ([
              ['black_level', '黑色级别', monitor.blackLevel],
              ['contrast', '对比度', monitor.contrast],
              ['saturation', '饱和度', monitor.saturation],
              ['hue', '色调', monitor.hue],
              ['sharpness', '锐度', monitor.sharpness],
            ] as const)"
            :key="s[0]"
            class="space-y-1.5"
          >
            <div class="flex justify-between text-xs">
              <span class="text-slate-300">{{ s[1] }}</span>
              <span class="font-mono text-blue-400">{{ s[2] }}</span>
            </div>
            <input
              type="range"
              min="0"
              max="100"
              :value="s[2]"
              class="gpro-slider"
              @input="setParam(s[0], Number(($event.target as HTMLInputElement).value), true)"
            />
          </div>
        </div>
      </div>

      <button
        type="button"
        :disabled="!online"
        class="w-full h-10 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-xs font-medium text-slate-300 cursor-pointer disabled:opacity-50"
        @click="resetPictureMode"
      >
        恢复当前画面模式默认
      </button>
    </section>

    <!-- Game Tools & Sync -->
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-4 space-y-4 self-start">
      <h2 class="text-sm font-semibold text-slate-200">游戏与同步</h2>

      <div class="divide-y divide-[#232d3f] rounded-xl bg-[#111622] px-3">
        <div class="flex items-center justify-between py-3">
          <div>
            <div class="text-sm text-slate-200">320Hz 竞技模式</div>
            <div class="text-[11px] text-slate-500">切换双模分辨率/高刷 EDID</div>
          </div>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.mode320 ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('mode_320', monitor.mode320 ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.mode320 ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>

        <div class="flex items-center justify-between py-3">
          <span class="text-sm text-slate-200">FreeSync Premium Pro</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.freesync ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('freesync', monitor.freesync ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.freesync ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>

        <div class="flex items-center justify-between py-3">
          <span class="text-sm text-slate-200">动态准星</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.dynamicCrosshair ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('dynamic_crosshair', monitor.dynamicCrosshair ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.dynamicCrosshair ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>

        <div class="flex items-center justify-between py-3">
          <span class="text-sm text-slate-200">狙击夜视</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.sniperNight ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('sniper_night', monitor.sniperNight ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.sniperNight ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>

        <div v-if="capabilities.fpsBinaryOnly" class="flex items-center justify-between py-3">
          <span class="text-sm text-slate-200">FPS 帧率显示</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.fpsCounterLegacy ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('fps_counter_legacy', monitor.fpsCounterLegacy ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.fpsCounterLegacy ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>

        <div v-if="capabilities.hasStopwatch" class="flex items-center justify-between py-3">
          <span class="text-sm text-slate-200">屏幕秒表</span>
          <button
            type="button"
            :disabled="!online"
            :class="['w-12 h-7 rounded-full p-0.5 transition cursor-pointer', monitor.stopwatch ? 'bg-blue-500' : 'bg-slate-700']"
            @click="setParam('stopwatch', monitor.stopwatch ? 0 : 1)"
          >
            <span :class="['block w-6 h-6 rounded-full bg-white transition-transform', monitor.stopwatch ? 'translate-x-5' : 'translate-x-0']" />
          </button>
        </div>
      </div>

      <div class="grid grid-cols-2 gap-3">
        <label class="space-y-1.5 block">
          <span class="text-xs text-slate-400">游戏准星</span>
          <select
            :value="monitor.crosshair"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('crosshair', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in CROSSHAIR_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label class="space-y-1.5 block">
          <span class="text-xs text-slate-400">狙击镜</span>
          <select
            :value="monitor.sniperScope"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('sniper_scope', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in SNIPER_SCOPE_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label v-if="!capabilities.fpsBinaryOnly" class="space-y-1.5 block">
          <span class="text-xs text-slate-400">FPS 计数器</span>
          <select
            :value="monitor.fpsCounter"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('fps_counter', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in FPS_COUNTER_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label v-if="capabilities.hasGameTimer" class="space-y-1.5 block">
          <span class="text-xs text-slate-400">游戏定时器</span>
          <select
            :value="monitor.gameTimer"
            :disabled="!online"
            class="w-full h-10 px-3 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-100 text-sm focus:outline-none focus:border-blue-400"
            @change="setParam('game_timer', Number(($event.target as HTMLSelectElement).value))"
          >
            <option v-for="item in GAME_TIMER_ITEMS" :key="item.value" :value="item.value">{{ item.label }}</option>
          </select>
        </label>

        <label v-if="capabilities.hasBlackStretch" class="space-y-1.5 block col-span-2">
          <span class="text-xs text-slate-400">暗场增强 Pro</span>
          <div class="grid grid-cols-4 gap-2">
            <button
              v-for="item in BLACK_STRETCH_ITEMS"
              :key="item.value"
              type="button"
              :disabled="!online"
              :class="[
                'min-h-[40px] rounded-xl text-sm border transition cursor-pointer disabled:opacity-50',
                monitor.blackStretch === item.value
                  ? 'bg-blue-500 border-blue-400 text-white font-medium'
                  : 'bg-[#1f2737] border-[#2d394f] text-slate-200 hover:border-slate-500',
              ]"
              @click="setParam('black_stretch', item.value)"
            >
              {{ item.label }}
            </button>
          </div>
        </label>
      </div>
    </section>
  </div>
</template>
