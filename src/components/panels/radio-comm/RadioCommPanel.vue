<template>
    <section class="radio-comm">
        <!-- 卡片标题行 -->
        <header class="chat-header">
            <div class="chat-ident">
                <span class="conn-dot"></span>
                <div class="chat-titles">
                    <strong>电台通讯</strong>
                    <small>群组通信 · 在线 {{ onlineRadios.length }}/{{ radios.length }}</small>
                </div>
            </div>

            <div class="chat-meta">
                <el-popover placement="bottom-end" :width="292" trigger="click" popper-class="radio-switch-popper">
                    <template #reference>
                        <button type="button" class="radio-switch" aria-label="查看通信电台">
                            <el-icon><List /></el-icon>
                            <span>通信电台</span>
                            <em>{{ onlineRadios.length }}/{{ radios.length }} 在线</em>
                        </button>
                    </template>

                    <div class="radio-switch-list">
                        <p class="radio-switch-title">通信电台 · 点击可 @ 呼叫</p>
                        <button v-for="radio in radios" :key="radio.id" type="button" class="radio-switch-item"
                            @click="mentionRadio(radio)">
                            <span class="radio-code">{{ radio.code }}</span>
                            <span class="radio-info">
                                <strong>{{ radio.name }} <em>{{ radio.model }}</em></strong>
                                <small>
                                    <i :class="radio.status"></i>
                                    {{ radio.status === 'online' ? '在线' : '离线' }} · 最后在线 {{ radio.lastOnline }}
                                </small>
                            </span>
                            <span class="radio-mention-tip">@</span>
                        </button>
                        <button type="button" class="radio-switch-item is-all" @click="mentionAll">
                            <span class="radio-code radio-code-all">ALL</span>
                            <span class="radio-info">
                                <strong>所有电台</strong>
                                <small>向全部在线电台群发呼叫</small>
                            </span>
                            <span class="radio-mention-tip">@</span>
                        </button>
                    </div>
                </el-popover>

                <span class="mode-chip"><i></i>工作状态 {{ profile.workStatus }}</span>
                <span class="meta-chip">电台 IP {{ profile.localIp }}</span>
                <span class="meta-chip">电台 ID {{ profile.localId }}</span>


            </div>
        </header>

        <!-- 多选条：消息区顶部 -->
        <div v-if="selectMode" class="multi-bar">
            <span class="multi-count">多选模式 · 已选 {{ selectedIds.length }} 条</span>
            <div class="multi-actions">

                <button type="button" class="multi-btn is-danger" :disabled="!selectedIds.length" @click="deleteSelected">
                    删除
                </button>
                <button type="button" class="multi-btn" @click="exitSelect">取消</button>
            </div>
        </div>

        <div class="record-filters" role="search"
            aria-label="筛选通讯消息">
            <el-date-picker v-model="timeRange" type="datetimerange" format="MM-DD HH:mm:ss"
                start-placeholder="开始时间" end-placeholder="结束时间" range-separator="至" />
            <el-select v-model="stationQuery" filterable placeholder="全部电台" aria-label="电台">
                <el-option label="全部电台" value="" />
                <el-option v-for="radio in filterRadios" :key="radio.id"
                    :label="radio.name" :value="radio.name" />
            </el-select>
            <el-select v-model="recordType" placeholder="全部类型" aria-label="消息类型">
                <el-option label="全部类型" value="" />
                <el-option v-for="(label, value) in recordTypes" :key="value" :label="label" :value="value" />
            </el-select>
            <el-select v-model="direction" placeholder="全部方向" aria-label="收发方向">
                <el-option label="全部方向" value="" />
                <el-option label="发送至" value="self" />
                <el-option label="接收到" value="radio" />
            </el-select>
            <button type="button" class="filter-back"
                :title="mode === 'history' ? '清空历史筛选并返回实时推送列表' : '查询全部历史通讯记录'"
                @click="toggleMode">
                <el-icon>
                    <Back v-if="mode === 'history'" />
                    <Clock v-else />
                </el-icon>
                <span>{{ mode === 'history' ? '返回实时' : '历史通讯' }}</span>
            </button>
        </div>
        <!-- 消息区 -->
        <div class="chat-body" ref="chatBodyRef">
            <el-table ref="tableRef" :data="visibleMessages" height="100%" border class="records-table"
                :row-class-name="rowClassName" :empty-text="mode === 'history' ? (historyLoading ? '正在查询历史记录…' : '暂无匹配记录') : '暂无匹配记录'"
                @row-click="handleRowClick">
                <el-table-column label="状态" width="74" align="center">
                    <template #default="{ row }">
                        <span v-if="row.isNew" class="new-flag"><i aria-hidden="true"></i>NEW</span>
                    </template>
                </el-table-column>

                <el-table-column label="时间" width="172" class-name="time-cell">
                    <template #default="{ row }">{{ formatTime(row) }}</template>
                </el-table-column>

                <el-table-column label="方向" width="80">
                    <template #default="{ row }">
                        <span class="dir-cell" :class="row.from === 'self' ? 'is-send' : 'is-recv'">
                            <svg class="dir-icon" viewBox="0 0 16 16" width="11" height="11" aria-hidden="true">
                                <path v-if="row.from === 'self'" d="M3 8h10M9 4l4 4-4 4" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>
                                <path v-else d="M13 8H3M7 4l-4 4 4 4" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>
                            </svg>
                            {{ row.from === 'self' ? '发送' : '接收' }}
                        </span>
                    </template>
                </el-table-column>

                <el-table-column label="对方电台" width="100">
                    <template #default="{ row }">
                        <span v-if="row.from === 'self' || row.msgNo?.startsWith('ATT-') || row.msgNo?.startsWith('PTT-')">{{ peerLabel(row) }}</span>
                        <button v-else type="button" class="station"
                            @click.stop="openStationCard(row)">{{ peerLabel(row) }}</button>
                    </template>
                </el-table-column>

                <el-table-column label="类型" width="108">
                    <template #default="{ row }">
                        <span class="type-cell" :class="'is-' + row.type">
                            <svg class="type-icon" viewBox="0 0 16 16" width="13" height="13" aria-hidden="true">
                                <!-- text -->
                                <path v-if="row.type === 'text'" d="M3 4h10M3 8h10M3 12h6" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round"/>
                                <!-- audio: 麦克风 + 声波 -->
                                <g v-if="row.type === 'audio'" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round">
                                    <rect x="6" y="2.5" width="4" height="9" rx="2" fill="currentColor" stroke="none"/>
                                    <path d="M4 6.5a4 4 0 0 0 8 0M8 11v2M6 13h4"/>
                                </g>
                                <!-- image -->
                                <g v-if="row.type === 'image'" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round">
                                    <rect x="2.5" y="3" width="11" height="10" rx="1.2"/>
                                    <circle cx="6" cy="6.2" r="1.4"/>
                                    <path d="M2.5 11l3-3 3 3 2.5-2.5 2 2.5"/>
                                </g>
                                <!-- video -->
                                <g v-if="row.type === 'video'" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round">
                                    <rect x="2" y="4" width="10" height="8" rx="1.2"/>
                                    <path d="M12 6.5l2.5-1.5v6L12 9.5z" fill="currentColor" stroke="none"/>
                                </g>
                                <!-- location -->
                                <g v-if="row.type === 'location'" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round" stroke-linecap="round">
                                    <path d="M8 1C4.7 1 2 3.6 2 6.7 2 10.3 8 15 8 15s6-4.7 6-8.3C14 3.6 11.3 1 8 1z"/>
                                    <circle cx="8" cy="6.7" r="2"/>
                                </g>
                                <!-- file -->
                                <g v-if="row.type === 'file'" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round">
                                    <path d="M3 2h7l3 3v9H3z"/>
                                    <path d="M10 2v3h3"/>
                                </g>
                            </svg>
                            {{ recordTypes[row.type] || row.type }}
                        </span>
                    </template>
                </el-table-column>

                <el-table-column label="通信内容" min-width="180">
                    <template #default="{ row }">
                        <span v-if="selectMode" class="select-mark">{{ selectedIds.includes(row.id) ? '☑' : '☐' }}</span>
                        <span v-if="row.favorited" class="fav-mark" aria-label="已收藏">★</span>
                        <!-- 语音：内嵌播放器（进度可拖拽、音量联动） -->
                        <template v-if="row.type === 'audio'">
                            <span v-if="row.content === '实时话音（中断）'">中断</span>
                            <VoiceMessagePlayer :recorded="row.msgNo?.startsWith('PTT-')" :src="row.src" :duration="row.duration" :size="row.size"
                                :mime="row.mime || ''" @play="clearNew(row)" />
                        </template>
                        <template v-else-if="row.msgNo?.startsWith('ATT-')">
                            <el-button v-if="!selectMode" link type="primary" @click.stop="clearNew(row); openAttachment(row, true)">下载</el-button>
                            <span :title="row.content">{{ row.content }}</span>
                            <span v-if="row.duration" class="media-meta"> · {{ row.duration }}</span>
                            <span class="media-meta"> · {{ row.size }}</span>
                        </template>
                        <!-- 图片：名称 + 大小 -->
                        <template v-else-if="row.type === 'image'">
                            <span>{{ messageSummary(row) }}</span>
                            <span v-if="row.size" class="media-meta">· {{ row.size }}</span>
                        </template>
                        <!-- 视频：名称 + 时长 + 大小 -->
                        <template v-else-if="row.type === 'video'">
                            <span>{{ messageSummary(row) }}</span>
                            <span v-if="row.duration" class="media-meta">· {{ row.duration }}</span>
                            <span v-if="row.size" class="media-meta">· {{ row.size }}</span>
                        </template>
                        <!-- 位置：名称 · 经纬度 · 精度 -->
                        <template v-else-if="row.type === 'location'">
                            <span v-if="row.area" class="location-name">{{ row.area }}</span>
                            <span v-if="row.area && (row.lng || row.lat)" class="media-meta">·</span>
                            <span v-if="row.lng || row.lat" class="location-coord">{{ row.lng || '—' }}, {{ row.lat || '—' }}</span>
                            <span v-if="row.accuracy" class="media-meta">· {{ row.accuracy }}</span>
                        </template>
                        <template v-else>{{ messageSummary(row) }}</template>
                    </template>
                </el-table-column>
            </el-table>

            <div v-if="loadingOlder" class="history-state">
                <span>
                    <el-icon class="is-loading"><Loading /></el-icon> 正在加载历史消息
                </span>
            </div>

            <transition name="unread-fade">
                <button v-if="unread > 0" type="button" class="unread-pill" @click="jumpToLatest">
                    {{ unread }} 条新消息 <el-icon><ArrowDown /></el-icon>
                </button>
            </transition>
        </div>

        <!-- 输入区 -->
        <RadioComposer ref="composerRef" :radios="radios" @send="handleSend" @media="handleMedia"
            @action="handleTool" @incoming-call="handleIncomingCall" @incoming-call-complete="handleIncomingCallComplete" />
        <!-- PCM 话音对讲引擎：UI 已收拢到输入区底部通联栏，此处仅保留连接与报文收发 -->
        <div class="voice-engine" aria-hidden="true">
            <VoiceCall ref="voice" @text="receiveText" />
        </div>

        <!-- 放大阅读 -->
        <el-dialog v-model="zoomVisible" width="560px" align-center class="zoom-dialog" :show-close="false">
            <template #header>
                <div class="zoom-head">
                    <div class="zoom-ident">
                        <strong>{{ zoomMessage ? messageAuthor(zoomMessage) : '' }}</strong>
                        <span class="zoom-time">{{ zoomMessage?.time }}</span>
                        <span class="zoom-state">{{ recordTypes[zoomMessage?.type] }}</span>
                    </div>
                    <button type="button" class="zoom-close" aria-label="关闭放大阅读" @click="zoomVisible = false">
                        <el-icon><Close /></el-icon>
                    </button>
                </div>
            </template>

            <div v-if="zoomMessage" class="zoom-body">
                <p v-if="zoomMessage.quote" class="zoom-text">{{ zoomMessage.quote.name }}：{{ zoomMessage.quote.content }}</p>
                <p class="zoom-text">{{ messageCopyText(zoomMessage) }}</p>
            </div>

            <template #footer>
                <div class="zoom-foot">
                    <span class="zoom-hint">ESC 关闭 · 无需回复 · {{ zoomMessage?.time }}</span>
                    <div class="zoom-actions">
                        <button type="button" class="zoom-action" @click="copyZoom">
                            <el-icon><DocumentCopy /></el-icon>
                            <span>复制内容</span>
                        </button>
                    </div>
                </div>
            </template>
        </el-dialog>

        <!-- 媒体灯箱 -->
        <RadioLightbox v-if="mediaMessage" :message="mediaMessage" @close="mediaMessage = null" />

        <!-- 电台信息卡 -->
        <RadioStationCard v-if="stationCard" :radio="stationCard" @close="stationCard = null"
            @call="callStation" />
    </section>
