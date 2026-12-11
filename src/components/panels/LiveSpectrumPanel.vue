<template>
  <section class="live-spectrum" data-fullscreen-panel>
    <header class="panel-header">
      <h2>实时频谱图</h2>
      <PanelFullscreen />
    </header>
    <small v-if="error" role="status">{{ error }}</small>
    <div class="chart">
      <SpectrumWebSocket :url="socketUrl" :fps="4" :initial-water-visible="false" height="100%"
        @error="error = $event.message" />
    </div>
  </section>
</template>

<script setup>
import { ref } from 'vue'
import PanelFullscreen from './PanelFullscreen.vue'
import SpectrumWebSocket from '../spectrum/SpectrumWebSocket.vue'
import { buildSpectrumSocketUrl } from '@/api/config'

const error = ref('')
const socketUrl = buildSpectrumSocketUrl()
</script>

<style scoped>
.live-spectrum { display: flex; flex: 1; flex-direction: column; min-height: 0; background: var(--panel-bg); color: var(--text-main); }
header h2 { margin: 0; font-size: 15px; }
header h2 small { margin-left: 6px; font-size: 12px; font-weight: 400; color: var(--text-muted); }
.live-spectrum :deep(.spectrum-heading), .live-spectrum:not(:fullscreen) :deep(.interaction-hint) { display: none; }
.live-spectrum :deep(.spectrum-toolbar) { display: flex; flex-wrap: wrap; align-items: center; gap: 4px 10px; }
.live-spectrum :deep(.curves) { gap: 5px; }
.live-spectrum :deep(.actions button) { padding: 5px 8px; }
.chart { flex: 1; min-height: 0; }
@media (max-width: 900px) { .live-spectrum { flex: none; height: 420px; } }
.live-spectrum:fullscreen { width: 100%; height: 100%; }
</style>
