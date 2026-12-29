<template>
    <div class="chat-composer">
        <div v-if="transfer" class="transfer-state" role="status">
            <span>{{ transfer.direction === 'receive' ? '正在接收' : transfer.status === 'upload' ? '正在上传到本站' : '正在发送' }} · {{ transfer.name }}</span>
            <progress :value="transfer.bytes" :max="transfer.total"></progress>
            <strong>{{ Math.floor(transfer.bytes * 100 / transfer.total) }}%</strong>
            <el-button v-if="transfer.direction === 'send'" size="small" :disabled="cancelling" @click="cancelFile">
                {{ cancelling ? '正在取消' : '取消发送' }}
            </el-button>
        </div>
        <div v-else-if="!confirmed" role="status" class="station-state">{{ station.reason || '等待本站收发程序确认' }}</div>
        <!-- @ 呼叫候选（位于输入框上方） -->
        <transition name="pop-fade">
            <div v-if="mention.visible" class="mention-panel" @mousedown.prevent>
                <p class="mention-title">选择呼叫对象</p>
                <button v-for="item in mentionItems" :key="item.key" type="button" class="mention-item"
                    @mousedown.prevent="pickMention(item)">
                    <span class="mention-code" :class="{ 'mention-all-code': item.all }">{{ item.code }}</span>
                    <span class="mention-info">
                        <strong>@{{ item.name }}</strong>
                        <small v-if="item.all">群发呼叫全部在线电台</small>
                        <small v-else>
                            <i :class="item.status"></i>
                            {{ item.model }} · {{ item.status === 'online' ? '在线' : '离线' }}
                        </small>
                    </span>
                </button>
                <p v-if="!mentionItems.length" class="mention-empty">无匹配台站</p>
            </div>
        </transition>

        <!-- 表情面板（支持连选，不自动关闭） -->
        <transition name="pop-fade">
            <div v-if="emojiVisible" class="emoji-panel" @mousedown.prevent>
                <p class="emoji-title">军事场景符号 · 点击插入</p>
                <div class="emoji-grid">
                    <button v-for="emoji in EMOJIS" :key="emoji.char" type="button" class="emoji-item"
                        :title="emoji.label" @mousedown.prevent="insertEmoji(emoji.char)">
                        {{ emoji.char }}
                    </button>
                </div>
            </div>
        </transition>

        <div v-if="quote" class="quote-preview">
            <span class="quote-preview-text">
                <strong>{{ quote.name }}：</strong>{{ quote.content }}
            </span>
            <button type="button" class="quote-close" aria-label="取消引用" @click="quote = null">
                <el-icon><Close /></el-icon>
            </button>
        </div>

        <!-- 通信方式：左侧两个大选项，右侧为所选模式对应的内容 -->
        <div class="composer-shell">
            <div class="mode-rail" role="tablist" aria-label="通信方式">
                <button type="button" role="tab" class="mode-tab" :disabled="!!transfer || switching || ptt.active || voiceReceiving" :class="{ 'is-active': isDataMode }"
                    :aria-selected="isDataMode" title="数据模式：报文、图片、视频、文件与位置上报"
                    @click="setMode('data')">
                    <el-icon><Document /></el-icon>
                    <span>数据</span>
                    <small>报文 / 媒体</small>
                </button>
                <button type="button" role="tab" class="mode-tab" :disabled="!!transfer || switching || ptt.active || voiceReceiving" :class="{ 'is-active': isVoiceMode }"
                    :aria-selected="isVoiceMode" title="话音模式：按住讲话与实时播放"
                    @click="setMode('voice')">
                    <el-icon><Microphone /></el-icon>
                    <span>话音</span>
                    <small>按住讲话</small>
                </button>
            </div>

            <div class="composer-main">
                <!-- 数据模式：报文编辑器 + 位置上报 -->
                <div v-show="isDataMode" class="mode-panel">
                    <div class="composer-editor">
                        <el-input ref="inputRef" v-model="draft" type="textarea" resize="none"
                            :autosize="{ minRows: 4, maxRows: 7 }"
                            placeholder="输入报文内容，Enter 发送 / Shift+Enter 换行，@ 呼叫台站" class="composer-input"
                            @keydown="handleKeydown" @input="syncMention" @click="syncMention" />

                        <div class="composer-dock">
                            <div class="dock-tools">
                                <button type="button" class="dock-icon" title="插入军事场景符号" aria-label="表情"
                                    @click="toggleEmoji">
                                    <el-icon><ChatDotRound /></el-icon>
                                </button>

                                <button type="button" class="dock-icon" title="上传图片" aria-label="图片"
                                    @click="imageInput?.click()">
                                    <el-icon><Picture /></el-icon>
                                </button>

                                <button type="button" class="dock-icon" title="上传视频" aria-label="视频"
                                    @click="videoInput?.click()">
                                    <el-icon><VideoCamera /></el-icon>
                                </button>

                                <button type="button" class="dock-icon" title="上传话音文件" aria-label="上传话音文件"
                                    @click="voiceInput?.click()">
                                    <el-icon><Microphone /></el-icon>
                                </button>
                                <button type="button" class="dock-icon" title="上传文件" aria-label="文件"
                                    @click="fileInput?.click()">
                                    <el-icon><Document /></el-icon>
                                </button>
                            </div>

                            <div class="dock-actions">
                                <el-button type="primary" class="send-btn" :disabled="!canSend"
                                    @click="submit">发送</el-button>
                            </div>
                        </div>
                    </div>

                    <div class="panel-foot">
                        <span class="panel-hint">报文 / 图片 / 视频 / 话音文件 / 文件</span>
                        <button type="button" class="location-btn" title="一键上报当前位置"
                            @click="handleTool('location')">
                            <el-icon><Location /></el-icon>
                            <span>位置上报</span>
                        </button>
                    </div>
                </div>

                <!-- 话音模式：电台状态条 + 按住讲话（PTT） -->
                <div v-show="isVoiceMode" class="mode-panel voice-panel">
                    <div class="radio-head">
                        <span class="head-cell"><em>频道</em><strong>{{ RADIO_LINK.channel }}</strong></span>
                        <span class="head-cell"><em>频率</em><strong>{{ RADIO_LINK.freq }}</strong></span>
                        <span class="head-cell"><em>保密</em><strong>{{ RADIO_LINK.crypto }}</strong></span>
                        <span class="head-rssi" :class="{ 'is-weak': ptt.active }"
                            :title="`信号强度 ${rssiBars} / 5 格`">
                            <i v-for="bar in 5" :key="bar" :class="{ 'is-on': bar <= rssiBars }"
                                :style="{ height: `${3 + bar * 2}px` }"></i>
                        </span>

                        <label class="head-vol" title="对讲音量：控制按键音与收话音量">
                            <el-icon><Headset /></el-icon>
                            <input v-model.number="volume" class="vol-slider" type="range" min="0" max="100"
                                step="1" aria-label="对讲音量"
                                :style="{ background: `linear-gradient(90deg, var(--brand-color) ${volume}%, color-mix(in srgb, var(--border-color) 60%, transparent) ${volume}%)` }" />
                            <em>{{ volume }}%</em>
                        </label>

                        <span class="head-state" :class="voiceState.class"><i></i>{{ voiceState.label }}</span>
                        <span class="head-mic" :class="`is-${micState}`">{{ micStateText }}</span>
                    </div>

                    <div class="voice-body">
                        <button type="button" class="ptt-btn" :disabled="!confirmed || !!transfer || voiceReceiving" :class="{ 'is-talking': ptt.active }"
                            :aria-label="ptt.active ? '松开结束发话' : '按住发话，松开结束'"
                            title="按住发话，松开结束（任意位置按住空格键同样可发话）"
                            @pointerdown.prevent="startTalk" @pointerup="stopTalk"
                            @pointercancel="cancelTalk" @lostpointercapture="cancelTalk"
                            @contextmenu.prevent="showMicDiag = !showMicDiag">
                            <span class="ptt-rings" aria-hidden="true"><i></i><i></i><i></i></span>

                            <span class="ptt-line">
                                <el-icon class="ptt-icon"><Microphone /></el-icon>
                                <span class="ptt-main">{{ ptt.active ? `发话 ${pttClock}` : '按住讲话' }}</span>
                            </span>

                            <span v-if="ptt.active" class="ptt-wave" aria-hidden="true">
                                <i v-for="bar in 20" :key="bar"
                                    :style="{ animationDelay: `${(bar % 6) * 0.1}s` }"></i>
                            </span>

                            <span class="ptt-sub">
                                {{ ptt.active ? `松开结束 · 剩余 ${pttRemaining} 秒` : '按住发话 · 松开结束 · 空格键快捷' }}
                            </span>
                        </button>

                        <div class="voice-side">
                            <button type="button" class="live-mode" :class="{ 'is-on': liveMode }"
                                :disabled="voiceReceiving || ptt.active" :aria-pressed="liveMode"
                                title="开启后自动播放，关闭后仍然接收并保存话音" @click="toggleLiveMode">
                                <i aria-hidden="true"></i>
                                <span>实时播放</span>
                            </button>

                            <p class="voice-stat">发话 {{ voiceStats.count }} 次 · 累计 {{ clockText(voiceStats.seconds) }}</p>
                        </div>

                        <!-- 麦克风诊断面板：默认隐藏，右键 PTT 或在状态条点按钮即可打开 -->
                        <div v-show="showMicDiag" class="mic-diag" :class="{ 'is-talking': ptt.active, 'has-error': !!micDiag.lastError && !ptt.active }">
                            <header>
                                <strong>麦克风自检</strong>
                                <div class="mic-diag-actions">
                                    <button type="button" class="mic-diag-btn" :disabled="micDiag.running"
                                        @click="runMicDiagnostics">{{ micDiag.running ? '检测中…' : '一键自检' }}</button>
                                    <button type="button" class="mic-diag-close" title="收起" @click="showMicDiag = false">✕</button>
                                </div>
                            </header>
                            <dl class="mic-diag-list">
                                <div><dt>设备</dt><dd>{{ micDiag.devices.length || micDiag.running ? micDiag.devices.join(' / ') || '—' : '未检测（按 PTT 或点"自检"）' }}</dd></div>
                                <div><dt>Stream</dt><dd :class="{ ok: micDiag.streamReady, bad: !micDiag.streamReady }">{{ micDiag.streamReady ? '已就绪' : '未创建' }}</dd></div>
                                <div><dt>轨道</dt><dd :class="{ ok: micDiag.tracksActive > 0 }">{{ micDiag.tracksActive ? `${micDiag.tracksActive} 条 live` : '0 条' }}</dd></div>
                                <div><dt>录音器</dt><dd :class="{ ok: micDiag.recorderState === 'recording', wait: micDiag.recorderState === 'starting…' }">{{ micDiag.recorderState }}</dd></div>
                                <div><dt>数据块</dt><dd>{{ micDiag.chunksCount }} 块 · {{ (micDiag.chunksBytes / 1024).toFixed(1) }} KB</dd></div>
                                <div><dt>实时音量</dt>
                                    <dd class="mic-level">
                                        <i class="mic-level-bar"><span :style="{ width: `${micDiag.autoGain ?? 0}%` }"></span></i>
                                        <em>{{ micDiag.autoGain ?? 0 }}</em>
                                    </dd>
                                </div>
                            </dl>
                            <p v-if="micDiag.lastError" class="mic-diag-msg">{{ micDiag.lastError }}</p>
                        </div>
                    </div>
                </div>
            </div>
        </div>


        <input ref="voiceInput" type="file" accept="audio/*,.pcm" class="file-input" @change="onAttachment($event, 'audio')" />
        <input ref="imageInput" type="file" accept="image/*" class="file-input" @change="onAttachment($event, 'image')" />
        <input ref="videoInput" type="file" accept="video/*" class="file-input" @change="onAttachment($event, 'video')" />
        <input ref="fileInput" type="file" class="file-input" @change="onAttachment($event, 'file')" />

        <!-- 实时对讲：收到其他电台呼叫时全屏阻断，等待对方挂断 -->
        <Teleport to="body">
            <dialog ref="listenDialog" class="intercom-overlay" aria-label="正在收听公共对讲组"
                @cancel.prevent @contextmenu.prevent>
                    <div class="intercom-card">
                        <p class="intercom-kicker"><span class="intercom-live"><i></i>公共对讲组 · 实时话音</span></p>
                        <h2>正在收听</h2>
                        <div class="intercom-wave" aria-hidden="true">
                            <i v-for="bar in 24" :key="bar" :style="{ animationDelay: (bar % 6) * 0.11 + 's' }"></i>
                        </div>
                        <p class="intercom-timer">{{ clockText(listenSeconds) }}</p>
                        <p class="intercom-hint">对方正在讲话，结束后可发话</p>
                    </div>
            </dialog>
        </Teleport>
    </div>
