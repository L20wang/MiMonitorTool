<script setup lang="ts">
import { ref } from 'vue'
import { authError, authPhase, busy, deviceName, loginWithToken } from '../stores/monitorStore.ts'

const tokenInput = ref('')

async function onSubmit(): Promise<void> {
  await loginWithToken(tokenInput.value)
}
</script>

<template>
  <div class="min-h-screen flex items-center justify-center p-5 bg-[#0d1117]">
    <div class="w-full max-w-sm rounded-2xl bg-[#161b26] border border-[#232d3f] p-6 shadow-2xl">
      <div class="flex items-center gap-3 mb-5">
        <img src="/icon.svg" alt="GProControl" class="w-11 h-11 rounded-xl shrink-0" />
        <div class="min-w-0">
          <h1 class="text-lg font-semibold text-white truncate">GProControl</h1>
          <p class="text-xs text-slate-400 truncate">
            {{ deviceName || 'Redmi G Pro 显示器控制台' }}
          </p>
        </div>
      </div>

      <div v-if="authPhase === 'pairing'" class="py-8 text-center">
        <div class="mx-auto mb-3 w-8 h-8 rounded-full border-2 border-blue-400 border-t-transparent animate-spin" />
        <p class="text-sm text-slate-200">正在通过扫码配对码安全连接…</p>
      </div>

      <div v-else-if="authPhase === 'checking'" class="py-8 text-center">
        <div class="mx-auto mb-3 w-7 h-7 rounded-full border-2 border-slate-500 border-t-blue-400 animate-spin" />
        <p class="text-sm text-slate-400">正在检查连接状态…</p>
      </div>

      <form v-else class="space-y-4" @submit.prevent="onSubmit">
        <p class="text-xs leading-relaxed text-slate-400">
          使用手机相机扫描显示器 <span class="text-slate-200 font-medium">GProControl 伴侣服务</span> 上的二维码可免输直接进入；或手动输入屏幕上显示的 10 位配对 Token。
        </p>

        <div>
          <label class="block text-xs font-medium text-slate-300 mb-1.5" for="token-input">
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
            class="w-full h-11 px-3.5 rounded-xl bg-[#0d1117] border border-[#2d394f] text-white font-mono tracking-widest uppercase text-center text-base focus:outline-none focus:border-blue-400"
          />
        </div>

        <p
          v-if="authError"
          role="alert"
          class="text-xs text-rose-300 bg-rose-500/10 border border-rose-500/30 rounded-xl px-3 py-2.5 leading-relaxed"
        >
          {{ authError }}
        </p>

        <button
          type="submit"
          :disabled="busy || !tokenInput.trim()"
          class="w-full h-11 rounded-xl bg-blue-500 hover:bg-blue-400 disabled:opacity-50 text-white font-medium text-sm transition cursor-pointer"
        >
          {{ busy ? '正在验证…' : '连接显示器' }}
        </button>

        <p class="text-[11px] text-center text-slate-500">
          登录凭据仅保存在当前浏览器本地，显示器端重置 Token 后立即失效。
        </p>
      </form>
    </div>
  </div>
</template>
