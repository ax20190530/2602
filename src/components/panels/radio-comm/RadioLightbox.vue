<template>
    <teleport to="body">
        <div class="media-lightbox" @click.self="close">
            <button type="button" class="lb-close" aria-label="关闭" @click="close">×</button>

            <div class="lb-frame" @click.stop>
                <!-- 图片：原图等比展示 -->
                <template v-if="message.type === 'image'">
                    <img v-if="message.src" class="lb-image" :src="message.src" :alt="message.caption || '图片消息'" />
                    <div v-else class="lb-placeholder">该图片为历史占位消息，无真实图片资源</div>
                </template>

                <!-- 视频：原生控件 + 自动播放 -->
                <template v-else-if="message.type === 'video'">
                    <video v-if="message.src" ref="videoEl" class="lb-video" :src="message.src" controls autoplay
                        playsinline></video>
                    <div v-else class="lb-placeholder">该视频为历史占位消息，无真实视频资源</div>
                </template>

                <!-- 语音：自定义回放 -->
                <div v-else class="lb-audio">
                    <header class="lb-audio-head">
                        <span class="lb-audio-title">语音回放</span>
                        <span class="lb-audio-from">{{ fromLabel }} · {{ message.time }}</span>
                    </header>

                    <div class="lb-audio-player">
                        <button type="button" class="lb-play" :aria-label="playing ? '暂停' : '播放'" @click="toggle">
                            <el-icon>
                                <VideoPause v-if="playing" />
                                <VideoPlay v-else />
                            </el-icon>
                        </button>
                        <div ref="waveEl" class="lb-wave" @click="seekByClick">
                            <i v-for="(height, index) in WAVE" :key="index" :class="{ passed: index < passedCount }"
                                :style="{ height: `${height}px` }"></i>
                        </div>
                    </div>

                    <div class="lb-audio-foot">
                        <span class="lb-time">{{ currentLabel }} / {{ totalLabel }}</span>
                        <span class="lb-audio-meta">8 kHz / 16 bit · 单声道 · PCM</span>
                    </div>

                    <p v-if="!message.src" class="lb-audio-note">
                        该语音为历史消息，无原始音频源，按记录时长回放。
                    </p>

                    <audio v-if="message.src" ref="audioEl" :src="message.src" @timeupdate="syncTime"
                        @loadedmetadata="syncTime" @ended="handleEnded"></audio>
                </div>

                <footer v-if="message.type !== 'audio'" class="lb-caption">
                    <span>{{ caption }}</span>
                    <small>{{ metaText }}</small>
                </footer>
            </div>
        </div>
    </teleport>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import { VideoPause, VideoPlay } from '@element-plus/icons-vue'

const props = defineProps({
    message: { type: Object, required: true },
})
const emit = defineEmits(['close'])

const WAVE = [8, 14, 20, 11, 17, 9, 22, 13, 7, 18, 12, 24, 15, 9, 19, 11, 16, 8, 21, 13, 10, 17]

const videoEl = ref(null)
const audioEl = ref(null)
const waveEl = ref(null)

const playing = ref(false)
const current = ref(0)
const realTotal = ref(0)
let simTimer = null

const parseDuration = (label) => {
    const parts = String(label || '').split(':').map(Number)
    if (parts.some(Number.isNaN)) return 0
    return parts.length === 2 ? parts[0] * 60 + parts[1] : (parts[0] || 0)
}

const totalSeconds = computed(() => parseDuration(props.message.duration) || realTotal.value || 0)
const passedCount = computed(() => {
    if (!totalSeconds.value) return 0
    return Math.min(WAVE.length, Math.round((current.value / totalSeconds.value) * WAVE.length))
})

const formatTime = (seconds) => {
    const value = Math.max(0, Math.floor(seconds || 0))
    return `${String(Math.floor(value / 60)).padStart(2, '0')}:${String(value % 60).padStart(2, '0')}`
}

const currentLabel = computed(() => formatTime(current.value))
const totalLabel = computed(() => {
    const declared = parseDuration(props.message.duration)
    return declared ? props.message.duration : formatTime(totalSeconds.value)
})

const fromLabel = computed(() => (props.message.from === 'self' ? '我' : props.message.name || '对端电台'))