</template>

<script setup>
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, watch } from 'vue'
import { ElMessage } from 'element-plus'
import {
    ChatDotRound, Close, Document, Headset, Location, Microphone, Picture, Upload, VideoCamera,
} from '@element-plus/icons-vue'
import { MENTION_ALL } from '@/composables/useRadioChat.js'
import { useCallStatus } from '@/composables/useCallStatus.js'
import { useComposerBridge } from '@/composables/useComposerBridge.js'
import { useVolume } from '@/composables/useVolume.js'
import { useConfigStore } from '@/store/config.js'
import { request, toErrorMessage } from '@/api/http'
import { createIntercom } from './voice-stream'

const props = defineProps({
    transfer: Object,
    radios: { type: Array, default: () => [] },
})
const emit = defineEmits(['send', 'media', 'action', 'incoming-call', 'incoming-call-complete'])

const draft = ref('')
const inputRef = ref(null)
const imageInput = ref(null)
const videoInput = ref(null)
const fileInput = ref(null)
const voiceInput = ref(null)
const emojiVisible = ref(false)
const quote = ref(null)

const mention = reactive({ visible: false, query: '', start: 0, end: 0 })

// 24 枚军事场景符号
const EMOJIS = [
    { char: '✈', label: '空情' },
    { char: '⚓', label: '海情' },
    { char: '⚑', label: '指挥' },
    { char: '⚔', label: '交战' },
    { char: '🛡', label: '防护' },
    { char: '☢', label: '核生化' },
    { char: '⚡', label: '电子对抗' },
    { char: '📡', label: '雷达' },
    { char: '🛰', label: '卫星' },
    { char: '🎯', label: '目标' },
    { char: '🧭', label: '航向' },
    { char: '🗺', label: '海域' },
    { char: '🚢', label: '舰艇' },
    { char: '🚁', label: '机降' },
    { char: '🚨', label: '警报' },
    { char: '🔒', label: '加密' },
    { char: '🔑', label: '密钥' },
    { char: '📻', label: '电台' },
    { char: '🔊', label: '话音' },
    { char: '🔋', label: '电源' },
    { char: '🌊', label: '水文' },
    { char: '🌫', label: '气象' },
    { char: '🛠', label: '抢修' },
    { char: '⏱', label: '时效' },
]

const canSend = computed(() => confirmed.value && !props.transfer && draft.value.trim().length > 0)

const mentionItems = computed(() => {
    const query = mention.query.trim().toLowerCase()
    const list = [
        { key: 'all', name: MENTION_ALL.replace('@', ''), code: 'ALL', all: true },
        ...props.radios.map(radio => ({
            key: radio.id, name: radio.name, code: radio.code,
            model: radio.model, status: radio.status, all: false,
        })),
    ]
    const matched = query
        ? list.filter(item => item.name.toLowerCase().includes(query)
            || String(item.code).toLowerCase().includes(query))
        : list
    return matched.slice(0, 6)
})

