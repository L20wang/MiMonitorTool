<script setup lang="ts">
import { onMounted } from 'vue'
import LoginView from './components/LoginView.vue'
import ModelConfirmModal from './components/ModelConfirmModal.vue'
import QuickTab from './components/QuickTab.vue'
import PictureTab from './components/PictureTab.vue'
import GameTab from './components/GameTab.vue'
import LightTab from './components/LightTab.vue'
import SettingsTab from './components/SettingsTab.vue'
import RemoteTab from './components/RemoteTab.vue'
import {
  activeTab,
  applyWebUpdate,
  authPhase,
  closeRemote,
  deviceVersion,
  dismissWebUpdate,
  effectiveModelLabel,
  initStore,
  isDemoMode,
  isHdr,
  monitor,
  needsModelConfirm,
  online,
  openRemote,
  refreshState,
  remoteOpen,
  toast,
  webUpdateAvailable,
  type TabKey,
} from './stores/monitorStore.ts'

const tabs: ReadonlyArray<{ key: TabKey; label: string; icon: string }> = [
  { key: 'quick', label: '快捷', icon: 'M4 6h16M4 12h10M4 18h14' },
  { key: 'picture', label: '画面', icon: 'M12 3a9 9 0 1 0 9 9 9 9 0 0 0-9-9Zm0 3v12a6 6 0 0 1 0-12Z' },
  { key: 'game', label: '游戏', icon: 'M6 12h4m-2-2v4m7-3h.01M18 13h.01M7 6h10a5 5 0 0 1 4.9 6l-.7 3.5A3 3 0 0 1 18.26 18a2.5 2.5 0 0 1-2.08-1.11L15 15.2H9l-1.18 1.69A2.5 2.5 0 0 1 5.74 18a3 3 0 0 1-2.94-2.5L2.1 12A5 5 0 0 1 7 6Z' },
  { key: 'light', label: '灯效', icon: 'M12 2v2m0 16v2M4.93 4.93l1.41 1.41m11.32 11.32l1.41 1.41M2 12h2m16 0h2M8 12a4 4 0 1 0 8 0 4 4 0 0 0-8 0Z' },
  { key: 'settings', label: '设置', icon: 'M12 15a3 3 0 1 0 0-6 3 3 0 0 0 0 6Zm7.4-2.4a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V19a2 2 0 1 1-4 0v-.09a1.65 1.65 0 0 0-1-1.51 1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H5a2 2 0 1 1 0-4h.09a1.65 1.65 0 0 0 1.51-1 1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33h.08a1.65 1.65 0 0 0 1-1.51V5a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82v.08a1.65 1.65 0 0 0 1.51 1H19a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1Z' },
]

function selectTab(key: TabKey): void {
  if (remoteOpen.value) closeRemote()
  activeTab.value = key
}

onMounted(() => {
  void initStore()
})
</script>

