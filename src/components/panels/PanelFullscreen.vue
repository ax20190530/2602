<template>
  <button ref="button" type="button" class="panel-fullscreen" :aria-label="label" :title="label" @click="toggle">
    <Minimize v-if="expanded" :size="16" /><Maximize v-else :size="16" />
  </button>
</template>
<script setup>
import { computed, onMounted, onBeforeUnmount, ref } from 'vue'
import { Maximize, Minimize } from 'lucide-vue-next'
const button = ref(null), expanded = ref(false), faux = ref(false)
const label = computed(() => expanded.value ? '退出全屏' : '全屏')
let lastPanel = null
const panel = () => button.value?.closest('[data-fullscreen-panel]') || null
function applyFaux(el, on) {
  if (el) el.classList.toggle('is-faux-fullscreen', on)
  document.body.classList.toggle('has-faux-fullscreen', on)
}
function setFaux(on) {
  faux.value = on
  expanded.value = on
  applyFaux(lastPanel, on)
}
const update = () => {
  if (faux.value) return
  expanded.value = document.fullscreenElement === panel()
}
async function toggle() {
  const el = lastPanel = panel()
  if (!el) return
  if (faux.value) { setFaux(false); return }
  if (document.fullscreenElement === el) {
    try { await document.exitFullscreen() } catch {}
    return
  }
  try {
    await el.requestFullscreen()
  } catch {
    // 内嵌浏览器或 iframe 禁用原生全屏时，退化为页面内全屏
    setFaux(true)
  }
}
function onKeydown(e) {
  if (e.key === 'Escape' && faux.value) setFaux(false)
}
onMounted(() => {
  document.addEventListener('fullscreenchange', update)
  document.addEventListener('keydown', onKeydown)
})
onBeforeUnmount(() => {
  document.removeEventListener('fullscreenchange', update)
  document.removeEventListener('keydown', onKeydown)
  if (faux.value) {
    if (lastPanel) lastPanel.classList.remove('is-faux-fullscreen')
    document.body.classList.remove('has-faux-fullscreen')
  }
})
</script>
<style scoped>
.panel-fullscreen { display: inline-grid; place-items: center; background: transparent; color: inherit; border: 0; padding: 5px; cursor: pointer; }
</style>
<style>
[data-fullscreen-panel].is-faux-fullscreen {
  position: fixed !important;
  inset: 0 !important;
  width: 100vw !important;
  height: 100vh !important;
  margin: 0 !important;
  border-radius: 0 !important;
  z-index: 4000 !important;
}
body.has-faux-fullscreen { overflow: hidden; }
</style>