function getTextarea() {
    return inputRef.value?.$el?.querySelector('textarea') || null
}

function focusInput() {
    nextTick(() => {
        const el = getTextarea()
        el?.focus()
    })
}

// 地图点击电台后，直接把呼号 @ 到当前光标位置
const { pendingMention, consumeMention } = useComposerBridge()
watch(pendingMention, request => {
    if (!request?.name) return
    insertMention(request.name)
    consumeMention()
})

function insertMention(name) {
    const el = getTextarea()
    const token = `@${name} `
    // 输入框未聚焦时追加到末尾，聚焦时插入到光标处
    const focused = el && document.activeElement === el
    const start = focused ? (el.selectionStart ?? draft.value.length) : draft.value.length
    const end = focused ? (el.selectionEnd ?? start) : draft.value.length
    draft.value = draft.value.slice(0, start) + token + draft.value.slice(end)
    mention.visible = false
    nextTick(() => {
        const textarea = getTextarea()
        textarea?.focus()
        const caret = start + token.length
        textarea?.setSelectionRange(caret, caret)
    })
}

// 光标前若存在 @片段，则弹出候选并记录替换区间
function syncMention() {
    const el = getTextarea()
    const caret = el?.selectionStart ?? draft.value.length
    const before = draft.value.slice(0, caret)
    const matched = /@([^\s@]*)$/.exec(before)
    if (!matched) {
        mention.visible = false
        return
    }
    mention.visible = true
    mention.query = matched[1]
    mention.start = caret - matched[0].length
    mention.end = caret
}

function pickMention(item) {
    const text = `@${item.name} `
    const start = Math.min(mention.start, draft.value.length)
    const end = Math.min(mention.end, draft.value.length)
    draft.value = `${draft.value.slice(0, start)}${text}${draft.value.slice(end)}`
    mention.visible = false
    nextTick(() => {
        const el = getTextarea()
        if (!el) return
        el.focus()
        const pos = start + text.length
        el.setSelectionRange(pos, pos)
    })
}

function insertEmoji(char) {
    const el = getTextarea()
    const start = el?.selectionStart ?? draft.value.length
    const end = el?.selectionEnd ?? start
    draft.value = `${draft.value.slice(0, start)}${char}${draft.value.slice(end)}`
    nextTick(() => {
        const target = getTextarea()
        if (!target) return
        target.focus()
        const pos = start + char.length
        target.setSelectionRange(pos, pos)
    })
}

function handleKeydown(event) {
    if (event.key === 'Escape') {
        if (mention.visible) {
            mention.visible = false
            return
        }
        if (emojiVisible.value) {
            emojiVisible.value = false
            return
        }
    }
    if (event.key !== 'Enter' || event.shiftKey || event.isComposing || event.keyCode === 229) return
    event.preventDefault()
    submit()
}

function toggleEmoji() {
    emojiVisible.value = !emojiVisible.value
    mention.visible = false
}

function handleTool(name) {
    if (!confirmed.value || props.transfer) return ElMessage.warning("请等待设备就绪")
    if (name === 'location') emit('action', 'location')
}

// ================= 按住讲话（模拟实时对讲） =================
function clockText(total = 0) {
    return `${String(Math.floor(total / 60)).padStart(2, '0')}:${String(total % 60).padStart(2, '0')}`
}

const ptt = reactive({ active: false, seconds: 0 })
const pttClock = computed(() => clockText(ptt.seconds))
const { setTransmitting, setReceiving, setLiveMode } = useCallStatus()

// 电台链路参数（显示在话音面板状态条上，后续可接真实配置）
const RADIO_LINK = { channel: 'CH-01', freq: '45.850 MHz', crypto: '密话' }
// 单次发话上限，超时自动结束，模拟真实电台的 PTT 时限
const PTT_LIMIT = 60
const pttRemaining = computed(() => Math.max(0, PTT_LIMIT - ptt.seconds))

// 对讲音量：与通讯记录语音回放共享同一份音量（useVolume 单例）
const { volume } = useVolume()

// 按键音：Web Audio 现场合成，无需音频资源
let audioCtx = null

function ensureAudio() {
    const Ctx = window.AudioContext || window.webkitAudioContext
    if (!Ctx) return null
    if (!audioCtx) audioCtx = new Ctx()
    if (audioCtx.state === 'suspended') audioCtx.resume()
    return audioCtx
}

function playBeep(frequency, duration = 0.06) {
    if (volume.value <= 0) return
    const ctx = ensureAudio()
    if (!ctx) return
    const now = ctx.currentTime
    const osc = ctx.createOscillator()
    const gain = ctx.createGain()
    osc.type = 'sine'
    osc.frequency.setValueAtTime(frequency, now)
    gain.gain.setValueAtTime(0.0001, now)
    gain.gain.exponentialRampToValueAtTime(0.16 * (volume.value / 100), now + 0.008)
    gain.gain.exponentialRampToValueAtTime(0.0001, now + duration)
    osc.connect(gain)
    gain.connect(ctx.destination)
    osc.start(now)
    osc.stop(now + duration + 0.02)
}

// 松开 PTT 的静噪尾音：短促噪声 + 带通滤波
function playSquelch() {
    if (volume.value <= 0) return
    const ctx = ensureAudio()
    if (!ctx) return
    const now = ctx.currentTime
    const duration = 0.16
    const buffer = ctx.createBuffer(1, Math.ceil(ctx.sampleRate * duration), ctx.sampleRate)
    const data = buffer.getChannelData(0)
    for (let i = 0; i < data.length; i += 1) {
        data[i] = (Math.random() * 2 - 1) * (1 - i / data.length)
    }
    const source = ctx.createBufferSource()
    source.buffer = buffer
    const filter = ctx.createBiquadFilter()
    filter.type = 'bandpass'
    filter.frequency.value = 1600
    filter.Q.value = 0.8
    const gain = ctx.createGain()
    gain.gain.setValueAtTime(0.1 * (volume.value / 100), now)
    gain.gain.exponentialRampToValueAtTime(0.0001, now + duration)
    source.connect(filter)
    filter.connect(gain)
    gain.connect(ctx.destination)
    source.start(now)
}

// 麦克风可用性：首次按住讲话后确定，不可用时退化为文字发话
const micState = ref('unknown')
const showMicDiag = ref(false)
const micStateText = computed(() => ({
    unknown: '麦克风 待检测',
    ready: '麦克风 就绪',
    denied: '无麦克风',
}[micState.value]))

// 静噪回位：松开 PTT 后短暂提示，贴近真实对讲机的尾音
const squelchTail = ref(false)
let squelchTimer = null

// 本机发话统计
const voiceStats = reactive({ count: 0, seconds: 0 })

const rssiBars = computed(() => {
    if (voiceReceiving.value) return 5
    if (ptt.active) return 3
    return liveMode.value ? 4 : 3
})

const voiceState = computed(() => {
    if (voiceReceiving.value) return { class: 'is-rx', label: '收话中' }
    if (ptt.active) return { class: 'is-tx', label: '发话中' }
    if (intercom.pending.value) return { class: 'is-listen', label: '申请发话' }
    if (!intercom.joined.value) return { class: 'is-idle', label: '连接中' }
    if (!intercom.bridgeOnline.value) return { class: 'is-idle', label: '桥接离线' }
    if (squelchTail.value) return { class: 'is-tail', label: '静噪回位' }
    if (liveMode.value) return { class: 'is-listen', label: '守听中' }
    return { class: 'is-idle', label: '待机 · 静噪开启' }
})

