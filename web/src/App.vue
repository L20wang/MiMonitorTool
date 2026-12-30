<script setup lang="ts">
import { onMounted } from 'vue'
import LoginView from './components/LoginView.vue'
import QuickTab from './components/QuickTab.vue'
import RemoteTab from './components/RemoteTab.vue'
import PictureGameTab from './components/PictureGameTab.vue'
import LightPresetTab from './components/LightPresetTab.vue'
import {
  activeTab,
  applyWebUpdate,
  authPhase,
  deviceVersion,
  dismissWebUpdate,
  effectiveModelLabel,
  initStore,
  isDemoMode,
  isHdr,
  monitor,
  online,
  refreshState,
  toast,
  webUpdateAvailable,
  type TabKey,
} from './stores/monitorStore.ts'

const tabs: ReadonlyArray<{ key: TabKey; label: string; icon: string }> = [
  { key: 'quick', label: '快捷', icon: 'M4 6h16M4 12h10M4 18h14' },
  { key: 'remote', label: '遥控', icon: 'M12 3v4m0 10v4m-9-9h4m10 0h4m-9 0h.01' },
  { key: 'picture', label: '画质', icon: 'M12 3a9 9 0 1 0 9 9 9 9 0 0 0-9-9Zm0 3v12a6 6 0 0 1 0-12Z' },
  { key: 'light', label: '灯效/预设', icon: 'M12 2v2m0 16v2M4.93 4.93l1.41 1.41m11.32 11.32l1.41 1.41M2 12h2m16 0h2M8 12a4 4 0 1 0 8 0 4 4 0 0 0-8 0Z' },
]

onMounted(() => {
  void initStore()
})
</script>

