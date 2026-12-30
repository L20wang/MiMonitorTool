<script setup lang="ts">
import { online, sendKey } from '../stores/monitorStore.ts'
</script>

<template>
  <div class="max-w-md mx-auto space-y-4">
    <section class="rounded-2xl bg-[#161b26] border border-[#232d3f] p-5 space-y-5">
      <!-- Top Row: Power / Menu -->
      <div class="flex items-center justify-between">
        <button
          type="button"
          :disabled="!online"
          class="h-12 px-4 rounded-xl bg-rose-500/15 border border-rose-500/35 text-rose-200 hover:bg-rose-500/25 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_POWER')"
        >
          电源 / 息屏
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 px-4 rounded-xl bg-[#1f2737] border border-[#2d394f] text-slate-200 hover:border-slate-500 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_MENU')"
        >
          菜单
        </button>
      </div>

      <!-- Ergonomic D-Pad -->
      <div class="grid grid-cols-3 gap-2.5 max-w-[260px] mx-auto py-2">
        <div />
        <button
          type="button"
          :disabled="!online"
          aria-label="向上"
          class="h-16 rounded-2xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-white text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_UP')"
        >
          ▲
        </button>
        <div />

        <button
          type="button"
          :disabled="!online"
          aria-label="向左"
          class="h-16 rounded-2xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-white text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_LEFT')"
        >
          ◀
        </button>
        <button
          type="button"
          :disabled="!online"
          aria-label="确认"
          class="h-16 rounded-2xl bg-blue-500 border border-blue-400 hover:bg-blue-400 text-white font-semibold text-base shadow-lg shadow-blue-900/40 active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_CENTER')"
        >
          OK
        </button>
        <button
          type="button"
          :disabled="!online"
          aria-label="向右"
          class="h-16 rounded-2xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-white text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_RIGHT')"
        >
          ▶
        </button>

        <div />
        <button
          type="button"
          :disabled="!online"
          aria-label="向下"
          class="h-16 rounded-2xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-white text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_DOWN')"
        >
          ▼
        </button>
        <div />
      </div>

      <!-- Back / Home -->
      <div class="grid grid-cols-2 gap-3">
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-slate-200 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_BACK')"
        >
          返回
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-slate-200 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_HOME')"
        >
          主页
        </button>
      </div>

      <!-- Volume row -->
      <div class="grid grid-cols-3 gap-2.5 pt-1">
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-slate-200 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_DOWN')"
        >
          音量 -
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-slate-200 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_MUTE')"
        >
          静音
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#1f2737] border border-[#2d394f] hover:border-slate-500 text-slate-200 text-sm font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_UP')"
        >
          音量 +
        </button>
      </div>
    </section>
  </div>
</template>