const caption = computed(() => props.message.caption || (props.message.type === 'image' ? '图片消息' : '视频消息'))
const metaText = computed(() => {
    if (props.message.type === 'video') {
        return `VID · ${props.message.duration || '00:00'} · ${props.message.size || '未知体积'}`
    }
    return props.message.size || '未知体积'
})

function stopSim() {
    if (simTimer) {
        clearInterval(simTimer)
        simTimer = null
    }
}

function startSim() {
    if (!totalSeconds.value) return
    playing.value = true
    stopSim()
    simTimer = setInterval(() => {
        current.value += 0.2
        if (current.value >= totalSeconds.value) {
            current.value = totalSeconds.value
            playing.value = false
            stopSim()
        }
    }, 200)
}

function toggle() {
    if (props.message.src) {
        const audio = audioEl.value
        if (!audio) return
        if (audio.paused) {
            const result = audio.play()
            if (result?.catch) result.catch(() => { playing.value = false })
            playing.value = true
        } else {
            audio.pause()
            playing.value = false
        }
        return
    }
    if (playing.value) {
        playing.value = false
        stopSim()
        return
    }
    if (current.value >= totalSeconds.value) current.value = 0
    startSim()
}

function syncTime() {
    const audio = audioEl.value
    if (!audio) return
    current.value = audio.currentTime || 0
    if (Number.isFinite(audio.duration) && audio.duration > 0) realTotal.value = audio.duration
}

function handleEnded() {
    playing.value = false
    current.value = totalSeconds.value
}

function seekByClick(event) {
    const el = waveEl.value
    if (!el) return
    const rect = el.getBoundingClientRect()
    const ratio = Math.min(1, Math.max(0, (event.clientX - rect.left) / rect.width))
    const target = ratio * (totalSeconds.value || 0)
    if (props.message.src && audioEl.value) {
        audioEl.value.currentTime = target
        syncTime()
        return
    }
    current.value = target
    if (playing.value) startSim()
}

function close() {
    stopSim()
    if (audioEl.value) audioEl.value.pause()
    if (videoEl.value) videoEl.value.pause()
    emit('close')
}

function handleKeydown(event) {
    if (event.key === 'Escape') close()
}

onMounted(() => {
    window.addEventListener('keydown', handleKeydown)
})

onBeforeUnmount(() => {
    stopSim()
    if (audioEl.value) audioEl.value.pause()
    if (videoEl.value) videoEl.value.pause()
    window.removeEventListener('keydown', handleKeydown)
})
</script>