</template>

<script setup>
import dayjs from 'dayjs'
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, watch } from 'vue'
import { ElMessage, ElMessageBox } from 'element-plus'
import {
    ArrowDown, Back, ChatLineSquare, Clock, Close, Delete, DocumentCopy, List, Loading, Select,
} from '@element-plus/icons-vue'
import VoiceCall from './VoiceCall.vue'
import RadioComposer from './RadioComposer.vue'
import RadioLightbox from './RadioLightbox.vue'
import RadioStationCard from './RadioStationCard.vue'
import VoiceMessagePlayer from './VoiceMessagePlayer.vue'
import { renderSimulatedSpeech } from '@/utils/simulatedVoice.js'
import {
    CHAT_PROFILE, MENTION_ALL, mapMessage, messageCopyText, quoteSummary, useRadioChat,
} from '@/composables/useRadioChat.js'
import { useMapFocus } from '@/composables/useMapFocus.js'
import { useRadioHighlight } from '@/composables/useRadioHighlight.js'
import { socket } from '@/utils/socket'
import { buildRadioSocketUrl } from '@/api/config'
import { pageMessages, sendRadioData } from '@/api/radioComm'
import { getToken } from '@/utils/authToken'
import { voiceDevice } from '@/utils/voiceDevice'
import { request, toErrorMessage, uploadAttachment, fetchAttachment } from '@/api/http'

