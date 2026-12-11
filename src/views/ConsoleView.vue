<template>
  <div class="jtrs-app">
    <!-- 顶栏触发弹窗 -->
    <TopNav @open-system="sysManageVisible = true" @open-ops="opsVisible = true" @open-stats="statsVisible = true"
        @open-api-check="apiCheckVisible = true" />

    <main class="main-content">
      <!-- 左侧固定区域：网络拓扑 + 实时频谱 -->
      <section ref="leftSectionRef" class="left-section" :style="leftSectionStyle">
        <NetworkMap />
        <LiveSpectrumPanel />
      </section>

      <!-- 拖拽分隔条 -->
      <div class="layout-resizer" :class="{ active: isResizing }" role="separator" aria-orientation="vertical"
          aria-label="拖拽调整左右区域宽度" title="拖拽调整宽度，双击恢复 40%"
          @pointerdown.prevent="startResize" @dblclick="resetLeftWidth">
          <span></span>
      </div>

      <!-- 右侧：电台通讯 -->
      <section class="chat-section">
        <RadioCommPanel />
      </section>
    </main>

    <!-- 弹窗与抽屉 -->
    <SystemManageModal v-model="sysManageVisible" />
    <StatDialog v-model="statsVisible" />
    <!-- 运维抽屉组件：必须监听 open-rxtx 事件，打开收发测试弹窗 -->
    <OpsDrawer v-model="opsVisible" @open-rxtx="rxtxVisible = true" @sweep="triggerSweep" />
    <RXTXTestModal v-model="rxtxVisible" />
    <ApiCheckDialog v-model="apiCheckVisible" />

  </div>
</template>

<script setup>
import { computed, onBeforeUnmount, ref } from 'vue'
import { ElMessage } from 'element-plus'

// 引入所有组件
import TopNav from '@/components/layout/TopNav.vue'
import NetworkMap from '@/components/panels/NetworkMap.vue'
import LiveSpectrumPanel from '@/components/panels/LiveSpectrumPanel.vue'
import RadioCommPanel from '@/components/panels/radio-comm/RadioCommPanel.vue'
import SystemManageModal from '@/components/dialogs/SystemManageModal.vue'
import StatDialog from '@/components/dialogs/StatDialog.vue'
import OpsDrawer from '@/components/dialogs/OpsDrawer.vue'
import RXTXTestModal from '@/components/dialogs/RXTXTestModal.vue'
import ApiCheckDialog from '@/components/dialogs/ApiCheckDialog.vue'
import { socket } from '@/utils/socket'
import { useConfigStore } from '@/store/config.js'

const configStore = useConfigStore()
configStore.getSysJsonConfig()
// 初始化工作配置与网络配置（接口失败仅记录日志，界面保持默认空值）
configStore.loadWorkConfig().catch(err => console.warn('[console] 工作配置加载失败', err))
configStore.loadNetworkConfig().catch(err => console.warn('[console] 网络配置加载失败', err))

// 弹窗状态控制
const sysManageVisible = ref(false)
const statsVisible = ref(false)
const opsVisible = ref(false)
const rxtxVisible = ref(false)
const apiCheckVisible = ref(false)


// ================= 左右区域拖拽缩放 =================
const MIN_LEFT_WIDTH = 300
const MIN_CHAT_WIDTH = 420

const leftSectionRef = ref(null)
const isResizing = ref(false)
const leftWidth = ref(null) // 拖拽后使用像素宽度，初始为 40%

const leftSectionStyle = computed(() => (
  leftWidth.value
    ? { flex: `0 0 ${leftWidth.value}px`, width: `${leftWidth.value}px` }
    : {}
))

let dragStartX = 0
let dragStartWidth = 0

function handleResizeMove(event) {
  const container = document.querySelector('.main-content')
  if (!container) return
  const available = container.clientWidth - 10
  const nextWidth = dragStartWidth + event.clientX - dragStartX
  const maxWidth = Math.max(MIN_LEFT_WIDTH, available - MIN_CHAT_WIDTH)
  leftWidth.value = Math.round(Math.min(Math.max(nextWidth, MIN_LEFT_WIDTH), maxWidth))
}

function stopResize() {
  isResizing.value = false
  window.removeEventListener('pointermove', handleResizeMove)
  window.removeEventListener('pointerup', stopResize)
  document.body.style.cursor = ''
  document.body.style.userSelect = ''
}

function startResize(event) {
  if (window.innerWidth <= 900 || !leftSectionRef.value) return
  isResizing.value = true
  dragStartX = event.clientX
  dragStartWidth = leftSectionRef.value.getBoundingClientRect().width
  window.addEventListener('pointermove', handleResizeMove)
  window.addEventListener('pointerup', stopResize)
  document.body.style.cursor = 'col-resize'
  document.body.style.userSelect = 'none'
}

// 双击恢复 40% 默认比例
function resetLeftWidth() {
  leftWidth.value = null
}

onBeforeUnmount(stopResize)

const triggerSweep = () => {
  socket.send({
    type: 'channelSweep',
    payload: { channel: 1, action: 'start' }
  })
  ElMessage.success('扫频指令已下发')
}
</script>

<style>
/* 外壳布局 */
.jtrs-app {
  display: flex;
  flex-direction: column;
  height: 100vh;
  background-color: var(--bg-main);
  background-image:
    linear-gradient(var(--bg-grid) 1px, transparent 1px),
    linear-gradient(90deg, var(--bg-grid) 1px, transparent 1px);
  background-size: 32px 32px;
  color: var(--text-main);
  overflow: hidden;
}

.main-content {
  flex: 1;
  display: flex;
  padding: 0 10px 10px 10px;
  gap: 10px;
  overflow: hidden;
}

/* 左侧固定列：默认占 40%，拖拽后使用像素宽度 */
.left-section {
  gap: 10px;
  flex: 0 0 40%;
  width: 40%;
  min-width: 300px;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.chat-section {
  display: flex;
  flex: 1;
  min-width: 0;
  overflow: hidden;
}

/* 左右拖拽分隔条 */
.layout-resizer {
  position: relative;
  z-index: 6;
  display: flex;
  flex: 0 0 8px;
  margin: 0 -4px;
  align-items: center;
  justify-content: center;
  cursor: col-resize;
  touch-action: none;
}

.layout-resizer span {
  width: 2px;
  height: 42px;
  border-radius: 2px;
  background: transparent;
  transition: background 0.16s ease, height 0.16s ease;
}

.layout-resizer:hover span,
.layout-resizer.active span {
  height: 64px;
  background: var(--brand-color);
}

@media (max-width: 900px) {
  .main-content {
    flex-direction: column;
    overflow-y: auto;
  }

  .left-section {
    flex: none;
    width: 100%;
    min-width: 0;
  }

  .chat-section {
    min-height: 480px;
  }

  .layout-resizer {
    display: none;
  }
}

.left-section > .network-panel {
  height: min(310px, 40vh);
  min-height: 0;
}
</style>
