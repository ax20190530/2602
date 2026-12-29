<template>
    <div class="voice-player" :class="{ 'is-playing': playing, 'is-simulated': !hasAudio }">
        <button type="button" class="vp-toggle" :aria-label="playing ? '暂停语音' : '播放语音'"
            :title="hasAudio ? '播放 / 暂停语音' : '无音频源，按记录时长回放'" @click.stop="toggle">
            <el-icon>
                <VideoPause v-if="playing" />
                <VideoPlay v-else />
            </el-icon>
        </button>

        <div ref="trackRef" class="vp-track" role="slider" tabindex="0" aria-label="语音播放进度"
            :aria-valuemin="0" :aria-valuemax="100" :aria-valuenow="Math.round(progress * 100)"
            :aria-valuetext="`${elapsedClock} / ${totalClock}`"
            @click.stop="seekToEvent" @keydown.left.prevent="seekBy(-0.05)" @keydown.right.prevent="seekBy(0.05)">
            <i v-for="(bar, index) in BARS" :key="index" :class="{ 'is-done': index / BARS.length < progress }"
                :style="{ height: `${bar}px`, animationDelay: `${(index % 8) * 0.08}s` }"></i>
        </div>

        <span class="vp-time"><em>{{ elapsedClock }}</em> / {{ totalClock }}</span>
        <span v-if="size" class="vp-size">{{ size }}</span>

        <audio v-if="src" ref="audioEl" :src="recorded ? localUrl : src" :type="mime || undefined" preload="metadata" class="vp-audio"
            @loadedmetadata="onLoadedMetadata" @timeupdate="onTimeUpdate" @ended="onEnded" @error="onError"></audio>
    </div>
</template>

<script setup>
import { pcmToWavBlob } from './pcm'
import { fetchRecording, fetchAttachment } from '@/api/http'
import { nextTick, computed, onBeforeUnmount, ref, watch } from 'vue'
import { ElMessage } from 'element-plus'
import { VideoPause, VideoPlay } from '@element-plus/icons-vue'
import { useVolume } from '@/composables/useVolume.js'

const props = defineProps({
    recorded: Boolean,
    fileName: String,
    src: { type: String, default: '' },
    duration: { type: [String, Number], default: '' },
    size: { type: String, default: '' },
    mime: { type: String, default: '' },
})
const emit = defineEmits(['play'])

const { volume } = useVolume()

const localUrl = ref()
let loading = false
function clearRecording() {
    if (localUrl.value) URL.revokeObjectURL(localUrl.value)
    localUrl.value = undefined
}
watch(() => props.src, clearRecording)
const audioEl = ref(null)
const trackRef = ref(null)
const playing = ref(false)
const progress = ref(0)
const elapsed = ref(0)
const fallback = ref(false)
const runtimeDuration = ref(0) // 运行时从 audio loadedmetadata 拿到的时长（比 props 更准）

// 装饰波形：固定高度序列，避免每次渲染跳动
const BARS = [3, 6, 9, 5, 11, 7, 4, 8, 12, 6, 9, 5, 10, 7, 4, 9, 11, 6, 8, 4, 7, 10, 5, 8]

const hasAudio = computed(() => Boolean(props.src) && !fallback.value)

function parseSeconds(value) {
    if (typeof value === 'number') return value
    const text = String(value || '').trim()
    if (!text) return 0
    const parts = text.split(':').map(Number)
    if (parts.some(part => !Number.isFinite(part))) return 0
    return parts.reduce((total, part) => total * 60 + part, 0)
}

function clock(seconds) {
    const safe = Math.max(0, Math.round(seconds))
    return `${String(Math.floor(safe / 60)).padStart(2, '0')}:${String(safe % 60).padStart(2, '0')}`
}

// 时长优先用 audio 元素真实时长，回退到 props.duration，再不行走模拟
const totalSeconds = computed(() => {
    if (runtimeDuration.value > 0 && Number.isFinite(runtimeDuration.value)) return runtimeDuration.value
    return parseSeconds(props.duration)
})
const totalClock = computed(() => clock(totalSeconds.value))
const elapsedClock = computed(() => clock(elapsed.value))

// 同一时间只允许一条语音播放
let currentStopper = null

let simTimer = null
let simBase = 0
let simStartedAt = 0

function pauseSelf() {
    clearInterval(simTimer)
    simTimer = null
    playing.value = false
    const el = audioEl.value
    if (el && !el.paused) el.pause()
    if (currentStopper === pauseSelf) currentStopper = null
}

function claimPlayback() {
    if (currentStopper && currentStopper !== pauseSelf) currentStopper()
    currentStopper = pauseSelf
}

function startSim() {
    if (!totalSeconds.value) return
    clearInterval(simTimer)
    simBase = elapsed.value >= totalSeconds.value ? 0 : elapsed.value
    simStartedAt = performance.now()
    playing.value = true
    simTimer = setInterval(() => {
        const next = simBase + (performance.now() - simStartedAt) / 1000
        elapsed.value = Math.min(next, totalSeconds.value)
        progress.value = totalSeconds.value ? elapsed.value / totalSeconds.value : 0
        if (elapsed.value >= totalSeconds.value) {
            progress.value = 1
            pauseSelf()
        }
    }, 120)
}