const { focusMessageLocation, clearMessageLocation } = useMapFocus()
const { highlightRadio } = useRadioHighlight()

const profile = CHAT_PROFILE
const {
    radios, messages, hasMore, loadingOlder, unread, onlineRadios,
    receiveText, receiveCall, receiveMessage, sendMessage, sendMedia, recordIncomingCall, loadOlder, removeMessage, removeMessages, toggleFavorite,
    favoriteMany, markAllRead, increaseUnread, markRead, init, appendMessage,
} = useRadioChat()

const scrollEl = ref(null)
const tableRef = ref(null)
const chatBodyRef = ref(null)
const composerRef = ref(null)
const voice = ref(null)



// 时间显示格式暂固定为年月日时分秒
const timeFormat = ref('YYYY-MM-DD HH:mm:ss')
function formatTime(message) {
    return message.timestamp ? dayjs(message.timestamp).format(timeFormat.value) : message.time
}
function messageSummary(message) {
    if (message.type === 'location') return message.area || '位置'
    if (message.type === 'image' || message.type === 'video') {
        const path = message.src && !/^(blob:|data:)/.test(message.src) && message.src.split(/[?#]/)[0]
        const name = path && path.split('/').pop()
        return name || message.caption || recordTypes[message.type]
    }
    return message.content
}

function rowClassName({ row }) {
    if (selectedIds.value.includes(row.id)) return 'is-selected'
    return row.id === activeMessageId.value ? 'is-active' : ''
}
function handleRowClick(row) {
    if (selectMode.value) {
        toggleSelect(row.id)
        return
    }
    clearNew(row)
    // 点击记录高亮该行；返回实时列表时统一清除
    activeMessageId.value = row.id
    // 位置类报文：直接在网络拓扑地图上定位
    if (row.type === 'location') {
        const longitude = parseCoordinate(row.lng, 'W')
        const latitude = parseCoordinate(row.lat, 'S')
        if (longitude !== null && latitude !== null) {
            focusMessageLocation({ longitude, latitude, name: row.area || '位置上报' })
            return
        }
    }
    // 点击其他通讯内容：取消上一条位置报文的定位与高亮
    clearMessageLocation()
    openDetail(row)
}

// “122.1°E / 30.6°N” → 数值，西经/南纬取负
function parseCoordinate(text, negativeMark) {
    if (text === undefined || text === null) return null
    const value = parseFloat(String(text).replace(/[^\d.-]/g, ''))
    if (!Number.isFinite(value)) return null
    return String(text).toUpperCase().includes(negativeMark) ? -value : value
}
// 已读：清除未读状态并同步后端（历史查询结果不在实时列表里，也需按服务端 id 标记）
function clearNew(message) {
    if (!message) return
    message.isNew = false
    if (message.id !== undefined) markRead(message.id)
}

// 未开实时模式时，其他电台的呼叫仅入列，不阻断当前操作；记录同步落库
async function handleIncomingCall(payload) {
    try {
        await recordIncomingCall(payload)
    } catch (error) {
        // 后端不可用时保留本地记录，避免通话从列表丢失
        receiveCall(payload)
    }
}

// 实时模式全屏接听结束后，把通话记录落库并用已渲染好的 simulated WAV 回放
async function handleIncomingCallComplete({ code, name, duration, src, size, mime } = {}) {
    if (!src) return
    const payload = { code, name, duration, src, size, mime }
    try {
        await recordIncomingCall({ ...payload, content: 'PCM 话音 · 实时接收' })
        ElMessage.success('对讲已结束，可在通讯列表中回放')
    } catch (error) {
        receiveCall(payload).content = 'PCM 话音 · 实时接收'
        ElMessage.warning('对讲已结束，通话记录暂未同步到服务器')
    }
}
function peerLabel(message) {
    if (message.msgNo?.startsWith('ATT-')) return '公共组'
    if (message.msgNo?.startsWith('PTT-')) return '公共对讲组'
    if (message.from !== 'self') return message.name || '—'
    return message.mentions?.map(name => name.replace(/^@/, '')).join('、') || '所有电台'
}
const recordTypes = { text: '报文', image: '图片', video: '视频', audio: '语音', location: '位置', file: '文件' }

/** 电台下拉：本台不是通讯对方，排除 */
const filterRadios = computed(() => radios.value.filter(radio => radio.name !== '本台'))

// 实时 / 历史两种模式，筛选条件各自独立记忆，互不影响
const mode = ref('realtime')
const filtersByMode = {
    realtime: reactive({ station: '', type: '', timeRange: null, direction: '' }),
    history: reactive({ station: '', type: '', timeRange: null, direction: '' }),
}
const activeFilters = computed(() => filtersByMode[mode.value])

const stationQuery = computed({
    get: () => activeFilters.value.station,
    set: value => { activeFilters.value.station = value },
})
const recordType = computed({
    get: () => activeFilters.value.type,
    set: value => { activeFilters.value.type = value },
})
const timeRange = computed({
    get: () => activeFilters.value.timeRange,
    set: value => { activeFilters.value.timeRange = value },
})
const direction = computed({
    get: () => activeFilters.value.direction,
    set: value => { activeFilters.value.direction = value },
})

const PAGE_SIZE = 50
const historyMessages = ref([])
const historyLoading = ref(false)
const historyHasMore = ref(false)
const historyPage = ref(1)
const activeMessageId = ref(null)

// 实时模式：条件只作用于内存中的实时列表，不请求后端
const realtimeMessages = computed(() => {
    const filters = filtersByMode.realtime
    const keyword = (filters.station || '').trim().toLowerCase()
    return messages.value.filter(item => {
        if (item.type === 'system' || item.type === 'date') return false
        if (keyword && !peerLabel(item).toLowerCase().includes(keyword)) return false
        if (filters.type && item.type !== filters.type) return false
        if (filters.direction && item.from !== filters.direction) return false
        if (filters.timeRange && !(item.timestamp >= +filters.timeRange[0] && item.timestamp < +filters.timeRange[1] + 1000)) return false
        return true
    })
})

const visibleMessages = computed(() => (mode.value === 'history' ? historyMessages.value : realtimeMessages.value))

let historyTimer = null
let switchingMode = false

// 只有历史模式下改条件才查后端；实时模式仅本地过滤
watch([stationQuery, recordType, timeRange, direction], () => {
    if (switchingMode || mode.value !== 'history') return
    clearTimeout(historyTimer)
    activeMessageId.value = null
    clearMessageLocation()
    historyTimer = setTimeout(() => loadHistory(1), 300)
})

/** 后端查询历史通讯记录（按当前筛选条件，滚动到顶部继续加载更早记录） */
async function loadHistory(page = 1, { prepend = false } = {}) {
    historyLoading.value = true
    try {
        const params = { pageNum: page, pageSize: PAGE_SIZE }
        const peer = (stationQuery.value || '').trim()
        if (peer) params.peerName = peer
        if (recordType.value) params.msgType = recordType.value
        if (direction.value) params.direction = direction.value === 'self' ? 'send' : 'receive'
        if (timeRange.value) {
            params.startTime = dayjs(timeRange.value[0]).format('YYYY-MM-DD HH:mm:ss')
            params.endTime = dayjs(timeRange.value[1]).format('YYYY-MM-DD HH:mm:ss')
        }
        const data = await pageMessages(params)
        const rows = (data?.records || []).map(item => mapMessage(item, radios.value)).reverse()
        historyMessages.value = prepend ? [...rows, ...historyMessages.value] : rows
        historyPage.value = page
        historyHasMore.value = page < Number(data?.pages || 0)
        if (!prepend) {
            await nextTick()
            scrollToBottom()
        }
    } catch (error) {
        if (!prepend) historyMessages.value = []
        ElMessage.error(toErrorMessage(error, '历史通讯记录查询失败'))
    } finally {
        historyLoading.value = false
    }
}

/** 切换实时 / 历史模式；两套筛选条件各自保留，互不清空 */
async function toggleMode() {
    clearTimeout(historyTimer)
    activeMessageId.value = null
    clearMessageLocation()
    if (mode.value === 'realtime') {
        switchingMode = true
        mode.value = 'history'
        historyMessages.value = []
        historyPage.value = 1
        historyHasMore.value = false
        // 进入历史模式：按历史模式自己的条件查询（首次为空 → 全部历史）
        await loadHistory(1)
        await nextTick()
        switchingMode = false
        return
    }
    mode.value = 'realtime'
    historyMessages.value = []
    await nextTick()
    scrollToBottom()
}

const zoomVisible = ref(false)
const zoomMessage = ref(null)
const selectMode = ref(false)
const selectedIds = ref([])
const mediaMessage = ref(null)
const stationCard = ref(null)

function messageAuthor(message) {
    return message?.from === 'self' ? '我' : (message?.name || '对端电台')
}

// 复制到剪贴板，兼容非安全上下文
async function copyText(text) {
    if (navigator.clipboard?.writeText) {
        try {
            await navigator.clipboard.writeText(text)
            return true
        } catch (error) {
            // 回退到 execCommand
        }
    }
    try {
        const input = document.createElement('textarea')
        input.value = text
        input.style.position = 'fixed'
        input.style.opacity = '0'
        document.body.appendChild(input)
        input.select()
        const copied = document.execCommand('copy')
        document.body.removeChild(input)
        return copied
    } catch (error) {
        return false
    }
}

// ================= 多选 =================
function toggleSelect(id) {
    const index = selectedIds.value.indexOf(id)
    if (index > -1) selectedIds.value.splice(index, 1)
    else selectedIds.value.push(id)
}

function exitSelect() {
    selectMode.value = false
    selectedIds.value = []
}

async function favoriteSelected() {
    if (!selectedIds.value.length) return
    try {
        const count = await favoriteMany(selectedIds.value)
        ElMessage.success(`已收藏 ${count} 条消息`)
        exitSelect()
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '收藏失败'))
    }
}