function flashSquelch() {
    squelchTail.value = true
    clearTimeout(squelchTimer)
    squelchTimer = setTimeout(() => {
        squelchTail.value = false
    }, 1200)
}

let pttTimer = null
let pttStartedAt = 0
const micDiag = reactive({
    devices: [],
    streamReady: false,
    tracksActive: 0,
    recorderState: '—',
    chunksBytes: 0,
    chunksCount: 0,
    lastError: '',
    running: false,
    autoGain: null,   // 实时音量检测，按住时跳动
})
let micLevelTimer = null

async function runMicDiagnostics() {
    micDiag.running = true
    micDiag.lastError = ''
    micDiag.devices = []
    micDiag.streamReady = false
    micDiag.tracksActive = 0
    micDiag.recorderState = '—'
    micDiag.chunksBytes = 0
    micDiag.chunksCount = 0
    micDiag.autoGain = null
    try {
        // 1. 列出可用输入设备（需先 getPermission 后才显示 label）
        try {
            await navigator.mediaDevices.getUserMedia({ audio: true }).then(s => s.getTracks().forEach(t => t.stop()))
        } catch (_) {}
        const devices = await navigator.mediaDevices.enumerateDevices()
        micDiag.devices = devices.filter(d => d.kind === 'audioinput').map(d => d.label || '(默认麦克风)')

        // 2. 权限状态
        let perm = 'unknown'
        try {
            const result = await navigator.permissions.query({ name: 'microphone' })
            perm = result.state
        } catch (_) { /* Safari 不支持 permissions API */ }

        // 3. 能力检查
        const hasMediaDevices = !!navigator.mediaDevices?.getUserMedia
        const hasMediaRecorder = !!window.MediaRecorder
        const mimeList = ['audio/webm;codecs=opus', 'audio/webm', 'audio/mp4', 'audio/mp3']
            .filter(m => window.MediaRecorder ? MediaRecorder.isTypeSupported(m) : false)

        const detail = [
            `浏览器音频能力：getUserMedia=${hasMediaDevices ? '✓' : '✗'} · MediaRecorder=${hasMediaRecorder ? '✓' : '✗'}`,
            `系统麦克风设备：${micDiag.devices.length} 个 — ${micDiag.devices.join(' / ') || '无'}`,
            `权限状态：${perm}`,
            `可用编码：${mimeList.length ? mimeList.join(', ') : '(无)'}`,
        ].join('\n')

        // 4. 真正拉起一次 1.2 秒录音，检查 chunks
        const stream = await navigator.mediaDevices.getUserMedia({ audio: true })
        micDiag.streamReady = true
        micDiag.tracksActive = stream.getAudioTracks().filter(t => t.readyState === 'live').length

        if (!micDiag.tracksActive) {
            micDiag.lastError = '❌ 拿到了 stream 但音频轨道未激活（track.readyState != live）——可能选到了一个无麦克风输入的设备'
            stream.getTracks().forEach(t => t.stop())
        } else if (window.MediaRecorder) {
            const mimeType = mimeList[0] || ''
            const rec = mimeType ? new MediaRecorder(stream, { mimeType }) : new MediaRecorder(stream)
            const chunks = []
            rec.ondataavailable = e => { if (e.data.size) chunks.push(e.data) }
            rec.onstop = () => {
                const size = chunks.reduce((sum, c) => sum + c.size, 0)
                micDiag.chunksBytes = size
                micDiag.chunksCount = chunks.length
                if (size === 0) {
                    micDiag.lastError = '❌ 录音器成功启动、轨道也 live，但 1.2 秒内 ondataavailable 回调没收到任何数据块 —— 系统可能在静音此麦克风'
                } else {
                    micDiag.lastError = `✓ 录音测试通过！${chunks.length} 块数据，总计 ${(size/1024).toFixed(1)} KB，编码 ${rec.mimeType}`
                }
            }
            micDiag.recorderState = 'recording'
            rec.start(200) // 每 200ms 吐一块
            setTimeout(() => {
                if (rec.state !== 'inactive') rec.stop()
                stream.getTracks().forEach(t => t.stop())
                micDiag.recorderState = rec.state
            }, 1200)
        }
        console.log('[麦克风诊断]', detail)
    } catch (error) {
        micDiag.lastError = `❌ ${error?.name || error?.message || '未知错误'}`
        console.error('[麦克风诊断]', error)
    } finally {
        micDiag.running = false
    }
}

function startTalk(event) {
    if (!confirmed.value || props.transfer || ptt.active || voiceReceiving.value || listening.value || event?.button > 0) return
    if (event?.type === 'pointerdown') event.currentTarget.setPointerCapture?.(event.pointerId)
    intercom.press()
}
function stopTalk() { intercom.release() }
function cancelTalk() { intercom.release(true) }

const liveMode = ref(false)
const voiceReceiving = ref(false)


// ================= 通信方式：数据 / 话音 二选一（与“系统管理 - 报文类型”双向联动） =================
const configStore = useConfigStore()
const mode = ref(configStore.configData.messageType === '话音' ? 'voice' : 'data')
const isDataMode = computed(() => mode.value === 'data')
const isVoiceMode = computed(() => mode.value === 'voice')

// 系统管理里保存报文类型后，输入区同步切换
watch(() => configStore.configData.messageType, (type) => {
    const next = type === '话音' ? 'voice' : 'data'
    if (mode.value !== next) mode.value = next
})

const station = ref({})
const switching = ref(false)
const cancelling = ref(false)
const listenDialog = ref(null)
let statusPoll
let statusEpoch = 0
const confirmed = computed(() => !switching.value && station.value.ready &&
    station.value.mode === mode.value && station.value.networkId === configStore.configData.networkId)

async function refreshStation() {
    const version = ++statusEpoch
    try {
        const current = await request({ url: '/radio/station' })
        if (version !== statusEpoch) return
        station.value = current
        if (current.mode && !switching.value &&
            (current.mode !== mode.value || current.networkId !== configStore.configData.networkId)) {
            await configStore.loadWorkConfig()
        }
    } catch (e) {
        if (version === statusEpoch) station.value = { reason: toErrorMessage(e) }
    }
}

async function setMode(next) {
    if (switching.value || props.transfer || ptt.active || voiceReceiving.value) return
    if (mode.value === next && confirmed.value) return
    switching.value = true
    station.value = {}
    statusEpoch++
    try {
        if (!configStore.workConfig) await configStore.loadWorkConfig()
        await configStore.saveWorkConfig({ messageType: next === 'voice' ? '话音' : '数据' })
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '切换失败'))
    } finally {
        switching.value = false
        refreshStation()
    }
}

async function cancelFile() {
    cancelling.value = true
    try {
        await request({ method: 'post', url: '/messages/attachments/' + props.transfer.id + '/cancel' })
    } catch (e) {
        cancelling.value = false
        ElMessage.warning(toErrorMessage(e))
    }
}
watch(() => props.transfer?.id, () => { cancelling.value = false })
function toggleLiveMode() {
    if (!voiceReceiving.value && !ptt.active) liveMode.value = !liveMode.value
}
watch(volume, v => intercom.setVolume(v))

const listening = ref(false)
const listenSeconds = ref(0)
let listenTimer
const intercom = createIntercom({
    playback: liveMode,
    volume,
    warn(message, disable) {
        ElMessage.warning(message)
        if (disable) liveMode.value = false
    },
    onReceive(active, group) {
        clearInterval(listenTimer)
        listening.value = Boolean(active && group)
        if (listening.value) {
            if (!listenDialog.value.open) listenDialog.value.showModal()
            const started = performance.now()
            listenSeconds.value = 0
            listenTimer = setInterval(() => {
                listenSeconds.value = Math.floor((performance.now() - started) / 1000)
            }, 250)
        }
        if (!listening.value) listenDialog.value?.close()
        voiceReceiving.value = active
        setReceiving(active)
    },
    onGrant() {
        micState.value = 'ready'
        ptt.active = true
        setTransmitting(true)
        ptt.seconds = 0
        pttStartedAt = performance.now()
        pttTimer = setInterval(() => {
            ptt.seconds = Math.floor((performance.now() - pttStartedAt) / 1000)
            if (ptt.seconds >= PTT_LIMIT) stopTalk()
        }, 200)
    },
    onEnd(granted) {
        clearInterval(pttTimer)
        ptt.active = false
        setTransmitting(false)
        if (granted) {
            voiceStats.count++
            voiceStats.seconds += Math.max(1, Math.round((performance.now() - pttStartedAt) / 1000))
        }
    },
})