async function startAudio() {
    const el = audioEl.value
    if (!el) {
        startSim()
        return
    }
    if (props.recorded && !localUrl.value) {
        if (loading) return
        loading = true
        const path = props.src
        try {
            const uploaded = path.startsWith('/messages/attachments/')
            let blob = uploaded ? await fetchAttachment(path) : await fetchRecording(path)
            if (uploaded && /\.pcm$/i.test(props.fileName)) blob = pcmToWavBlob(await blob.arrayBuffer())
            if (path !== props.src || el !== audioEl.value) return
            localUrl.value = URL.createObjectURL(blob)
            await nextTick()
        } catch {
            ElMessage.error('无法读取真实录音，请检查网络和权限')
            return
        } finally {
            loading = false
        }
    }
    el.volume = volume.value / 100
    // 确保 AudioContext 在 macOS 下处于 running 状态（按键音已经触发过一次）
    try {
        await el.play()
        playing.value = true
        if (!totalSeconds.value && Number.isFinite(el.duration) && el.duration > 0) {
            runtimeDuration.value = el.duration
            elapsed.value = el.currentTime
        }
    } catch (error) {
        if (error?.name === 'AbortError') return
        if (props.recorded) return ElMessage.error('对讲录音无法播放')
        // 区分"浏览器不支持此格式"和"音源加载失败"
        const codecHint = props.mime ? `（${props.mime}）` : ''
        ElMessage.warning(`音频无法播放${codecHint}，已按记录时长回放`)
        fallback.value = true
        startSim()
    }
}

function onLoadedMetadata() {
    const el = audioEl.value
    if (!runtimeDuration.value && Number.isFinite(el.duration) && el.duration > 0) {
        runtimeDuration.value = el.duration
    }
}

function toggle() {
    if (playing.value) {
        pauseSelf()
        return
    }
    claimPlayback()
    emit('play')
    if (props.recorded && !props.src) return ElMessage.error('缺少真实录音')
    if (hasAudio.value) startAudio()
    else if (totalSeconds.value) ElMessage.info('此记录缺少真实录音')
    else ElMessage.info('此记录缺少音频源与时长，无法回放')
}

function onTimeUpdate() {
    const el = audioEl.value
    if (!el) return
    elapsed.value = el.currentTime
    const total = Number.isFinite(el.duration) && el.duration > 0 ? el.duration : totalSeconds.value
    progress.value = total ? Math.min(1, el.currentTime / total) : 0
}

function onEnded() {
    progress.value = 1
    elapsed.value = Number.isFinite(audioEl.value?.duration) ? audioEl.value.duration : totalSeconds.value
    playing.value = false
    if (currentStopper === pauseSelf) currentStopper = null
}

function onError() {
    if (props.recorded) {
        pauseSelf()
        clearRecording()
        ElMessage.error('真实录音读取失败')
        return
    }
    fallback.value = true
}

function applyRatio(ratio) {
    const next = Math.min(1, Math.max(0, ratio))
    progress.value = next
    if (hasAudio.value && audioEl.value && Number.isFinite(audioEl.value.duration)) {
        audioEl.value.currentTime = next * audioEl.value.duration
        elapsed.value = audioEl.value.currentTime
        return
    }
    elapsed.value = next * totalSeconds.value
    if (playing.value && !props.recorded) {
        pauseSelf()
        startSim()
    }
}

function seekToEvent(event) {
    const rect = trackRef.value?.getBoundingClientRect()
    if (!rect?.width) return
    applyRatio((event.clientX - rect.left) / rect.width)
}

function seekBy(delta) {
    applyRatio(progress.value + delta)
}

watch(volume, (value) => {
    if (audioEl.value) audioEl.value.volume = value / 100
})

onBeforeUnmount(() => {
    clearRecording()
    pauseSelf()
})
</script>

<style scoped>
.voice-player {
    display: flex;
    width: 100%;
    min-width: 0;
    align-items: center;
    gap: 8px;
}

.vp-toggle {
    display: inline-flex;
    flex: none;
    width: 22px;
    height: 22px;
    align-items: center;
    justify-content: center;
    border: 1px solid var(--brand-color);
    border-radius: 50%;
    background: var(--brand-soft);
    color: var(--brand-color);
    cursor: pointer;
    transition: background 0.16s ease, color 0.16s ease, box-shadow 0.16s ease;
}

.vp-toggle .el-icon {
    font-size: 12px;
}

.vp-toggle:hover {
    background: var(--brand-color);
    color: var(--text-on-brand);
}

.voice-player.is-playing .vp-toggle {
    background: var(--brand-color);
    color: var(--text-on-brand);
    box-shadow: 0 0 0 3px var(--brand-glow);
}

.vp-track {
    display: inline-flex;
    flex: 1 1 auto;
    min-width: 56px;
    max-width: 118px;
    height: 18px;
    align-items: center;
    gap: 2px;
    cursor: pointer;
}

.vp-track i {
    width: 2px;
    border-radius: 1px;
    background: color-mix(in srgb, var(--text-muted) 45%, transparent);
    transition: background 0.16s ease;
}

.vp-track i.is-done {
    background: var(--brand-color);
}

.voice-player.is-playing .vp-track i.is-done {
    animation: vp-bar 0.9s ease-in-out infinite alternate;
}

.vp-track:focus-visible {
    border-radius: 2px;
    outline: 2px solid var(--brand-color);
    outline-offset: 2px;
}

@keyframes vp-bar {
    from {
        transform: scaleY(0.72);
    }

    to {
        transform: scaleY(1);
    }
}

.vp-time {
    flex: none;
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.02em;
    white-space: nowrap;
}

.vp-time em {
    color: var(--brand-color);
    font-style: normal;
}

.vp-size {
    flex: none;
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 10px;
    white-space: nowrap;
}

.vp-tag {
    flex: none;
    padding: 0 4px;
    border: 1px solid var(--border-color);
    border-radius: 3px;
    color: var(--text-muted);
    font-size: 9px;
    line-height: 14px;
}

.vp-audio {
    display: none;
}
</style>
