<script setup lang="ts">
import { ref } from 'vue'
import { authError, authPhase, busy, deviceName, loginWithToken } from '../stores/monitorStore.ts'

const tokenInput = ref('')

async function onSubmit(): Promise<void> {
  await loginWithToken(tokenInput.value)
}
</script>

<template>
  <div class="min-h-screen flex items-center justify-center p-5 bg-[#1C1C1E]">
    <div class="w-full max-w-sm rounded-2xl bg-[#2B2B2E] border border-white/[0.08] p-6 shadow-2xl">
      <div class="flex items-center gap-3 mb-5">
        <img src="/icon.svg" alt="GProControl" class="w-11 h-11 rounded-xl shrink-0" />
        <div class="min-w-0">
          <h1 class="text-lg font-semibold text-[#F2F2F2] truncate">GProControl</h1>
          <p class="text-[13px] text-[#A8A8AE] truncate">
            {{ deviceName || 'Redmi G Pro 显示器控制台' }}
          </p>
        </div>
      </div>

      <div v-if="authPhase === 'pairing'" class="py-8 text-center">
        <div class="mx-auto mb-3 w-8 h-8 rounded-full border-2 border-[#4CC2FF] border-t-transparent animate-spin" />
        <p class="text-[15px] text-[#F2F2F2]">正在通过扫码配对码安全连接…</p>
      </div>

      <div v-else-if="authPhase === 'checking'" class="py-8 text-center">
        <div class="mx-auto mb-3 w-7 h-7 rounded-full border-2 border-[#45454A] border-t-[#4CC2FF] animate-spin" />
        <p class="text-[15px] text-[#A8A8AE]">正在检查连接状态…</p>
      </div>

      <form v-else class="space-y-4" @submit.prevent="onSubmit">
        <p class="text-[13px] leading-relaxed text-[#A8A8AE]">
          使用手机相机扫描显示器 <span class="text-[#F2F2F2] font-medium">GProControl 伴侣服务</span> 上的二维码可免输直接进入；或手动输入屏幕上显示的 10 位配对 Token。
        </p>

        <div>
          <label class="block text-[13px] font-medium text-[#A8A8AE] mb-1.5" for="token-input">
            配对 Token
          </label>
          <input
            id="token-input"
            v-model="tokenInput"
            type="text"
            autocomplete="off"
            autocapitalize="characters"
            spellcheck="false"
            maxlength="32"
            placeholder="例如：ABCD2345EF"
            class="w-full h-12 px-3.5 rounded-xl bg-[#1C1C1E] border border-white/[0.1] text-[#F2F2F2] placeholder-[#7A7A82] font-mono tracking-widest uppercase text-center text-base focus:border-[#4CC2FF]"
          />
        </div>

        <p
          v-if="authError"
          role="alert"
          class="text-[13px] text-[#FFD6DB] bg-[#FF99A4]/12 border border-[#FF99A4]/35 rounded-xl px-3 py-2.5 leading-relaxed"
        >
          {{ authError }}
        </p>

        <button
          type="submit"
          :disabled="busy || !tokenInput.trim()"
          class="w-full h-12 rounded-xl bg-[#4CC2FF] hover:bg-[#66CCFF] disabled:opacity-50 text-[#0B1924] font-semibold text-[15px] transition cursor-pointer"
        >
          {{ busy ? '正在验证…' : '连接显示器' }}
        </button>

        <p class="text-xs text-center text-[#7A7A82]">
          登录凭据仅保存在当前浏览器本地，显示器端重置 Token 后立即失效。
        </p>
      </form>
    </div>
  </div>
</template>
