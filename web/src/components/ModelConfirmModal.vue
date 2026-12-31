<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { MODEL_OPTIONS, modelDisplayName, type MonitorModel } from '../types/monitor.ts'
import {
  autoDetectedModel,
  confirmModelSelection,
  modelOverride,
  monitor,
} from '../stores/monitorStore.ts'

const selected = ref<MonitorModel>(modelOverride.value)

watch(
  () => autoDetectedModel.value,
  (detected) => {
    if (selected.value === 'auto' && detected === 'auto') {
      selected.value = '32u_2026'
    }
  },
  { immediate: true },
)

const detectedLabel = computed(() => {
  if (autoDetectedModel.value !== 'auto') return modelDisplayName(autoDetectedModel.value)
  return monitor.marketName || ''
})

function onConfirm(): void {
  confirmModelSelection(selected.value)
}
</script>

<template>
  <div
    role="dialog"
    aria-modal="true"
    aria-labelledby="model-confirm-title"
    class="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/70 backdrop-blur-sm"
  >
    <div class="w-full max-w-sm rounded-2xl bg-[#2B2B2E] border border-white/[0.1] p-5 shadow-2xl space-y-4">
      <div class="space-y-1.5">
        <h2 id="model-confirm-title" class="text-base font-semibold text-[#F2F2F2]">
          确认显示器型号
        </h2>
        <p class="text-[13px] leading-relaxed text-[#A8A8AE]">
          不同型号的接口、灯效与游戏菜单略有差异，请确认当前连接的显示器型号（后续可在「设置」中修改）。
        </p>
      </div>

      <div
        v-if="detectedLabel"
        class="rounded-xl bg-[#4CC2FF]/10 border border-[#4CC2FF]/35 px-3.5 py-2.5 text-[13px] text-[#F2F2F2]"
      >
        <span class="text-[#A8A8AE]">自动识别：</span>
        <span class="font-semibold text-[#4CC2FF]">{{ detectedLabel }}</span>
      </div>
      <div
        v-else
        class="rounded-xl bg-amber-500/12 border border-amber-400/35 px-3.5 py-2.5 text-[13px] text-amber-200"
      >
        未能自动识别型号，请手动选择你的显示器机型。
      </div>

      <div class="space-y-2">
        <button
          v-for="opt in MODEL_OPTIONS"
          :key="opt.value"
          type="button"
          :class="[
            'w-full min-h-[46px] px-3.5 rounded-xl border text-left text-[15px] flex items-center justify-between gap-2 transition cursor-pointer',
            selected === opt.value
              ? 'bg-[#4CC2FF]/15 border-[#4CC2FF]/70 text-[#F2F2F2] font-semibold'
              : 'bg-[#353539] border-white/[0.07] text-[#F2F2F2] hover:bg-[#3E3E43]',
          ]"
          @click="selected = opt.value"
        >
          <span>{{ opt.label }}</span>
          <span
            :class="[
              'w-4 h-4 rounded-full border-2 flex items-center justify-center shrink-0',
              selected === opt.value ? 'border-[#4CC2FF]' : 'border-[#7A7A82]',
            ]"
          >
            <span v-if="selected === opt.value" class="w-2 h-2 rounded-full bg-[#4CC2FF]" />
          </span>
        </button>
      </div>

      <button
        type="button"
        class="w-full h-11 rounded-xl bg-[#4CC2FF] hover:bg-[#66CCFF] text-[#0B1924] text-[15px] font-semibold transition cursor-pointer"
        @click="onConfirm"
      >
        确认并开始使用
      </button>
    </div>
  </div>
</template>