watch(isVoiceMode, active => {
    if (active) intercom.enable()
    else intercom.disable()
}, { immediate: true })
watch(liveMode, on => {
    setLiveMode(on)
    if (on) intercom.resume()
}, { flush: 'sync' })

function blockKeydown(event) {
    if (!listening.value) return
    event.preventDefault()
    event.stopImmediatePropagation()
}

// 全局空格按住讲话：输入框等可编辑区域内的空格保持原义
function isTypingTarget(target) {
    if (!target) return false
    const tag = target.tagName
    return target.isContentEditable || tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT'
}

function handleSpaceDown(event) {
    if (event.code !== 'Space') return
    if (!isVoiceMode.value || voiceReceiving.value || event.repeat) return
    if (isTypingTarget(event.target)) return
    event.preventDefault()
    startTalk()
}

function handleSpaceUp(event) {
    if (event.code !== 'Space') return
    if (!ptt.active && !intercom.pending.value) return
    event.preventDefault()
    stopTalk()
}

onMounted(() => {
    refreshStation()
    statusPoll = setInterval(refreshStation, 2000)
    window.addEventListener('blur', cancelTalk)
    window.addEventListener('keydown', blockKeydown, true)
    window.addEventListener('keydown', handleSpaceDown)
    window.addEventListener('keyup', handleSpaceUp)
})
onBeforeUnmount(() => {
    cancelTalk()
    intercom.dispose()
    clearTimeout(squelchTimer)
    voiceReceiving.value = false
    setReceiving(false)
    setLiveMode(false)
    clearInterval(listenTimer)
    clearInterval(statusPoll)
    statusEpoch++
    window.removeEventListener('blur', cancelTalk)
    window.removeEventListener('keydown', blockKeydown, true)
    window.removeEventListener('keydown', handleSpaceDown)
    window.removeEventListener('keyup', handleSpaceUp)
    audioCtx?.close()
    audioCtx = null
})

function submit() {
    if (!canSend.value) return
    const content = draft.value.trim()
    if (!content) return
    emit('send', { content, quote: quote.value })
    draft.value = ''
    quote.value = null
    mention.visible = false
    emojiVisible.value = false
    focusInput()
}

// ================= 媒体读取 =================
function withTimeout(promise, fallback, timeout = 2000) {
    return new Promise((resolve) => {
        let settled = false
        const timer = setTimeout(() => {
            if (settled) return
            settled = true
            resolve(fallback)
        }, timeout)
        promise.then((value) => {
            if (settled) return
            settled = true
            clearTimeout(timer)
            resolve(value)
        }).catch(() => {
            if (settled) return
            settled = true
            clearTimeout(timer)
            resolve(fallback)
        })
    })
}

function formatSize(bytes) {
    if (!Number.isFinite(bytes)) return '未知体积'
    if (bytes < 1024) return `${bytes} B`
    if (bytes < 1024 * 1024) return `${Math.round(bytes / 1024)} KB`
    return `${(bytes / 1024 / 1024).toFixed(1)} MB`
}

function formatDuration(seconds) {
    if (!Number.isFinite(seconds) || seconds <= 0) return '00:00'
    const total = Math.round(seconds)
    return `${String(Math.floor(total / 60)).padStart(2, '0')}:${String(total % 60).padStart(2, '0')}`
}

function loadMediaDuration(url, tag = 'audio') {
    return new Promise((resolve, reject) => {
        const audio = document.createElement(tag)
        audio.preload = 'metadata'
        audio.addEventListener('loadedmetadata', () => {
            resolve({ duration: Number.isFinite(audio.duration) ? audio.duration : 0 })
        })
        audio.addEventListener('error', () => reject(new Error('audio load failed')))
        audio.src = url
    })
}

async function onAttachment(event, type) {
    const file = event.target.files?.[0]
    event.target.value = ''
    if (!file) return
    if (!confirmed.value || props.transfer) return ElMessage.warning("请等待设备就绪")
    const limit = { image: 20, video: 500, audio: 200, file: 200 }[type]
    if (!file.size || file.size > limit * 1024 * 1024) {
        ElMessage.warning('附件不能为空且不能超过 ' + limit + ' MB')
        return
    }
    let duration = ''
    if (type === 'audio' && /\.pcm$/i.test(file.name)) duration = formatDuration(file.size / 32000)
    else if (type === 'video' || type === 'audio') {
        const url = URL.createObjectURL(file)
        try {
            const info = await withTimeout(loadMediaDuration(url, type), null)
            if (info?.duration) duration = formatDuration(info.duration)
        } finally {
            URL.revokeObjectURL(url)
        }
    }
    emit('media', { type, file, duration })
}

defineExpose({
    focus: focusInput,
    insertMention: (name) => {
        const separator = draft.value && !/\s$/.test(draft.value) ? ' ' : ''
        draft.value = `${draft.value}${separator}@${name} `
        mention.visible = false
        nextTick(() => {
            const el = getTextarea()
            if (!el) return
            el.focus()
            const pos = draft.value.length
            el.setSelectionRange(pos, pos)
        })
    },
    setQuote: (payload) => {
        quote.value = payload
        focusInput()
    },
})
</script>

<style scoped>
.chat-composer {
    position: relative;
    flex: none;
    padding: 14px 18px 12px;
    background: var(--card-bg-color);
}

.file-input {
    display: none;
}

/* @ 呼叫面板 */
.mention-panel {
    position: absolute;
    bottom: calc(100% - 6px);
    left: 16px;
    z-index: 20;
    width: 262px;
    max-height: 250px;
    padding: 6px;
    overflow-y: auto;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
}

.mention-title {
    margin: 2px 4px 6px;
    color: var(--text-muted);
    font-size: 11px;
    letter-spacing: 0.08em;
}

.mention-item {
    display: flex;
    align-items: center;
    gap: 9px;
    width: 100%;
    padding: 7px 8px;
    border: 0;
    border-radius: var(--radius-sm);
    background: transparent;
    cursor: pointer;
    text-align: left;
    transition: background 0.16s ease;
}

.mention-item:hover {
    background: var(--brand-soft);
}

.mention-code {
    display: grid;
    width: 26px;
    height: 26px;
    flex: none;
    border-radius: var(--radius-sm);
    background: linear-gradient(150deg, var(--brand-color), var(--brand-strong));
    color: var(--text-on-brand);
    font-family: var(--font-mono);
    font-size: 11px;
    font-weight: 700;
    place-items: center;
}

.mention-all-code {
    background: linear-gradient(150deg, #f3b44e, #e19a27);
}

.mention-info {
    display: flex;
    min-width: 0;
    flex-direction: column;
    gap: 2px;
}

.mention-info strong {
    color: var(--text-main);
    font-size: 12px;
}

.mention-info small {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    color: var(--text-muted);
    font-size: 11px;
}

.mention-info small i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--text-muted);
}

.mention-info small i.online {
    background: var(--status-success);
}

.mention-empty {
    margin: 10px 4px 8px;
    color: var(--text-muted);
    font-size: 11px;
    text-align: center;
}