function deleteSelected() {
    if (!selectedIds.value.length) return
    const count = selectedIds.value.length
    ElMessageBox.confirm(`将删除 ${count} 条消息，删除后不可恢复`, '删除消息', {
        type: 'warning',
        confirmButtonText: '删除',
        cancelButtonText: '取消',
        confirmButtonClass: 'el-button--danger',
    }).then(async () => {
        try {
            await removeMessages([...selectedIds.value])
            exitSelect()
            ElMessage.success(`已删除 ${count} 条消息`)
        } catch (error) {
            ElMessage.error(toErrorMessage(error, '删除失败'))
        }
    }).catch(() => {})
}

// ================= 媒体与信息卡 =================
function releaseAttachment(message) {
    if (message?.attachmentUrl) URL.revokeObjectURL(message.attachmentUrl)
}
watch(mediaMessage, (_, previous) => releaseAttachment(previous))

async function openAttachment(message, download = false) {
    const progress = ElMessage.info({ message: '正在读取附件…', duration: 0 })
    try {
        const blob = await fetchAttachment(message.src)
        if (download || message.type === 'file') {
            const link = document.createElement('a')
            link.href = URL.createObjectURL(blob)
            link.download = message.content
            link.click()
            setTimeout(() => URL.revokeObjectURL(link.href), 30000)
            return
        }
        const ext = message.content.split('.').pop().toLowerCase()
        const mime = { jpg: 'image/jpeg', jpeg: 'image/jpeg', png: 'image/png', gif: 'image/gif',
            webp: 'image/webp', bmp: 'image/bmp', mp4: 'video/mp4', webm: 'video/webm', mov: 'video/quicktime' }[ext]
        const url = URL.createObjectURL(blob.slice(0, blob.size, mime || blob.type))
        mediaMessage.value = { ...message, src: url, attachmentUrl: url }
    } catch (e) {
        ElMessage.error(toErrorMessage(e, '读取附件失败'))
    } finally {
        progress.close()
    }
}

function openDetail(message) {
    if (message.msgNo?.startsWith('ATT-')) return openAttachment(message)
    if (['audio', 'image', 'video'].includes(message.type)) {
        mediaMessage.value = message
    } else {
        zoomMessage.value = message
        zoomVisible.value = true
    }
}

function openStationCard(message) {
    if (selectMode.value) {
        toggleSelect(message.id)
        return
    }
    const radio = radios.value.find(item => item.id === message.radioId)
        || radios.value.find(item => item.code === message.code)
    if (!radio) return
    stationCard.value = radio
}

function callStation(radio) {
    stationCard.value = null
    composerRef.value?.insertMention(radio.name)
    ElMessage.success(`已发起呼叫：${radio.name}`)
}

// ================= 窗口事件 =================

function handleWindowKeydown(event) {
    if (event.key !== 'Escape') return
    stationCard.value = null
    if (selectMode.value) exitSelect()
}

const isNearBottom = () => {
    const el = scrollEl.value
    if (!el) return true
    return el.scrollHeight - el.scrollTop - el.clientHeight < 80
}

const scrollToBottom = () => {
    const el = scrollEl.value
    if (!el) return
    el.scrollTop = el.scrollHeight
}

function jumpToLatest() {
    scrollToBottom()
    markAllRead()
}