<template>
  <LoginView v-if="authPhase !== 'ready'" />

  <div v-else class="min-h-screen bg-[#1C1C1E] text-[#F2F2F2] md:flex">
    <!-- Desktop / Tablet Left Sidebar -->
    <aside class="hidden md:flex md:w-56 md:flex-col md:fixed md:inset-y-0 bg-[#222225] border-r border-white/[0.08] p-4">
      <div class="flex items-center gap-3 mb-6">
        <span class="w-9 h-9 rounded-xl bg-[#2B2B2E] border border-white/[0.08] text-[#4CC2FF] flex items-center justify-center shrink-0">
          <svg class="w-5 h-5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <rect x="2.5" y="4" width="19" height="13" rx="2.5" />
            <path d="M8.5 20.5h7M12 17v3.5" />
          </svg>
        </span>
        <div class="min-w-0">
          <div class="font-semibold text-[15px] text-[#F2F2F2] truncate">GProControl</div>
          <div class="text-xs text-[#A8A8AE] truncate">{{ effectiveModelLabel }}</div>
        </div>
      </div>

      <nav class="space-y-1.5 flex-1">
        <button
          v-for="t in tabs"
          :key="t.key"
          type="button"
          :class="[
            'w-full flex items-center gap-3 px-3 py-2.5 rounded-xl text-[15px] font-medium transition cursor-pointer',
            !remoteOpen && activeTab === t.key
              ? 'bg-[#4CC2FF]/15 text-[#4CC2FF] border border-[#4CC2FF]/35'
              : 'text-[#A8A8AE] hover:text-[#F2F2F2] hover:bg-white/[0.05] border border-transparent',
          ]"
          @click="selectTab(t.key)"
        >
          <svg class="w-5 h-5 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <path :d="t.icon" />
          </svg>
          <span>{{ t.label }}</span>
        </button>

        <div class="pt-2 mt-2 border-t border-white/[0.08]">
          <button
            type="button"
            :class="[
              'w-full flex items-center gap-3 px-3 py-2.5 rounded-xl text-[15px] font-medium transition cursor-pointer',
              remoteOpen
                ? 'bg-[#4CC2FF]/15 text-[#4CC2FF] border border-[#4CC2FF]/35'
                : 'text-[#A8A8AE] hover:text-[#F2F2F2] hover:bg-white/[0.05] border border-transparent',
            ]"
            @click="openRemote"
          >
            <svg class="w-5 h-5 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <rect x="7" y="2.5" width="10" height="19" rx="3" />
              <circle cx="12" cy="9" r="2.2" />
              <path d="M10 15h.01M14 15h.01M10 18h4" />
            </svg>
            <span>虚拟遥控器</span>
          </button>
        </div>
      </nav>

      <div class="pt-4 border-t border-white/[0.08] text-xs text-[#7A7A82] space-y-1">
        <div class="flex items-center gap-1.5">
          <span :class="['w-2 h-2 rounded-full', online ? 'bg-[#6CCB5F]' : 'bg-[#FF99A4]']" />
          <span class="text-[#A8A8AE]">{{ online ? '已连接显示器' : '离线 / 重连中' }}</span>
        </div>
        <div v-if="deviceVersion">伴侣端 v{{ deviceVersion }}</div>
        <div v-if="isDemoMode" class="text-amber-300">演示数据模式 (?mock=1)</div>
      </div>
    </aside>

    <!-- Main Content -->
    <div class="flex-1 md:pl-56 flex flex-col min-h-screen">
      <!-- Standalone Remote Sub-page Header -->
      <header
        v-if="remoteOpen"
        class="sticky top-0 z-20 safe-pt bg-[#1C1C1E]/90 backdrop-blur border-b border-white/[0.08]"
      >
        <div class="max-w-5xl mx-auto px-4 h-15 flex items-center justify-between gap-2">
          <button
            type="button"
            class="h-9 px-3 -ml-1 rounded-lg bg-[#2B2B2E] border border-white/[0.08] hover:bg-[#353539] text-sm font-medium text-[#F2F2F2] flex items-center gap-1.5 cursor-pointer transition"
            @click="closeRemote"
          >
            <svg class="w-4 h-4 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
              <path d="M15 18l-6-6 6-6" />
            </svg>
            <span>返回</span>
          </button>

          <div class="text-center min-w-0">
            <h1 class="text-base font-semibold text-[#F2F2F2] truncate">虚拟遥控器</h1>
            <div class="flex items-center justify-center gap-1.5 text-xs text-[#A8A8AE]">
              <span :class="['w-1.5 h-1.5 rounded-full', online ? 'bg-[#6CCB5F]' : 'bg-[#FF99A4]']" />
              <span class="truncate">{{ effectiveModelLabel }}</span>
            </div>
          </div>

          <span
            :class="[
              'text-xs font-semibold px-2.5 py-0.5 rounded-full border shrink-0',
              isHdr
                ? 'bg-amber-500/15 border-amber-400/40 text-amber-300'
                : 'bg-[#2B2B2E] border-white/[0.08] text-[#A8A8AE]',
            ]"
          >
            {{ isHdr ? 'HDR' : 'SDR' }}
          </span>
        </div>
      </header>

      <!-- Main App Header -->
      <header
        v-else
        class="sticky top-0 z-20 safe-pt bg-[#1C1C1E]/90 backdrop-blur border-b border-white/[0.08]"
      >
        <div class="max-w-5xl mx-auto px-4 h-15 flex items-center justify-between gap-2">
          <div class="flex items-center gap-2.5 min-w-0">
            <span class="w-8 h-8 rounded-lg bg-[#2B2B2E] border border-white/[0.08] text-[#4CC2FF] flex items-center justify-center md:hidden shrink-0">
              <svg class="w-4.5 h-4.5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="2.5" y="4" width="19" height="13" rx="2.5" />
                <path d="M8.5 20.5h7M12 17v3.5" />
              </svg>
            </span>
            <div class="min-w-0">
              <h1 class="text-[15px] font-semibold text-[#F2F2F2] truncate">
                {{ effectiveModelLabel }}
              </h1>
              <div class="flex items-center gap-1.5 text-xs text-[#A8A8AE]">
                <span :class="['w-1.5 h-1.5 rounded-full', online ? 'bg-[#6CCB5F]' : 'bg-[#FF99A4]']" />
                <span>{{ online ? '在线' : '离线' }}</span>
                <span v-if="monitor.osMajor > 0">· OS{{ monitor.osMajor }}</span>
                <span v-if="isDemoMode" class="text-amber-300">· 演示</span>
              </div>
            </div>
          </div>

          <div class="flex items-center gap-2 shrink-0">
            <span
              :class="[
                'text-xs font-semibold px-2.5 py-0.5 rounded-full border',
                isHdr
                  ? 'bg-amber-500/15 border-amber-400/40 text-amber-300'
                  : 'bg-[#2B2B2E] border-white/[0.08] text-[#A8A8AE]',
              ]"
            >
              {{ isHdr ? 'HDR' : 'SDR' }}
            </span>
            <button
              type="button"
              class="h-9 px-3 rounded-lg bg-[#2B2B2E] border border-white/[0.08] text-[13px] font-medium text-[#F2F2F2] hover:bg-[#353539] cursor-pointer transition"
              @click="refreshState(true)"
            >
              刷新
            </button>
          </div>
        </div>

        <div
          v-if="webUpdateAvailable"
          role="status"
          class="border-t border-[#4CC2FF]/30 bg-[#4CC2FF]/12"
        >
          <div class="max-w-5xl mx-auto px-4 py-2.5 flex items-center justify-between gap-2 text-[13px]">
            <span class="text-[#F2F2F2]">检测到新版控制台，刷新后生效</span>
            <div class="flex items-center gap-1.5 shrink-0">
              <button
                type="button"
                class="h-8 px-3 rounded-lg bg-[#4CC2FF] hover:bg-[#66CCFF] text-[#0B1924] font-semibold cursor-pointer transition"
                @click="applyWebUpdate"
              >
                立即更新
              </button>
              <button
                type="button"
                class="h-8 px-2.5 rounded-lg bg-white/10 hover:bg-white/15 text-[#F2F2F2] cursor-pointer transition"
                @click="dismissWebUpdate"
              >
                稍后
              </button>
            </div>
          </div>
        </div>
      </header>

      <main :class="['flex-1 w-full max-w-5xl mx-auto px-4 pt-4', remoteOpen ? 'pb-8' : 'pb-24 md:pb-8']">
        <RemoteTab v-if="remoteOpen" />
        <QuickTab v-else-if="activeTab === 'quick'" />
        <PictureTab v-else-if="activeTab === 'picture'" />
        <GameTab v-else-if="activeTab === 'game'" />
        <LightTab v-else-if="activeTab === 'light'" />
        <SettingsTab v-else />
      </main>
    </div>

    <!-- Mobile Bottom Navigation (5 tabs, hidden in Remote sub-page) -->
    <nav
      v-if="!remoteOpen"
      class="md:hidden fixed bottom-0 inset-x-0 z-30 safe-pb bg-[#222225]/95 backdrop-blur border-t border-white/[0.08]"
    >
      <div class="grid grid-cols-5 h-15">
        <button
          v-for="t in tabs"
          :key="t.key"
          type="button"
          :class="[
            'flex flex-col items-center justify-center gap-0.5 text-xs transition cursor-pointer',
            activeTab === t.key ? 'text-[#4CC2FF] font-semibold' : 'text-[#A8A8AE]',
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

    <!-- First-Connect Model Confirmation Modal -->
    <ModelConfirmModal v-if="needsModelConfirm" />

    <!-- Toast Notification -->
    <div
      v-if="toast.visible"
      role="status"
      :class="[
        'fixed left-1/2 -translate-x-1/2 z-40 max-w-[90vw] px-4 py-2.5 rounded-xl text-[13px] font-medium shadow-2xl border backdrop-blur',
        remoteOpen ? 'bottom-6' : 'bottom-20 md:bottom-6',
        toast.kind === 'error'
          ? 'bg-[#3A2226]/95 border-[#FF99A4]/50 text-[#FFD6DB]'
          : toast.kind === 'warning'
            ? 'bg-[#3A301F]/95 border-amber-400/50 text-amber-100'
            : toast.kind === 'success'
              ? 'bg-[#1F3524]/95 border-[#6CCB5F]/50 text-[#D8F5D4]'
              : 'bg-[#2B2B2E]/95 border-white/15 text-[#F2F2F2]',
      ]"
    >
      {{ toast.message }}
    </div>
  </div>
</template>