/* 表情面板 */
.emoji-panel {
    position: absolute;
    bottom: calc(100% - 6px);
    left: 16px;
    z-index: 20;
    width: 288px;
    padding: 8px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
}

.emoji-title {
    margin: 2px 4px 8px;
    color: var(--text-muted);
    font-size: 11px;
    letter-spacing: 0.06em;
}

.emoji-grid {
    display: grid;
    grid-template-columns: repeat(8, 1fr);
    gap: 3px;
}

.emoji-item {
    display: grid;
    height: 28px;
    border: 1px solid transparent;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-main);
    cursor: pointer;
    font-size: 15px;
    place-items: center;
    transition: background 0.14s ease, border-color 0.14s ease;
}

.emoji-item:hover {
    border-color: var(--border-color);
    background: var(--brand-soft);
}

.pop-fade-enter-active,
.pop-fade-leave-active {
    transition: opacity 0.16s ease, transform 0.16s ease;
}

.pop-fade-enter-from,
.pop-fade-leave-to {
    opacity: 0;
    transform: translateY(4px);
}

.quote-preview {
    display: flex;
    align-items: center;
    gap: 8px;
    margin-bottom: 8px;
    padding: 5px 9px;
    border-left: 2px solid var(--brand-color);
    border-radius: var(--radius-sm);
    background: var(--brand-soft);
}

.quote-preview-text {
    flex: 1;
    overflow: hidden;
    color: var(--text-sub);
    font-size: 11px;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.quote-preview-text strong {
    color: var(--brand-strong);
    font-weight: 600;
}

.quote-close {
    display: grid;
    width: 18px;
    height: 18px;
    flex: none;
    border: 0;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-muted);
    cursor: pointer;
    place-items: center;
}

.quote-close:hover {
    background: var(--panel-bg);
    color: var(--brand-color);
}

.composer-editor {
    padding-bottom: 8px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--input-bg);
    transition: border-color 0.18s ease, box-shadow 0.18s ease;
}

.composer-editor:hover {
    border-color: color-mix(in srgb, var(--brand-color) 55%, var(--border-color));
}

.composer-editor:focus-within {
    border-color: var(--brand-color);
    box-shadow: 0 0 0 2px var(--brand-soft);
}

.composer-input :deep(.el-textarea__inner) {
    padding: 10px 12px 4px;
    border: 0;
    background: transparent;
    box-shadow: none;
    color: var(--text-main);
    font-family: inherit;
    font-size: 13px;
    line-height: 1.7;
}

.composer-input :deep(.el-textarea__inner::placeholder) {
    color: var(--text-muted);
}

/* 输入框内置底栏：左侧功能图标，右侧发送 */
.composer-dock {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    padding: 4px 12px 0;
}

.dock-tools,
.dock-actions {
    display: flex;
    min-width: 0;
    align-items: center;
    gap: 4px;
}

.dock-icon {
    display: grid;
    width: 32px;
    height: 32px;
    flex: none;
    padding: 0;
    border: 1px solid transparent;
    border-radius: 9px;
    background: transparent;
    color: var(--text-sub);
    cursor: pointer;
    place-items: center;
    transition: background 0.16s ease, color 0.16s ease, border-color 0.16s ease;
}

.dock-icon .el-icon {
    font-size: 18px;
}