// 触顶加载历史消息（实时模式加载更早推送记录 / 筛选模式加载下一页历史查询）
async function handleScroll() {
    const el = scrollEl.value
    if (!el) return
    if (mode.value !== 'history' && isNearBottom()) markAllRead()
    if (el.scrollTop >= 40) return
    if (mode.value === 'history') {
        if (!historyHasMore.value || historyLoading.value) return
        const prevHeight = el.scrollHeight
        const prevTop = el.scrollTop
        await loadHistory(historyPage.value + 1, { prepend: true })
        await nextTick()
        el.scrollTop = el.scrollHeight - prevHeight + prevTop
        return
    }
    if (!hasMore.value || loadingOlder.value) return
    const prevHeight = el.scrollHeight
    const prevTop = el.scrollTop
    await loadOlder()
    await nextTick()
    el.scrollTop = el.scrollHeight - prevHeight + prevTop
}

// 新消息：贴底时自动滚动，翻阅历史时累计未读；筛选历史时不打扰当前结果
watch(() => messages.value.length, async (next, prev) => {
    if (next <= prev) return
    if (mode.value === 'history') return
    const latest = messages.value[next - 1]
    if (latest?.from === 'self') {
        await nextTick()
        scrollToBottom()
        return
    }
    if (isNearBottom()) {
        await nextTick()
        scrollToBottom()
        markAllRead()
    } else {
        increaseUnread()
    }
})

let initialRecords
function joinAttachments() {
    if (socket.isConnected) socket.send({ type: 'attachmentJoin', payload: { token: getToken(), device: voiceDevice() } })
}
function onAttachmentJoined(ok) {
    if (!ok) ElMessage.warning('公共组附件接收未启用，请重新登录并允许本地存储')
}

onMounted(async () => {
    socket.on('open', joinAttachments)
    socket.on('attachmentJoined', onAttachmentJoined)
    socket.on('attachmentSaved', onRecordSaved)
    // === WebSocket 实时推送：ws://<baseUrlWs>/socket（复用 socket 工具的断线重连与心跳） ===
    try { socket.connect(buildRadioSocketUrl()) } catch (_) { /* 连接失败由 socket 工具负责重连 */ }

    joinAttachments()
    await nextTick()
    bindTableScroll()
    window.addEventListener('keydown', handleWindowKeydown)

    // 先加载后端真实数据（电台 + 通讯记录），失败时组件保持空态
    initialRecords = init()
    await initialRecords

    // 数据到位后再贴底，避免用空列表计算滚动位置
    await nextTick()
    requestAnimationFrame(() => {
        scrollToBottom()
        markAllRead()
    })

    // 种子数据中 src 为空的音频记录：渲染 simulated WAV 注入 src，列表里点播放能听到
    try {
        await Promise.all(
            messages.value
                .filter(m => m.type === 'audio' && !m.src && !m.msgNo?.startsWith('PTT-'))
                .map(async m => {
                    const secs = typeof m.duration === 'number'
                        ? m.duration
                        : String(m.duration || '00:08').split(':').reduce((t, p) => t * 60 + Number(p || 0), 0) || 8
                    const blob = await renderSimulatedSpeech(secs)
                    m.src = URL.createObjectURL(blob)
                    m.size = m.size || `${(blob.size / 1024).toFixed(0)} KB`
                    m.mime = 'audio/wav'
                }),
        )

    } catch (_) { /* 预渲染失败就让 src 留空 */ }

    const handleRemoteMessage = (payload) => {
        if (!payload?.code) return
        // 接收消息只入列，不主动定位或移动地图；用户点击位置报文时再由 handleRowClick 触发定位
        // 但拓扑图上要按“▲ 发射中”标出是哪个电台正在发信
        highlightRadio({ code: payload.code, type: payload.type === 'audio' ? 'call' : 'message' })
        // 按 type 分发：audio 走 receiveCall，其它类型统一走 receiveMessage
        if (payload.type === 'audio') {
            receiveCall(payload)
            // C++ 桥接上传的本地 wav 自带可播放音频源：尝试自动播放，被浏览器策略拦截时仍可点列表播放
            if (payload.autoPlay && payload.src) {
                const audio = new Audio(payload.src)
                const result = audio.play()
                if (result?.catch) result.catch(() => {})
            }
            return
        }
        receiveMessage(payload)
    }
    socket.on('voiceSaved', onRecordSaved)
    socket.on('radioComm', handleRemoteMessage)
    window.__radioCommHandler = handleRemoteMessage

    // 后台触发来电：POST /demo/incoming-call -> 广播 radioCall
    const handleBackendCall = (payload) => {
        // 来电即对方正在发话，拓扑图上同样显示“▲ 发射中”
        if (payload?.code) highlightRadio({ code: payload.code, type: 'call' })
        composerRef.value?.receiveIncomingCall(payload)
    }
    socket.on('radioCall', handleBackendCall)
    window.__radioCallHandler = handleBackendCall


})

async function onRecordSaved({ id }) {
    if (!/^\d+$/.test(id)) return
    try {
        await initialRecords
        const item = await request({ url: '/messages/' + id })
        appendMessage(mapMessage(item, radios.value))
        if (mode.value === 'history') await loadHistory(1)
    } catch (e) {
        ElMessage.warning(toErrorMessage(e, '读取通讯记录失败'))
    }
}

onBeforeUnmount(() => {
    socket.off('open', joinAttachments)
    socket.off('attachmentJoined', onAttachmentJoined)
    socket.off('attachmentSaved', onRecordSaved)
    if (socket.isConnected) socket.send({ type: 'attachmentLeave', payload: {} })
    releaseAttachment(mediaMessage.value)
    socket.off('voiceSaved', onRecordSaved)
    scrollEl.value?.removeEventListener?.('scroll', handleScroll)
    if (window.__radioCommHandler) { socket.off('radioComm', window.__radioCommHandler); window.__radioCommHandler = null }
    if (window.__radioCallHandler) { socket.off('radioCall', window.__radioCallHandler); window.__radioCallHandler = null }
    window.removeEventListener('keydown', handleWindowKeydown)
    clearTimeout(historyTimer)
})

// el-table 的滚动容器在组件内部，挂载后接管滚动事件
function bindTableScroll() {
    const wrap = tableRef.value?.$el?.querySelector('.el-scrollbar__wrap')
    if (!wrap) return
    scrollEl.value?.removeEventListener?.('scroll', handleScroll)
    scrollEl.value = wrap
    wrap.addEventListener('scroll', handleScroll, { passive: true })
}

// ================= 发送 =================
async function handleSend(payload) {
    let message = null
    try {
        message = await sendMessage(payload?.content, payload?.quote)
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '消息发送失败'))
        return
    }
    if (!message) return
    // 同步下发电台硬件桥接：POST /radio/data → C++ 桥接 9100 → FPGA
    try {
        await sendRadioData({ text: message.content })
    } catch (error) {
        console.warn('[radio] 电台数据下发失败', error)
        ElMessage.warning(`消息已记录，${toErrorMessage(error, '电台数据下发失败')}`)
    }
    const targets = message.mentions.filter(name => name !== MENTION_ALL).map(name => Number(name.slice(3)))
    if (!voice.value?.sendText(message.content, targets)) ElMessage.warning('消息已记录，传输服务未连接')
}