<template>
  <LoginView v-if="authPhase !== 'ready'" />

  <div v-else class="min-h-screen bg-[#0d1117] text-slate-100 md:flex">
    <!-- Desktop / Tablet Left Sidebar -->
    <aside class="hidden md:flex md:w-56 md:flex-col md:fixed md:inset-y-0 bg-[#111622] border-r border-[#1f293b] p-4">
      <div class="flex items-center gap-3 mb-6">
        <img src="/icon.svg" alt="GProControl" class="w-9 h-9 rounded-xl" />
        <div class="min-w-0">
          <div class="font-semibold text-sm text-white truncate">GProControl</div>
          <div class="text-[11px] text-slate-400 truncate">{{ effectiveModelLabel }}</div>
        </div>
      </div>

      <nav class="space-y-1.5 flex-1">
        <button
          v-for="t in tabs"
          :key="t.key"
          type="button"
          :class="[
            'w-full flex items-center gap-3 px-3 py-2.5 rounded-xl text-sm font-medium transition cursor-pointer',
            activeTab === t.key
              ? 'bg-blue-500/15 text-blue-300 border border-blue-500/30'
              : 'text-slate-400 hover:text-slate-200 hover:bg-white/5 border border-transparent',
          ]"
          @click="activeTab = t.key"
        >
          <svg class="w-5 h-5 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <path :d="t.icon" />
          </svg>
          <span>{{ t.label }}</span>
        </button>
      </nav>

      <div class="pt-4 border-t border-[#1f293b] text-[11px] text-slate-500 space-y-1">
        <div class="flex items-center gap-1.5">
          <span :class="['w-2 h-2 rounded-full', online ? 'bg-emerald-400' : 'bg-rose-400']" />
          <span class="text-slate-300">{{ online ? '已连接显示器' : '离线 / 重连中' }}</span>
        </div>
        <div v-if="deviceVersion">伴侣端 v{{ deviceVersion }}</div>
        <div v-if="isDemoMode" class="text-amber-300">演示数据模式 (?mock=1)</div>
      </div>
    </aside>

    <!-- Main Content -->
    <div class="flex-1 md:pl-56 flex flex-col min-h-screen">
      <header class="sticky top-0 z-20 safe-pt bg-[#0d1117]/85 backdrop-blur border-b border-[#1f293b]">
        <div class="max-w-5xl mx-auto px-4 h-14 flex items-center justify-between gap-2">
          <div class="flex items-center gap-2.5 min-w-0">
            <img src="/icon.svg" alt="" class="w-7 h-7 rounded-lg md:hidden shrink-0" />
            <div class="min-w-0">
              <h1 class="text-sm font-semibold text-white truncate">
                {{ effectiveModelLabel }}
              </h1>
              <div class="flex items-center gap-1.5 text-[11px] text-slate-400">
                <span :class="['w-1.5 h-1.5 rounded-full', online ? 'bg-emerald-400' : 'bg-rose-400']" />
                <span>{{ online ? '在线' : '离线' }}</span>
                <span v-if="monitor.osMajor > 0">· OS{{ monitor.osMajor }}</span>
                <span v-if="isDemoMode" class="text-amber-300">· 演示</span>
              </div>
            </div>
          </div>

          <div class="flex items-center gap-2 shrink-0">
            <span
              :class="[
                'text-[11px] font-semibold px-2 py-0.5 rounded-full border',
                isHdr
                  ? 'bg-amber-500/15 border-amber-400/40 text-amber-300'
                  : 'bg-slate-800 border-slate-700 text-slate-300',
              ]"
            >
              {{ isHdr ? 'HDR' : 'SDR' }}
            </span>
            <button
              type="button"
              class="h-8 px-2.5 rounded-lg bg-[#161b26] border border-[#232d3f] text-xs text-slate-200 hover:border-slate-500 cursor-pointer"
              @click="refreshState(true)"
            >
              刷新
            </button>
          </div>
        </div>

        <div
          v-if="webUpdateAvailable"
          role="status"
          class="border-t border-blue-500/30 bg-blue-500/15"
        >
          <div class="max-w-5xl mx-auto px-4 py-2 flex items-center justify-between gap-2 text-xs">
            <span class="text-blue-100">检测到新版控制台，刷新后生效</span>
            <div class="flex items-center gap-1.5 shrink-0">
              <button
                type="button"
                class="h-7 px-2.5 rounded-lg bg-blue-500 hover:bg-blue-400 text-white font-medium cursor-pointer"
                @click="applyWebUpdate"
              >
                立即更新
              </button>
              <button
                type="button"
                class="h-7 px-2 rounded-lg bg-white/10 hover:bg-white/15 text-slate-200 cursor-pointer"
                @click="dismissWebUpdate"
              >
                稍后
              </button>
            </div>
          </div>
        </div>
      </header>

      <main class="flex-1 w-full max-w-5xl mx-auto px-4 pt-4 pb-24 md:pb-8">
        <QuickTab v-if="activeTab === 'quick'" />
        <RemoteTab v-else-if="activeTab === 'remote'" />
        <PictureGameTab v-else-if="activeTab === 'picture'" />
        <LightPresetTab v-else />
      </main>
    </div>

    <!-- Mobile Bottom Navigation -->
    <nav class="md:hidden fixed bottom-0 inset-x-0 z-30 safe-pb bg-[#111622]/95 backdrop-blur border-t border-[#1f293b]">
      <div class="grid grid-cols-4 h-14">
        <button
          v-for="t in tabs"
          :key="t.key"
          type="button"
          :class="[
            'flex flex-col items-center justify-center gap-0.5 text-[11px] transition cursor-pointer',
            activeTab === t.key ? 'text-blue-400 font-medium' : 'text-slate-400',
          ]"
          @click="activeTab = t.key"
        >
          <svg class="w-5 h-5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <path :d="t.icon" />
          </svg>
          <span>{{ t.label }}</span>
        </button>
      </div>
    </nav>

    <!-- Toast Notification -->
    <div
      v-if="toast.visible"
      role="status"
      :class="[
        'fixed left-1/2 -translate-x-1/2 bottom-20 md:bottom-6 z-40 max-w-[90vw] px-4 py-2.5 rounded-xl text-xs font-medium shadow-2xl border backdrop-blur',
        toast.kind === 'error'
          ? 'bg-rose-950/90 border-rose-500/50 text-rose-100'
          : toast.kind === 'warning'
            ? 'bg-amber-950/90 border-amber-500/50 text-amber-100'
            : toast.kind === 'success'
              ? 'bg-emerald-950/90 border-emerald-500/50 text-emerald-100'
              : 'bg-slate-900/90 border-slate-600/50 text-slate-100',
      ]"
    >
      {{ toast.message }}
    </div>
  </div>
</template>