<style scoped>
/* ====== 浅色主题（默认） ====== */
.media-lightbox {
    --lb-overlay: rgba(13, 31, 46, 0.42);
    --lb-card-bg: #ffffff;
    --lb-card-bg-gradient: linear-gradient(to bottom, #ffffff, #f4f9fd);
    --lb-card-border: #b7cfe2;
    --lb-card-shadow: 0 12px 40px rgba(8, 52, 78, 0.18);
    --lb-title: #0d2f46;
    --lb-sub: #4a6076;
    --lb-muted: #7b8fa1;
    --lb-wave: rgba(107, 136, 156, 0.35);
    --lb-wave-active: var(--brand-color);
    --lb-placeholder-bg: #f4f9fd;
    --lb-close-bg: rgba(255, 255, 255, 0.85);
    --lb-close-border: rgba(13, 111, 150, 0.28);
    --lb-close-color: #4a6076;

    position: fixed;
    inset: 0;
    z-index: 4000;
    display: grid;
    padding: 40px;
    background: var(--lb-overlay);
    backdrop-filter: blur(4px);
    place-items: center;
}

/* ====== 深色主题覆盖 ====== */
:global(.dark-theme) .media-lightbox {
    --lb-overlay: rgba(4, 14, 24, 0.84);
    --lb-card-bg: #0c1e30;
    --lb-card-bg-gradient: linear-gradient(to bottom, rgba(12, 36, 58, 0.96), rgba(6, 20, 33, 0.96));
    --lb-card-border: rgba(141, 198, 237, 0.4);
    --lb-card-shadow: 0 12px 40px rgba(0, 0, 0, 0.5);
    --lb-title: #e6f1fa;
    --lb-sub: #8fa9c0;
    --lb-muted: #8fa9c0;
    --lb-wave: rgba(157, 196, 238, 0.45);
    --lb-wave-active: #5aa6f5;
    --lb-placeholder-bg: rgba(8, 26, 42, 0.9);
    --lb-close-bg: rgba(255, 255, 255, 0.06);
    --lb-close-border: rgba(255, 255, 255, 0.28);
    --lb-close-color: #e6f1fa;
}

.lb-close {
    position: absolute;
    top: 18px;
    right: 22px;
    display: grid;
    width: 32px;
    height: 32px;
    border: 1px solid var(--lb-close-border);
    border-radius: 3px;
    background: var(--lb-close-bg);
    color: var(--lb-close-color);
    cursor: pointer;
    font-size: 20px;
    line-height: 1;
    place-items: center;
    transition: background 0.16s ease, color 0.16s ease;
}

.lb-close:hover {
    background: rgba(224, 75, 75, 0.88);
    color: #fff;
    border-color: transparent;
}

.lb-frame {
    display: flex;
    min-width: 300px;
    max-width: min(920px, 92vw);
    flex-direction: column;
    gap: 10px;
}

.lb-image,
.lb-video {
    display: block;
    max-width: 100%;
    max-height: 76vh;
    border: 1px solid var(--lb-card-border);
    border-radius: 4px;
    background: var(--lb-card-bg);
    object-fit: contain;
    box-shadow: var(--lb-card-shadow);
}

.lb-video {
    width: min(880px, 90vw);
    aspect-ratio: 16 / 9;
}

.lb-placeholder {
    display: grid;
    width: min(520px, 80vw);
    height: 240px;
    border: 1px dashed var(--lb-card-border);
    border-radius: 4px;
    background: var(--lb-placeholder-bg);
    color: var(--lb-muted);
    font-size: 12px;
    place-items: center;
}

.lb-caption {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    gap: 16px;
    color: var(--lb-title);
    font-size: 12px;
}

.lb-caption small {
    color: var(--lb-muted);
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
}

/* 语音回放 */
.lb-audio {
    width: min(560px, 88vw);
    padding: 16px 18px 14px;
    border: 1px solid var(--lb-card-border);
    border-radius: 4px;
    background: var(--lb-card-bg-gradient);
    box-shadow: var(--lb-card-shadow);
}

.lb-audio-head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    gap: 12px;
    padding-bottom: 10px;
    border-bottom: 1px solid color-mix(in srgb, var(--lb-card-border) 55%, transparent);
}

.lb-audio-title {
    color: var(--lb-title);
    font-size: 13px;
    font-weight: 700;
    letter-spacing: 0.04em;
}

.lb-audio-from {
    color: var(--lb-muted);
    font-size: 11px;
}

.lb-audio-player {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 16px 0 12px;
}

.lb-play {
    display: grid;
    width: 34px;
    height: 34px;
    flex: none;
    border: 0;
    border-radius: 3px;
    background: var(--brand-color);
    color: var(--text-on-brand);
    cursor: pointer;
    place-items: center;
    transition: background 0.16s ease, box-shadow 0.16s ease;
}

.lb-play:hover {
    background: var(--brand-strong);
    box-shadow: 0 0 0 3px var(--brand-glow);
}

.lb-play .el-icon {
    font-size: 16px;
}

.lb-wave {
    display: flex;
    height: 28px;
    flex: 1;
    align-items: center;
    gap: 3px;
    cursor: pointer;
}

.lb-wave i {
    width: 100%;
    max-width: 6px;
    border-radius: 1px;
    background: var(--lb-wave);
    transition: background 0.12s ease;
}

.lb-wave i.passed {
    background: var(--lb-wave-active);
}

.lb-audio-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
}

.lb-time {
    color: var(--lb-title);
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 12px;
    letter-spacing: 0.04em;
}

.lb-audio-meta {
    color: var(--lb-muted);
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
}

.lb-audio-note {
    margin: 10px 0 0;
    color: var(--status-warning);
    font-size: 11px;
}

@media (max-width: 720px) {
    .media-lightbox {
        padding: 20px;
    }
}
</style>