const MEDIA_TIPS = {
    image: '图片已发送',
    video: '视频已发送',
    audio: '话音消息已发送',
    file: '文件已发送',
}

async function handleMedia(payload) {
    if (!payload?.type) return
    try {
        if (payload.file) {
            const progress = ElMessage.info({ message: '正在发送 ' + payload.file.name, duration: 0 })
            try {
                const item = await uploadAttachment(payload.type, payload.file, payload.duration)
                appendMessage(mapMessage(item, radios.value))
                ElMessage.success('附件已通过 C++ 回传并保存')
            } finally {
                progress.close()
            }
            return
        }
        await sendMedia(payload)
        ElMessage.success(MEDIA_TIPS[payload.type] || '已发送')
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '发送失败'))
    }
}

async function handleTool(name) {
    if (name !== 'location') return
    try {
        await sendMedia({
            type: 'location',
            area: '东海 5 号海域',
            lat: '30.6°N',
            lng: '122.1°E',
            accuracy: '±15 m',
        })
        ElMessage.success('位置已上报')
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '位置上报失败'))
    }
}

async function copyZoom() {
    if (!zoomMessage.value) return
    const copied = await copyText(messageCopyText(zoomMessage.value))
    if (copied) ElMessage.success('内容已复制')
    else ElMessage.error('浏览器未授权剪贴板')
}

function mentionRadio(radio) {
    composerRef.value?.insertMention(radio.name)
}

function mentionAll() {
    composerRef.value?.insertMention(MENTION_ALL.replace('@', ''))
}
</script>

<style scoped>
.radio-comm {
    --chat-glass: rgba(255, 255, 255, 0.38);
    --chat-glass-border: rgba(255, 255, 255, 0.58);
    --chat-muted: #5f7d96;

    position: relative;
    display: flex;
    min-width: 0;
    flex: 1;
    flex-direction: column;
    overflow: hidden;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--card-bg-color);
}

:global(.dark-theme .radio-comm) {
    --chat-glass: rgba(255, 255, 255, 0.1);
    --chat-glass-border: rgba(255, 255, 255, 0.2);
    --chat-muted: #9db2c6;
}

/* PCM 话音对讲引擎隐藏容器：不参与布局，仅保留连接与报文收发 */
.voice-engine {
    display: none;
}

/* ========== 头部 ========== */
.chat-header {
    display: flex;
    flex: none;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 8px 16px;
    min-height: 38px;
    padding: 5px 15px;
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-header-bg);
    color: var(--panel-header-text);
}

.chat-ident {
    display: flex;
    min-width: 0;
    align-items: center;
    gap: 8px;
}

.conn-dot {
    width: 7px;
    height: 7px;
    flex: none;
    border-radius: 50%;
    background: #2fd36a;
    box-shadow: 0 0 0 3px rgba(255, 255, 255, 0.32);
}

.chat-titles {
    display: flex;
    min-width: 0;
    flex-direction: column;
    gap: 2px;
}

.chat-titles strong {
    color: inherit;
    font-size: 14px;
    font-weight: 700;
    letter-spacing: 0.02em;
}

.chat-titles small {
    overflow: hidden;
    color: inherit;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    letter-spacing: 0.02em;
    opacity: 0.78;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.chat-meta {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 6px;
}

.radio-switch {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    height: 26px;
    padding: 0 9px;
    border: 1px solid var(--chat-glass-border);
    border-radius: 4px;
    background: var(--chat-glass);
    color: inherit;
    cursor: pointer;
    font-size: 11px;
    transition: border-color 0.16s ease, background 0.16s ease;
}

.radio-switch:hover {
    border-color: var(--brand-color);
    background: var(--chat-glass);
}

.radio-switch em {
    color: inherit;
    font-size: 11px;
    font-style: normal;
    opacity: 0.66;
}

.mode-chip,
.meta-chip {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    height: 24px;
    padding: 0 8px;
    border: 1px solid var(--chat-glass-border);
    border-radius: 4px;
    background: var(--chat-glass);
    color: inherit;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    white-space: nowrap;
}

.mode-chip i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: #2fd36a;
}

.fav-btn {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    height: 26px;
    padding: 0 8px;
    border: 1px solid var(--chat-glass-border);
    border-radius: 4px;
    background: var(--chat-glass);
    color: inherit;
    cursor: pointer;
    font-size: 11px;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.fav-btn:hover {
    border-color: var(--brand-color);
    background: var(--chat-glass);
}

.fav-btn.active {
    color: var(--status-warning);
}

.fav-badge {
    min-width: 15px;
    height: 15px;
    padding: 0 4px;
    border-radius: 2px;
    background: #f0a92e;
    color: #2c1d00;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    font-style: normal;
    font-weight: 700;
    line-height: 15px;
    text-align: center;
}

/* ========== 收藏浮层 ========== */
.fav-panel {
    position: absolute;
    top: 46px;
    right: 12px;
    z-index: 40;
    width: 304px;
    max-width: calc(100% - 24px);
    overflow: hidden;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
}

.fav-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 8px 12px;
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-header-bg);
    color: var(--panel-header-text);
    font-size: 12px;
    font-weight: 700;
    letter-spacing: 0.04em;
}

.fav-head em {
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    font-style: normal;
}

.fav-list {
    max-height: 252px;
    padding: 4px;
    overflow-y: auto;
}

.fav-item {
    display: grid;
    grid-template-columns: auto minmax(0, 1fr) auto;
    align-items: center;
    gap: 8px;
    width: 100%;
    padding: 7px 8px;
    border: 0;
    border-radius: 3px;
    background: transparent;
    cursor: pointer;
    text-align: left;
    transition: background 0.14s ease;
}

.fav-item:hover {
    background: var(--brand-soft);
}