.dock-icon:hover {
    border-color: var(--border-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.dock-icon:focus-visible {
    outline: 2px solid var(--brand-color);
    outline-offset: 1px;
}

/* 通信方式外壳：左侧大选项 + 右侧对应内容 */
.composer-shell {
    display: flex;
    gap: 10px;
    margin-top: 10px;
    align-items: stretch;
}

.mode-rail {
    display: flex;
    flex: none;
    flex-direction: column;
    gap: 8px;
    width: 82px;
}

.mode-tab {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 4px;
    min-height: 56px;
    padding: 8px 4px;
    border: 1px solid var(--border-color);
    border-radius: 10px;
    background: var(--input-bg);
    color: var(--text-sub);
    cursor: pointer;
    transition: background 0.18s ease, border-color 0.18s ease, color 0.18s ease, box-shadow 0.18s ease;
}

.mode-tab .el-icon {
    font-size: 22px;
}

.mode-tab span {
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.06em;
}

.mode-tab small {
    color: var(--text-muted);
    font-size: 10px;
    letter-spacing: 0.02em;
    white-space: nowrap;
}

.mode-tab:hover {
    border-color: var(--brand-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.mode-tab.is-active {
    border-color: var(--brand-color);
    background: var(--brand-color);
    color: var(--text-on-brand);
    box-shadow: 0 6px 16px var(--brand-glow);
}

.mode-tab.is-active small {
    color: inherit;
    opacity: 0.75;
}

.mode-tab:focus-visible {
    outline: 2px solid var(--brand-color);
    outline-offset: 1px;
}

.composer-main {
    display: flex;
    flex: 1;
    min-width: 0;
    flex-direction: column;
}

.mode-panel {
    display: flex;
    flex: 1;
    min-width: 0;
    flex-direction: column;
    gap: 8px;
}

.panel-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
}

.panel-hint {
    min-width: 0;
    overflow: hidden;
    color: var(--text-muted);
    font-size: 11px;
    letter-spacing: 0.02em;
    text-overflow: ellipsis;
    white-space: nowrap;
}

/* ========== 话音模式：电台状态条 + PTT ========== */
.radio-head {
    display: flex;
    flex: none;
    flex-wrap: wrap;
    align-items: center;
    gap: 4px 12px;
    overflow: hidden;
    padding: 0 2px;
    color: var(--text-sub);
    font-size: 11px;
    letter-spacing: 0.03em;
    white-space: nowrap;
}

.head-cell {
    display: inline-flex;
    align-items: baseline;
    gap: 4px;
}

.head-cell em {
    color: var(--text-muted);
    font-size: 10px;
    font-style: normal;
}

.head-cell strong {
    color: var(--text-main);
    font-family: var(--font-mono);
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.06em;
}

.head-rssi {
    display: inline-flex;
    align-items: flex-end;
    gap: 2px;
}

.head-rssi i {
    width: 3px;
    border-radius: 1px;
    background: color-mix(in srgb, var(--border-color) 70%, transparent);
    transition: background 0.2s ease;
}

.head-rssi i.is-on {
    background: var(--status-success);
}

.head-rssi.is-weak i.is-on {
    background: #d9a13b;
}

/* 音量控制 */
.head-vol {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    color: var(--text-muted);
    cursor: pointer;
    font-size: 10px;
}

.head-vol .el-icon {
    font-size: 13px;
}

.head-vol em {
    min-width: 26px;
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-style: normal;
    text-align: right;
}

.vol-slider {
    width: 74px;
    height: 3px;
    border-radius: 2px;
    outline: none;
    appearance: none;
    -webkit-appearance: none;
    cursor: pointer;
}

.vol-slider::-webkit-slider-thumb {
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: var(--brand-color);
    box-shadow: 0 0 0 2px var(--input-bg);
    -webkit-appearance: none;
}

.vol-slider::-moz-range-thumb {
    width: 10px;
    height: 10px;
    border: none;
    border-radius: 50%;
    background: var(--brand-color);
}

.vol-slider:focus-visible {
    outline: 2px solid var(--brand-color);
    outline-offset: 2px;
}

.head-state {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    margin-left: auto;
}

.head-state i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--text-muted);
}

.head-state.is-tx {
    color: var(--status-danger, #c14a3d);
    font-weight: 600;
}

.head-state.is-tx i {
    background: var(--status-danger, #c14a3d);
    box-shadow: 0 0 0 3px rgba(193, 74, 61, 0.2);
    animation: live-blink 0.9s ease-in-out infinite;
}

.head-state.is-rx {
    color: var(--status-success);
    font-weight: 600;
}

.head-state.is-rx i {
    background: var(--status-success);
    box-shadow: 0 0 0 3px rgba(47, 143, 99, 0.16);
    animation: live-blink 1.2s ease-in-out infinite;
}

.head-state.is-listen i {
    background: var(--status-success);
}

.head-state.is-tail {
    color: var(--brand-color);
}

.head-state.is-tail i {
    background: var(--brand-color);
}

.head-mic {
    color: var(--text-muted);
    font-size: 10px;
}

.head-mic.is-ready {
    color: var(--status-success);
}

.head-mic.is-denied {
    color: #c47b12;
}

.voice-body {
    display: flex;
    flex: 1;
    min-height: 0;
    gap: 8px;
}

.voice-panel .ptt-btn {
    position: relative;
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 2px;
    min-width: 0;
    height: auto;
    min-height: 96px;
    padding: 10px 12px;
    border-radius: 12px;
    overflow: hidden;
    letter-spacing: 0.04em;
    /* 轻微浮雕感，贴近实体 PTT 按键 */
    background: linear-gradient(180deg, color-mix(in srgb, var(--brand-soft) 80%, var(--input-bg)), var(--input-bg));
    box-shadow: inset 0 1px 0 color-mix(in srgb, #fff 55%, transparent), 0 1px 2px rgba(8, 32, 48, 0.06);
}

.voice-panel .ptt-btn:hover {
    border-color: var(--brand-strong);
}

.voice-panel .ptt-btn:active {
    transform: scale(0.996);
}

.ptt-rings {
    display: none;
}

.ptt-btn.is-talking .ptt-rings {
    position: absolute;
    inset: 0;
    display: block;
    pointer-events: none;
}

.ptt-rings i {
    position: absolute;
    top: 50%;
    left: 50%;
    width: 26px;
    height: 26px;
    margin: -13px 0 0 -13px;
    border: 2px solid rgba(255, 255, 255, 0.55);
    border-radius: 50%;
    animation: ptt-ring 1.8s ease-out infinite;
}

.ptt-rings i:nth-child(2) {
    animation-delay: 0.6s;
}

.ptt-rings i:nth-child(3) {
    animation-delay: 1.2s;
}

@keyframes ptt-ring {
    0% {
        transform: scale(0.6);
        opacity: 0.75;
    }

    100% {
        transform: scale(6);
        opacity: 0;
    }
}

.ptt-line {
    position: relative;
    display: inline-flex;
    align-items: center;
    gap: 6px;
}

.ptt-icon {
    font-size: 18px;
}

.ptt-main {
    font-family: var(--font-mono);
    font-size: 15px;
    font-weight: 700;
}

.ptt-sub {
    position: relative;
    font-size: 10.5px;
    letter-spacing: 0.04em;
    opacity: 0.72;
}

.ptt-wave {
    position: relative;
    display: inline-flex;
    align-items: center;
    gap: 3px;
    height: 14px;
    margin: 3px 0;
}

.ptt-wave i {
    width: 3px;
    height: 100%;
    border-radius: 2px;
    background: currentColor;
    animation: ptt-wave 0.7s ease-in-out infinite alternate;
}

@keyframes ptt-wave {
    from {
        transform: scaleY(0.28);
    }

    to {
        transform: scaleY(1);
    }
}

.voice-side {
    display: flex;
    flex: none;
    flex-direction: column;
    gap: 6px;
    width: 114px;
}

.voice-side .voice-upload-btn,
.voice-side .live-mode {
    box-sizing: border-box;
    width: 100%;
    height: 30px;
    min-height: 30px;
    justify-content: center;
    gap: 6px;
    padding: 0 10px;
    font-size: 12px;
    line-height: 1;
}

.voice-stat {
    margin: 0;
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.02em;
    text-align: center;
    white-space: nowrap;
}

/* ---------- 麦克风诊断面板 ---------- */
.mic-diag {
    display: flex;
    flex-direction: column;
    gap: 8px;
    margin-top: 10px;
    padding: 10px 12px;
    border: 1px dashed var(--border-color);
    border-radius: 8px;
    background: var(--panel-bg);
    font-size: 11px;
    transition: border-color 0.2s ease, box-shadow 0.2s ease;
}

.mic-diag.is-talking {
    border-color: var(--brand-color);
    box-shadow: 0 0 0 2px color-mix(in srgb, var(--brand-color) 28%, transparent);
}

.mic-diag.has-error {
    border-color: var(--status-danger);
}

.mic-diag > header {
    display: flex;
    align-items: center;
    justify-content: space-between;
}

.mic-diag > header strong {
    font-size: 11px;
    letter-spacing: 0.05em;
    color: var(--text-sub);
}

.mic-diag-actions {
    display: inline-flex;
    align-items: center;
    gap: 4px;
}

.mic-diag-close {
    width: 18px;
    height: 18px;
    border: 0;
    border-radius: 50%;
    background: transparent;
    color: var(--text-muted);
    cursor: pointer;
    font-size: 11px;
    line-height: 1;
    transition: background 0.16s ease, color 0.16s ease;
}

.mic-diag-close:hover {
    background: color-mix(in srgb, var(--border-color) 40%, transparent);
    color: var(--text-main);
}

.mic-diag-btn {
    height: 22px;
    padding: 0 8px;
    border: 1px solid var(--brand-color);
    border-radius: 11px;
    background: var(--brand-soft);
    color: var(--brand-color);
    cursor: pointer;
    font-size: 10px;
    line-height: 1;
    transition: background 0.16s ease, color 0.16s ease;
}

.mic-diag-btn:hover:not(:disabled) {
    background: var(--brand-color);
    color: var(--text-on-brand);
}

.mic-diag-btn:disabled {
    opacity: 0.5;
    cursor: default;
}

.mic-diag-list {
    display: grid;
    grid-template-columns: auto 1fr;
    gap: 2px 8px;
    margin: 0;
}

.mic-diag-list > div {
    display: contents;
}

.mic-diag-list dt {
    color: var(--text-muted);
    font-size: 10px;
    white-space: nowrap;
}

.mic-diag-list dd {
    margin: 0;
    color: var(--text-main);
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.01em;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.mic-diag-list dd.ok {
    color: var(--status-success, #2f8f63);
}

.mic-diag-list dd.bad {
    color: var(--status-danger, #c14a3d);
}

.mic-diag-list dd.wait {
    color: var(--status-warning, #c47b12);
}

.mic-diag-list .mic-level {
    display: inline-flex;
    align-items: center;
    gap: 6px;
}

.mic-level-bar {
    display: inline-block;
    width: 60px;
    height: 6px;
    border: 1px solid var(--border-color);
    border-radius: 3px;
    background: color-mix(in srgb, var(--border-color) 35%, transparent);
    overflow: hidden;
    flex: none;
}

.mic-level-bar > span {
    display: block;
    height: 100%;
    background: linear-gradient(90deg, var(--status-success, #2f8f63), var(--brand-color));
    transition: width 0.08s linear;
}

.mic-diag-msg {
    margin: 0;
    padding: 6px 8px;
    border-radius: 6px;
    background: color-mix(in srgb, var(--status-danger, #c14a3d) 10%, transparent);
    color: var(--status-danger, #c14a3d);
    font-size: 10px;
    line-height: 1.4;
    word-break: break-all;
}

.voice-upload-btn {
    display: inline-flex;
    height: 30px;
    flex: none;
    align-items: center;
    gap: 6px;
    padding: 0 10px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--input-bg);
    color: var(--text-sub);
    cursor: pointer;
    font-size: 12px;
    letter-spacing: 0.02em;
    white-space: nowrap;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.voice-upload-btn .el-icon {
    font-size: 14px;
}

.voice-upload-btn:hover {
    border-color: var(--brand-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.live-mode {
    display: inline-flex;
    height: 30px;
    flex: none;
    align-items: center;
    gap: 6px;
    padding: 0 10px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--input-bg);
    color: var(--text-sub);
    font-size: 12px;
    line-height: 1;
    white-space: nowrap;
    cursor: pointer;
    user-select: none;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.live-mode:hover:not(:disabled) {
    border-color: color-mix(in srgb, var(--brand-color) 55%, var(--border-color));
    color: var(--text-main);
}

.live-mode:focus-visible {
    outline: 2px solid var(--brand-color);
    outline-offset: 2px;
}

.live-mode:disabled {
    cursor: not-allowed;
    opacity: 0.55;
}

.live-mode i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--text-muted);
    transition: background 0.16s ease, box-shadow 0.16s ease;
}

.live-mode.is-on {
    border-color: var(--brand-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.live-mode.is-on i {
    background: var(--status-success);
    box-shadow: 0 0 0 3px rgba(47, 211, 106, 0.18);
    animation: live-blink 1.6s ease-in-out infinite;
}

.sim-btn {
    display: inline-flex;
    height: 32px;
    flex: none;
    align-items: center;
    gap: 5px;
    padding: 0 12px;
    border: 1px dashed var(--border-color);
    border-radius: var(--radius);
    background: var(--input-bg);
    color: var(--text-sub);
    cursor: pointer;
    font-size: 12px;
    letter-spacing: 0.02em;
    white-space: nowrap;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.sim-btn .el-icon {
    font-size: 14px;
}

.sim-btn:hover {
    border-color: var(--status-warning, #c47b12);
    background: rgba(196, 123, 18, 0.1);
    color: var(--status-warning, #c47b12);
}

@keyframes live-blink {
    0%,
    100% {
        opacity: 1;
    }

    50% {
        opacity: 0.35;
    }
}

.ptt-btn {
    display: inline-flex;
    height: 32px;
    flex: none;
    align-items: center;
    gap: 6px;
    padding: 0 14px;
    border: 1px solid var(--brand-color);
    border-radius: var(--radius);
    background: var(--brand-soft);
    color: var(--brand-color);
    cursor: pointer;
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.04em;
    white-space: nowrap;
    touch-action: none;
    user-select: none;
    transition: background 0.16s ease, border-color 0.16s ease, color 0.16s ease, box-shadow 0.16s ease;
}

.ptt-btn .el-icon {
    font-size: 16px;
}

.ptt-btn:hover {
    border-color: var(--brand-strong);
    color: var(--brand-strong);
}

.ptt-btn.is-talking,
.ptt-btn.is-talking:hover {
    border-color: rgba(193, 74, 61, 0.55);
    background: linear-gradient(180deg, rgba(208, 87, 74, 0.60), rgba(184, 67, 58, 0.72));
    color: #fff;
    box-shadow: 0 0 0 4px rgba(193, 74, 61, 0.14), inset 0 1px 0 rgba(255, 255, 255, 0.22);
}

.ptt-btn.is-talking .el-icon {
    animation: ptt-pulse 1s ease-out infinite;
}

.location-btn {
    display: inline-flex;
    height: 32px;
    flex: none;
    align-items: center;
    gap: 5px;
    padding: 0 14px;
    border: 1px solid var(--brand-color);
    border-radius: var(--radius);
    background: var(--brand-color);
    color: var(--text-on-brand);
    cursor: pointer;
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.04em;
    white-space: nowrap;
    transition: background 0.16s ease, border-color 0.16s ease, box-shadow 0.16s ease;
}

.location-btn .el-icon {
    font-size: 14px;
}

.location-btn:hover {
    border-color: var(--brand-strong);
    background: var(--brand-strong);
    box-shadow: 0 4px 12px var(--brand-glow);
}

.location-btn:active {
    transform: translateY(1px);
}

@keyframes ptt-pulse {
    0%,
    100% {
        transform: scale(1);
    }

    50% {
        transform: scale(1.18);
    }
}

.composer-count {
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 11px;
    opacity: 0.8;
}

.send-btn {
    height: 30px;
    margin-left: 4px;
    padding: 0 18px;
    border-radius: 8px;
    font-size: 12px;
}

/* ========== 实时对讲：全屏阻断 ========== */
.intercom-overlay {
    position: fixed;
    inset: 0;
    z-index: 99999;
    display: grid;
    padding: 24px;
    background: rgba(4, 14, 24, 0.62);
    backdrop-filter: blur(8px);
    cursor: not-allowed;
    place-items: center;
}

dialog.intercom-overlay:not([open]) { display: none; }
dialog.intercom-overlay { box-sizing: border-box; border: 0; width: 100%; height: 100%; max-width: none; max-height: none; margin: 0; color: inherit; }
.transfer-state, .station-state { display: flex; align-items: center; gap: 12px; padding: 7px 12px; font-size: 13px; background: var(--bg-color, #edf5fa); }
.transfer-state span { flex: 1; overflow: hidden; white-space: nowrap; text-overflow: ellipsis; }
.transfer-state progress { width: 35%; accent-color: var(--brand-color); }
.station-state { color: var(--warning-color, #ba6200); }
.intercom-card {
    width: min(420px, 100%);
    padding: 24px 28px 20px;
    border: 1px solid var(--brand-color);
    border-radius: 16px;
    background: var(--panel-bg);
    box-shadow: 0 24px 70px rgba(0, 0, 0, 0.42), inset 0 0 0 1px var(--brand-soft);
    text-align: center;
    animation: intercom-in 0.24s ease-out;
}

.intercom-kicker {
    margin: 0 0 16px;
}

.intercom-live {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    padding: 3px 10px;
    border: 1px solid var(--status-danger);
    border-radius: 999px;
    color: var(--status-danger);
    font-size: 11px;
    letter-spacing: 0.08em;
}

.intercom-live i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--status-danger);
    animation: live-blink 1s ease-in-out infinite;
}

.intercom-ident {
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 12px;
    text-align: left;
}

.intercom-code {
    display: grid;
    width: 42px;
    height: 42px;
    flex: none;
    border-radius: 12px;
    background: linear-gradient(150deg, var(--brand-color), var(--brand-strong));
    color: var(--text-on-brand);
    font-family: var(--font-mono);
    font-size: 14px;
    font-weight: 700;
    place-items: center;
}

.intercom-name {
    display: flex;
    flex-direction: column;
    gap: 3px;
}

.intercom-name strong {
    color: var(--text-main);
    font-size: 15px;
}

.intercom-name small {
    color: var(--text-muted);
    font-size: 11px;
}

.intercom-wave {
    display: flex;
    height: 56px;
    align-items: center;
    justify-content: center;
    gap: 3px;
    margin: 20px 0 10px;
}

.intercom-wave i {
    width: 4px;
    height: 100%;
    border-radius: 2px;
    background: linear-gradient(180deg, var(--brand-color), var(--brand-strong));
    transform: scaleY(0.2);
    animation: intercom-wave 1s ease-in-out infinite;
}

.intercom-timer {
    margin: 0;
    color: var(--brand-strong);
    font-family: var(--font-mono);
    font-size: 22px;
    font-weight: 700;
    letter-spacing: 0.08em;
}

.intercom-hint {
    margin: 8px 0 0;
    color: var(--text-muted);
    font-size: 12px;
}

.intercom-fade-enter-active,
.intercom-fade-leave-active {
    transition: opacity 0.2s ease;
}

.intercom-fade-enter-from,
.intercom-fade-leave-to {
    opacity: 0;
}

@keyframes intercom-wave {
    0%,
    100% {
        opacity: 0.55;
        transform: scaleY(0.16);
    }

    50% {
        opacity: 1;
        transform: scaleY(1);
    }
}

@keyframes intercom-in {
    from {
        opacity: 0;
        transform: translateY(10px) scale(0.98);
    }

    to {
        opacity: 1;
        transform: translateY(0) scale(1);
    }
}
</style>
