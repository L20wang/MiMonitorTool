<script setup lang="ts">
import { online, sendKey } from '../stores/monitorStore.ts'
</script>

<template>
  <div class="max-w-md mx-auto space-y-4">
    <section class="rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-5 space-y-5">
      <!-- Top Row: Power / Menu -->
      <div class="flex items-center justify-between">
        <button
          type="button"
          :disabled="!online"
          class="h-12 px-4 rounded-xl bg-[#FF99A4]/12 border border-[#FF99A4]/35 text-[#FFD6DB] hover:bg-[#FF99A4]/20 text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_POWER')"
        >
          电源 / 息屏
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 px-4 rounded-xl bg-[#353539] border border-white/[0.08] text-[#F2F2F2] hover:bg-[#3E3E43] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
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
          class="h-16 rounded-2xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_UP')"
        >
          ▲
        </button>
        <div />

        <button
          type="button"
          :disabled="!online"
          aria-label="向左"
          class="h-16 rounded-2xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_LEFT')"
        >
          ◀
        </button>
        <button
          type="button"
          :disabled="!online"
          aria-label="确认"
          class="h-16 rounded-2xl bg-[#4CC2FF] border border-[#4CC2FF] hover:bg-[#66CCFF] text-[#0B1924] font-semibold text-base shadow-lg shadow-black/30 active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_CENTER')"
        >
          OK
        </button>
        <button
          type="button"
          :disabled="!online"
          aria-label="向右"
          class="h-16 rounded-2xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_DPAD_RIGHT')"
        >
          ▶
        </button>

        <div />
        <button
          type="button"
          :disabled="!online"
          aria-label="向下"
          class="h-16 rounded-2xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-xl active:scale-95 transition cursor-pointer disabled:opacity-50"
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
          class="h-12 rounded-xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_BACK')"
        >
          返回
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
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
          class="h-12 rounded-xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_DOWN')"
        >
          音量 -
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_MUTE')"
        >
          静音
        </button>
        <button
          type="button"
          :disabled="!online"
          class="h-12 rounded-xl bg-[#353539] border border-white/[0.08] hover:bg-[#3E3E43] text-[#F2F2F2] text-[13px] font-medium active:scale-95 transition cursor-pointer disabled:opacity-50"
          @click="sendKey('KEYCODE_VOLUME_UP')"
        >
          音量 +
        </button>
      </div>
    </section>
  </div>
</template>