.fav-sender {
    max-width: 74px;
    overflow: hidden;
    color: var(--brand-color);
    font-size: 11px;
    font-weight: 600;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.fav-text {
    overflow: hidden;
    color: var(--text-sub);
    font-size: 11px;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.fav-time {
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 11px;
}

.fav-empty {
    margin: 0;
    padding: 26px 8px;
    color: var(--text-muted);
    font-size: 11px;
    text-align: center;
}

.fav-fade-enter-active,
.fav-fade-leave-active {
    transition: opacity 0.16s ease, transform 0.16s ease;
}

.fav-fade-enter-from,
.fav-fade-leave-to {
    opacity: 0;
    transform: translateY(-4px);
}

/* ========== 消息区 ========== */
.chat-body {
    position: relative;
    flex: 1;
    min-height: 0;
    padding: 12px 20px;
    background: var(--card-bg-color);
}

/* el-table 主题适配：统一跟随项目深浅色令牌 */
.records-table {
    --el-table-bg-color: var(--card-bg-color);
    --el-table-tr-bg-color: var(--card-bg-color);
    --el-table-header-bg-color: var(--table-header-bg);
    --el-table-header-text-color: var(--text-main);
    --el-table-text-color: var(--text-main);
    --el-table-border-color: var(--border-soft);
    --el-table-row-hover-bg-color: var(--brand-soft);
    overflow: hidden;
    border: 1px solid var(--border-soft);
    border-radius: 2px;
    background: var(--card-bg-color);
    font-size: 13px;
}

/* 表头：平色底 + 1px 分隔线，不做渐变 */
.records-table :deep(th.el-table__cell) {
    border-bottom: 1px solid var(--border-soft);
    background: var(--table-header-bg);
    color: var(--text-sub);
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.04em;
}

.records-table :deep(.el-table__body tr.el-table__row:hover > td.el-table__cell) {
    background: var(--brand-soft);
}

/* 时间列用等宽读数，强化终端感 */
.records-table :deep(.time-cell .cell) {
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 12px;
    letter-spacing: 0.01em;
}

.records-table :deep(.el-table__cell) {
    padding: 4px 0;
}

.records-table :deep(.cell) {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
}

.records-table :deep(.el-table__row.is-selected) {
    background: var(--brand-soft);
}

/* 单击选中（含地图定位）的行高亮 */
.records-table :deep(.el-table__row.is-active) {
    background: var(--brand-soft);
    box-shadow: inset 3px 0 0 var(--brand-color);
}

.records-table :deep(.el-table__empty-text) {
    color: var(--text-muted);
}

.select-mark {
    margin-right: 4px;
}

.fav-mark {
    margin-right: 4px;
    color: var(--status-warning);
}

/* ====== 方向 / 类型：单色图标 + 文字，不使用色块胶囊 ====== */
.dir-cell,
.type-cell {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    color: var(--text-main);
    font-size: 12px;
    letter-spacing: 0.02em;
    line-height: 1.4;
    white-space: nowrap;
}

.dir-cell .dir-icon,
.type-cell .type-icon {
    flex: none;
    display: inline-block;
}

/* 方向：浅底色区分收发 + 图标着色，文字保持主文字色 */
.dir-cell {
    padding: 1px 6px;
    border-radius: 2px;
}

.dir-cell.is-send { background: rgba(13, 111, 150, 0.10); }
.dir-cell.is-recv { background: rgba(180, 122, 23, 0.13); }

:global(.dark-theme) .dir-cell.is-send { background: rgba(53, 163, 204, 0.16); }
:global(.dark-theme) .dir-cell.is-recv { background: rgba(216, 169, 79, 0.16); }

.dir-cell.is-send .dir-icon { color: var(--brand-color); }
.dir-cell.is-recv .dir-icon { color: #b47a17; }

:global(.dark-theme) .dir-cell.is-recv .dir-icon { color: #d8a94f; }

/* 类型：只给图标着色，文字保持主文字色 */
.type-cell .type-icon { color: var(--type-fg, var(--text-sub)); }

.type-cell.is-text     { --type-fg: #235e7a; }
.type-cell.is-audio    { --type-fg: #2b3e8f; }
.type-cell.is-image    { --type-fg: #1f6c49; }
.type-cell.is-video    { --type-fg: #7a2e5c; }
.type-cell.is-location { --type-fg: #8a5208; }
.type-cell.is-file     { --type-fg: #3f4a52; }

:global(.dark-theme) .type-cell.is-text     { --type-fg: #6bc5d9; }
:global(.dark-theme) .type-cell.is-audio    { --type-fg: #89a3f0; }
:global(.dark-theme) .type-cell.is-image    { --type-fg: #7ed3ad; }
:global(.dark-theme) .type-cell.is-video    { --type-fg: #e08dc0; }
:global(.dark-theme) .type-cell.is-location { --type-fg: #f0c274; }
:global(.dark-theme) .type-cell.is-file     { --type-fg: #bfccd4; }

/* 位置内容：名称加粗 + 坐标等宽 */
.location-name {
    font-weight: 600;
    color: var(--text-main);
}
.location-coord {
    font-family: var(--font-mono);
    font-size: 11px;
    color: var(--text-sub);
    letter-spacing: 0.02em;
}

/* 未读标识：红色圆点 + 等宽小字，弱化为状态提示而非色块 */
.new-flag {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    color: var(--status-danger);
    font-family: var(--font-mono);
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 0.12em;
    line-height: 1;
}

.new-flag i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--status-danger);
}

.station {
    padding: 0;
    border: 0;
    background: transparent;
    color: var(--text-main);
    cursor: pointer;
    font-size: inherit;
}

.station:hover {
    color: var(--brand-color);
    text-decoration: underline;
    text-underline-offset: 2px;
}

/* 媒体附加信息：图片大小 / 语音时长与大小 */
.media-meta {
    margin-left: 5px;
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 11px;
}

.chat-watermark {
    position: absolute;
    top: 46%;
    left: 50%;
    color: var(--brand-soft);
    font-size: clamp(64px, 11vw, 132px);
    font-weight: 700;
    letter-spacing: 0.06em;
    pointer-events: none;
    transform: translate(-50%, -50%);
    user-select: none;
    white-space: nowrap;
}

.history-state {
    position: absolute;
    top: 50px;
    left: 50%;
    z-index: 3;
    display: flex;
    height: 24px;
    align-items: center;
    justify-content: center;
    padding: 0 12px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
    color: var(--chat-muted);
    font-size: 11px;
    pointer-events: none;
    transform: translateX(-50%);
}

.history-state span {
    display: inline-flex;
    align-items: center;
    gap: 5px;
}

 .record-filters {
    position: relative;
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(min(190px, 100%), 1fr));
    gap: 12px;
    /* 右侧固定预留给“历史通讯 / 返回实时”按钮，避免压住筛选项 */
    padding: 14px 132px 10px 20px;
    background: var(--panel-bg);
    --el-component-size: 36px;
}
.record-filters > * { width: 100%; min-width: 0; box-sizing: border-box; }
.record-filters :deep(.el-input__wrapper), .record-filters :deep(.el-select__wrapper), .record-filters > .el-range-editor { height: 36px; min-height: 36px; box-sizing: border-box; }

.record-filters .filter-back {
    position: absolute;
    top: 14px;
    right: 20px;
    width: 92px;
    height: 36px;
    padding: 0;
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: 5px;
    border: 1px solid var(--brand-color);
    border-radius: var(--radius);
    background: var(--brand-soft);
    color: var(--brand-color);
    font-size: 12px;
    font-weight: 500;
    white-space: nowrap;
    cursor: pointer;
    transition: background .16s ease, color .16s ease;
}

.record-filters .filter-back:hover {
    background: var(--brand-color);
    color: var(--text-on-brand);
}
@media (max-width: 1020px) { .record-filters { padding-inline: 12px; padding-right: 126px; } .record-filters .filter-back { right: 12px; } }
.chat-messages {
    position: relative;
    width: 100%;
}

/* 多选条 */
.multi-bar {
    display: flex;
    flex: none;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    padding: 6px 16px;
    border-bottom: 1px solid var(--border-color);
    background: var(--brand-soft);
}

.multi-count {
    color: var(--brand-strong);
    font-family: var(--font-mono);
    font-size: 11px;
    font-weight: 600;
}

.multi-actions {
    display: flex;
    align-items: center;
    gap: 6px;
}

.multi-btn {
    height: 24px;
    padding: 0 10px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    background: var(--input-bg);
    color: var(--text-main);
    cursor: pointer;
    font-size: 11px;
    transition: border-color 0.16s ease, color 0.16s ease, background 0.16s ease;
}

.multi-btn:hover:not(:disabled) {
    border-color: var(--brand-color);
    color: var(--brand-color);
}

.multi-btn.is-danger {
    border-color: var(--status-danger);
    color: var(--status-danger);
}

.multi-btn.is-danger:hover:not(:disabled) {
    border-color: var(--status-danger);
    background: rgba(193, 74, 61, 0.1);
    color: var(--status-danger);
}

.multi-btn:disabled {
    border-color: var(--border-soft);
    background: var(--bg-color);
    color: var(--text-muted);
    cursor: not-allowed;
}

/* 放大阅读 */
.zoom-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
}

.zoom-ident {
    display: flex;
    min-width: 0;
    align-items: center;
    gap: 10px;
}

.zoom-ident strong {
    overflow: hidden;
    color: var(--text-main);
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.02em;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.zoom-time {
    flex: none;
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 11px;
}

.zoom-state {
    flex: none;
    padding: 1px 6px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    color: var(--text-sub);
    font-size: 10px;
    line-height: 15px;
}

.zoom-close {
    display: grid;
    width: 24px;
    height: 24px;
    flex: none;
    border: 1px solid transparent;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-muted);
    cursor: pointer;
    place-items: center;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.zoom-close:hover {
    border-color: var(--border-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.zoom-body {
    max-height: 60vh;
    overflow-y: auto;
}

.zoom-foot {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
}

.zoom-hint {
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.04em;
}

.zoom-actions {
    display: flex;
    align-items: center;
    gap: 8px;
}

.zoom-action {
    display: inline-flex;
    height: 30px;
    align-items: center;
    gap: 5px;
    padding: 0 12px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    color: var(--text-sub);
    cursor: pointer;
    font-size: 11px;
    letter-spacing: 0.04em;
    transition: border-color 0.16s ease, background 0.16s ease, color 0.16s ease;
}

.zoom-action:hover {
    border-color: var(--brand-color);
    background: var(--brand-soft);
    color: var(--brand-color);
}

.zoom-text {
    margin: 0;
    color: var(--text-main);
    font-size: 17px;
    line-height: 1.9;
    white-space: pre-wrap;
    word-break: break-word;
}

.unread-pill {
    position: absolute;
    bottom: 12px;
    left: 50%;
    z-index: 3;
    display: inline-flex;
    align-items: center;
    gap: 4px;
    padding: 5px 12px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    background: var(--panel-bg);
    color: var(--brand-color);
    cursor: pointer;
    font-size: 11px;
    box-shadow: var(--shadow-panel);
    transform: translateX(-50%);
}

.unread-fade-enter-active,
.unread-fade-leave-active {
    transition: opacity 0.18s ease;
}

.unread-fade-enter-from,
.unread-fade-leave-to {
    opacity: 0;
}

@media (max-width: 1320px) {
    .meta-chip {
        display: none;
    }

    .chat-titles small {
        max-width: 190px;
    }
}

@media (max-width: 1020px) {
    .mode-chip {
        display: none;
    }

    .chat-body {
        padding: 10px 12px 4px;
    }
}
</style>

<style>
/* 电台列表浮层（挂载在 body，需非 scoped 样式） */
.radio-switch-popper {
    padding: 6px !important;
    border-radius: 4px !important;
}

.radio-switch-list {
    display: flex;
    flex-direction: column;
    gap: 2px;
}

.radio-switch-title {
    margin: 2px 4px 6px;
    color: var(--text-muted);
    font-size: 11px;
    letter-spacing: 0.08em;
}

.radio-switch-item {
    display: flex;
    align-items: center;
    gap: 9px;
    width: 100%;
    padding: 8px;
    border: 0;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-main);
    cursor: pointer;
    text-align: left;
    transition: background 0.16s ease;
}

.radio-switch-item:hover {
    background: var(--brand-soft);
}

.radio-switch-item .radio-code {
    display: grid;
    width: 26px;
    height: 26px;
    flex: none;
    border-radius: var(--radius-sm);
    background: linear-gradient(150deg, var(--brand-color), var(--brand-strong));
    color: var(--text-on-brand);
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    font-weight: 700;
    place-items: center;
}

.radio-switch-item .radio-code-all {
    background: linear-gradient(150deg, #f3b44e, #e19a27);
    font-size: 11px;
}

.radio-switch-item .radio-info {
    display: flex;
    flex: 1;
    min-width: 0;
    flex-direction: column;
    gap: 2px;
}

.radio-switch-item .radio-info strong {
    font-size: 12px;
}

.radio-switch-item .radio-info em {
    color: var(--text-muted);
    font-size: 11px;
    font-style: normal;
    font-weight: 400;
}

.radio-switch-item .radio-info small {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    color: var(--text-muted);
    font-size: 11px;
}

.radio-switch-item .radio-info small i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: #b6bec7;
}

.radio-switch-item .radio-info small i.online {
    background: #34c759;
}

.radio-switch-item .radio-mention-tip {
    color: #b6c0cb;
    font-size: 13px;
    font-weight: 700;
}

.radio-switch-item:hover .radio-mention-tip {
    color: var(--brand-color);
}

/* 消息右键菜单（挂载在 body） */
.msg-context-menu {
    position: fixed;
    z-index: 3000;
    width: 132px;
    padding: 5px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
    backdrop-filter: blur(12px);
    animation: ctx-in 0.12s ease-out;
}

.ctx-item {
    display: flex;
    align-items: center;
    gap: 7px;
    width: 100%;
    height: 30px;
    padding: 0 9px;
    border: 0;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-sub);
    cursor: pointer;
    font-size: 12px;
    text-align: left;
    transition: background 0.14s ease;
}

.ctx-item .el-icon {
    color: var(--text-muted);
    font-size: 13px;
}

.ctx-item:hover {
    background: var(--brand-soft);
    color: var(--text-main);
}

.ctx-divider {
    height: 1px;
    margin: 4px 6px;
    background: var(--border-soft);
}

.ctx-item.is-danger,
.ctx-item.is-danger .el-icon {
    color: var(--status-danger);
}

.ctx-item.is-danger:hover {
    background: rgba(193, 74, 61, 0.1);
}

@keyframes ctx-in {
    from {
        opacity: 0;
        transform: translateY(-3px);
    }

    to {
        opacity: 1;
        transform: translateY(0);
    }
}
</style>
