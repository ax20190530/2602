import { computed, ref } from 'vue'
import dayjs from 'dayjs'
import {
    deleteMessage as deleteMessageApi,
    deleteMessages as deleteMessagesApi,
    favoriteMessage as favoriteMessageApi,
    listRadios,
    markMessageRead as markMessageReadApi,
    pageMessages,
    recordCall as createCallRecord,
    sendMessage as createMessage,
} from '@/api/radioComm'

// 通信频点与网络基础信息（静态展示项，后端暂无对应接口）
export const CHAT_PROFILE = {
    stationName: '电台6',
    frequency: 'HOP-06 56.000 MHz',
    localIp: '192.168.1.36',
    localId: 'R-0637-A',
    workStatus: '正常',
    keyMode: 'CT 模式',
}

export const MENTION_ALL = '@所有电台'

/** 单页消息条数 */
const PAGE_SIZE = 50
/** 实时列表在内存中的上限：超出后丢弃最旧记录，避免长时间运行拖慢浏览器 */
const MAX_LIVE_MESSAGES = 200

const pad = (value) => String(value).padStart(2, '0')

/** 生成临时消息 id（后端返回后会被真实 id 替换） */
let messageSeed = 1000
const uid = () => `tmp-${++messageSeed}`

/** 是否为后端返回的持久化 id（雪花 id 以字符串形式保留精度，短整型也兼容） */
const isServerId = (id) => (typeof id === 'number' && Number.isFinite(id))
    || (typeof id === 'string' && /^\d{16,}$/.test(id))

/** 后端时间（'YYYY-MM-DD HH:mm:ss' / ISO）→ 前端消息时间字段 */
function messageTimeFields(sentAt) {
    const date = sentAt ? dayjs(sentAt) : dayjs()
    const valid = date.isValid() ? date : dayjs()
    return {
        timestamp: valid.valueOf(),
        time: valid.format('MM月DD日 HH:mm:ss'),
    }
}

const currentMessageTime = () => messageTimeFields(null)

/** 时间 → HH:mm（电台"最后在线"展示） */
function formatClock(value) {
    if (!value) return ''
    const date = dayjs(value)
    return date.isValid() ? date.format('HH:mm') : ''
}

/** 后端 RadioStation → 前端电台字段（保持组件消费的字段名不变） */
export function mapRadio(item = {}) {
    const longitude = Number(item.longitude)
    const latitude = Number(item.latitude)
    return {
        id: item.code ? `R${item.code}` : String(item.id ?? ''),
        code: item.code || '',
        name: item.name || '',
        model: item.model || '',
        status: item.status === 'online' ? 'online' : 'offline',
        ip: item.ip || '',
        networkId: item.networkId || '',
        nodeId: item.nodeId || '',
        band: item.band || '',
        freq: item.freq || '',
        rate: item.rate || '',
        modulation: item.modulation || '',
        hopset: item.hopset || '',
        ber: item.ber || '',
        keyMode: item.keyMode || '',
        signal: Number(item.signal) || 0,
        lastOnline: formatClock(item.lastOnlineAt),
        lastComm: formatClock(item.lastOnlineAt),
        // 原 link 字段沿用后端链路描述
        link: item.content || '',
        longitude: Number.isFinite(longitude) ? longitude : null,
        latitude: Number.isFinite(latitude) ? latitude : null,
    }
}

/** @提及字符串（逗号分隔）→ 数组 */
function parseMentions(text) {
    if (!text) return []
    return String(text)
        .split(',')
        .map(item => item.trim())
        .filter(Boolean)
}

/** 经纬度数值 → 带半球标识的展示文本 */
function coordinateText(value, positiveMark, negativeMark) {
    const number = Number(value)
    if (!Number.isFinite(number)) return ''
    return number < 0
        ? `${Math.abs(number)}°${negativeMark}`
        : `${number}°${positiveMark}`
}

/** 展示文本（'122.1°E'）→ 数值，西经/南纬取负 */
function parseCoordinate(value, negativeMark) {
    if (value === undefined || value === null || value === '') return null
    const number = parseFloat(String(value).replace(/[^\d.-]/g, ''))
    if (!Number.isFinite(number)) return null
    return String(value).toUpperCase().includes(negativeMark) ? -number : number
}

/** 后端 CommMessage → 前端消息结构（保持 VoiceMessagePlayer/表格依赖的字段名） */
export function mapMessage(item = {}, radios = []) {
    const radio = radios.find(entry => entry.code === item.radioCode)
    const isSend = item.direction === 'send'
    return {
        id: item.id,
        msgNo: item.msgNo || '',
        from: isSend ? 'self' : (item.senderType === 'system' ? 'system' : 'radio'),
        radioId: radio ? radio.id : (item.radioCode ? `R${item.radioCode}` : ''),
        code: item.radioCode || '',
        name: item.radioName || (radio ? radio.name : ''),
        type: item.msgType || 'text',
        status: isSend ? 'sent' : 'received',
        content: item.content || '',
        caption: item.content || '',
        duration: item.duration || '',
        size: item.fileSize || '',
        src: item.mediaUrl || '',
        mime: item.mimeType || '',
        sampleRate: item.sampleRate || '',
        area: item.area || '',
        lng: coordinateText(item.longitude, 'E', 'W'),
        lat: coordinateText(item.latitude, 'N', 'S'),
        accuracy: item.accuracy || '',
        mentions: parseMentions(item.mentions),
        favorited: item.isFavorite === 1,
        isNew: !isSend && item.isRead === 0,
        quote: item.quoteContent ? { name: '', content: item.quoteContent } : null,
        ...messageTimeFields(item.sentAt),
    }
}

// 复制 / 阅读用的纯文本描述
export function messageCopyText(message) {
    if (!message) return ''
    switch (message.type) {
        case 'image':
            return `[图片] ${message.caption || ''} ${message.size || ''}`.trim()
        case 'video':
            return `[视频] ${message.caption || ''} VID ${message.duration || ''} ${message.size || ''}`.trim()
        case 'audio':
            return `[语音] ${message.duration || ''} ${message.content || ''}`.trim()
        case 'location':
            return `[位置] ${message.area || ''} ${message.lat || ''} / ${message.lng || ''} ${message.accuracy || ''}`.trim()
        default:
            return message.content || ''
    }
}

// 引用摘要：媒体消息统一折叠为 [媒体消息]
export function quoteSummary(message) {
    if (!message) return ''
    if (['image', 'video', 'audio'].includes(message.type)) return '[媒体消息]'
    if (message.type === 'location') return '[位置消息]'
    return message.content || ''
}

// 收藏列表摘要
export function favoriteSummary(message) {
    if (!message) return ''
    if (message.type === 'image') return `[图片] ${message.caption || ''}`.trim()
    if (message.type === 'video') return `[视频] ${message.caption || ''}`.trim()
    if (message.type === 'audio') return `[语音] ${message.duration || ''}`
    if (message.type === 'location') return `[位置] ${message.area || ''}`
    return message.content || ''
}

/** 前端媒体消息 → 后端 MessageSendRequest；后端不支持的类型返回 null */
function buildMessagePayload(payload = {}) {
    const type = payload.type
    if (!['text', 'audio', 'image', 'video', 'location'].includes(type)) return null
    // 后端要求媒体消息必须带资源地址；无音频资源时仅保留本地记录
    if (['audio', 'image', 'video'].includes(type) && !payload.src) return null
    // mediaUrl 长度限制 512，超长（如 data URL）无法入库
    if (payload.src && String(payload.src).length > 512) return null

    const body = { msgType: type, direction: 'send', senderType: 'self' }
    // 图片 / 视频的说明文本在前端叫 caption，后端统一存 content
    const text = payload.content || payload.caption
    if (text) body.content = String(text).slice(0, 20000)
    if (payload.duration) body.duration = String(payload.duration).slice(0, 16)
    if (payload.size) body.fileSize = String(payload.size).slice(0, 16)
    if (payload.src) body.mediaUrl = String(payload.src)
    if (payload.mime) body.mimeType = String(payload.mime).slice(0, 64)
    if (payload.sampleRate) body.sampleRate = String(payload.sampleRate).slice(0, 16)
    if (type === 'location') {
        body.area = payload.area || ''
        body.longitude = parseCoordinate(payload.lng, 'W')
        body.latitude = parseCoordinate(payload.lat, 'S')
        body.accuracy = payload.accuracy || ''
    }
    return body
}

export function useRadioChat() {
    const radios = ref([])
    const messages = ref([])
    const hasMore = ref(false)
    const loadingOlder = ref(false)
    const loading = ref(false)
    const sentCount = ref(0)
    const unread = ref(0)
    const pageNum = ref(1)
    const total = ref(0)

    const onlineRadios = computed(() => radios.value.filter(item => item.status === 'online'))
    const offlineRadios = computed(() => radios.value.filter(item => item.status === 'offline'))
    const favoriteMessages = computed(() => messages.value.filter(item => item.favorited))

    /** 电台列表：GET /radios/list，失败时置空，不使用伪造数据 */
    async function loadRadios() {
        try {
            const data = await listRadios()
            radios.value = Array.isArray(data) ? data.map(mapRadio) : []
        } catch (error) {
            radios.value = []
            throw error
        }
    }

    /** 消息列表：GET /messages（倒序返回，前端反转为时间正序） */
    async function loadMessages() {
        try {
            const data = await pageMessages({ pageNum: 1, pageSize: PAGE_SIZE })
            const records = Array.isArray(data?.records) ? data.records : []
            messages.value = records.map(item => mapMessage(item, radios.value)).reverse()
            total.value = Number(data?.total) || messages.value.length
            pageNum.value = 1
            hasMore.value = Number(data?.pages || 0) > 1
        } catch (error) {
            messages.value = []
            total.value = 0
            pageNum.value = 1
            hasMore.value = false
            throw error
        }
    }

    // 初始化：异步加载电台与消息，失败时保持空态
    let initializing = null
    function init() {
        if (initializing) return initializing
        initializing = (async () => {
            loading.value = true
            try {
                await loadRadios()
            } catch (error) {
                console.warn('[radioChat] 电台列表加载失败', error)
            }
            try {
                await loadMessages()
            } catch (error) {
                console.warn('[radioChat] 通讯记录加载失败', error)
            } finally {
                loading.value = false
                initializing = null
            }
        })()
        return initializing
    }

    function getMessage(id) {
        return messages.value.find(item => item.id === id) || null
    }

    /** 实时列表超出上限时丢弃最旧记录 */
    function trimLiveMessages() {
        const overflow = messages.value.length - MAX_LIVE_MESSAGES
        if (overflow > 0) messages.value.splice(0, overflow)
    }

    /** 追加消息；后端 id 已存在时跳过（去重键为后端 id） */
    function appendMessage(message) {
        if (isServerId(message.id) && messages.value.some(item => item.id === message.id)) return false
        messages.value.push(message)
        trimLiveMessages()
        return true
    }

    /** 用接口返回的记录替换本地临时消息 */
    function replaceMessage(tempId, record) {
        const mapped = record && record.id != null ? mapMessage(record, radios.value) : null
        const index = messages.value.findIndex(item => item.id === tempId)
        if (!mapped) return index > -1 ? messages.value[index] : null
        if (index > -1) messages.value.splice(index, 1, mapped)
        else appendMessage(mapped)
        return mapped
    }

    function receiveText({ from, content }) {
        const radio = radios.value.find(item => Number(item.code) === from)
        appendMessage({
            ...(radio ? { from: 'radio', radioId: radio.id, code: radio.code, name: radio.name, model: radio.model } : { from: 'radio', name: '电台' + from }),
            id: uid(),
            type: 'text',
            content,
            status: 'sent',
            mentions: [],
            ...currentMessageTime(),
        })
    }

    // 其他电台呼叫本台且未开实时模式：仅作为一条未读话音记录入列（列表打 New 标签）
    function receiveCall({ id, code, name, duration = '00:08', src = '', size = '', mime = '', content = '', sentAt = null } = {}) {
        if (id != null) {
            const exists = messages.value.find(item => item.id === id)
            if (exists) return exists
        }
        const radio = radios.value.find(item => item.code === code || item.name === name)
        // 16 kHz / 16 bit / 单声道 PCM ≈ 32 KB/s，按通话时长折算体积
        const seconds = String(duration).split(':').reduce((total, part) => total * 60 + Number(part || 0), 0)
        const message = {
            ...(radio ? { from: 'radio', radioId: radio.id, code: radio.code, name: radio.name, model: radio.model } : { from: 'radio', code, name: name || `电台${code}` }),
            id: id != null ? id : uid(),
            type: 'audio',
            status: 'received',
            duration,
            size: size || `${Math.max(1, Math.round(seconds * 32))} KB`,
            sampleRate: '16 kHz',
            content: content || 'PCM 话音 · 对方发起呼叫，未开启实时模式未接听',
            src,
            mime,
            mentions: [],
            isNew: true,
            ...messageTimeFields(sentAt),
        }
        appendMessage(message)
        return message
    }

    /** 通话时长统一为 mm:ss（后端校验格式） */
    function normalizeDuration(value) {
        if (typeof value === 'string' && /^\d{1,3}:\d{2}(:\d{2})?$/.test(value)) return value
        const seconds = Number(value)
        const total = Number.isFinite(seconds) ? Math.max(1, Math.round(seconds)) : 8
        return `${String(Math.floor(total / 60)).padStart(2, '0')}:${String(total % 60).padStart(2, '0')}`
    }

    /**
     * 对讲结束：通话记录落库（后端会广播 radioComm），并用本地波形地址即时回放。
     * 音频内容不上传，只在本地生成；刷新页面后由列表按相同逻辑重新生成。
     */
    async function recordIncomingCall({ code, name, duration, size = '', mime = '', src = '', content = '' } = {}) {
        const record = await createCallRecord({
            radioCode: code,
            radioName: name,
            duration: normalizeDuration(duration),
            fileSize: size,
            mimeType: mime || 'audio/wav',
            sampleRate: '16 kHz',
            content: content || 'PCM 话音 · 对方发起呼叫',
        })
        const existing = record?.id != null
            ? messages.value.find(item => item.id === record.id)
            : null
        if (existing) {
            if (src) existing.src = src
            return existing
        }
        const message = mapMessage(record, radios.value)
        if (src) message.src = src
        appendMessage(message)
        return message
    }

    // WebSocket 推送的文本 / 图片 / 视频 / 位置报文
    function receiveMessage(payload = {}) {        if (payload.id != null) {
            const exists = messages.value.find(item => item.id === payload.id)
            if (exists) return exists
        }
        const radio = radios.value.find(item => item.code === payload.code || item.name === payload.name)
        const type = payload.type || 'text'
        const message = {
            ...(radio ? { from: 'radio', radioId: radio.id, code: radio.code, name: radio.name } : { from: 'radio', code: payload.code, name: payload.name || (payload.code ? `电台${payload.code}` : '对端电台') }),
            id: payload.id != null ? payload.id : uid(),
            type,
            status: 'received',
            content: payload.content || payload.area || '',
            duration: payload.duration || '',
            size: payload.size || '',
            src: payload.src || '',
            mime: payload.mime || '',
            area: payload.area || '',
            lng: payload.lng || '',
            lat: payload.lat || '',
            accuracy: payload.accuracy || '',
            mentions: [],
            isNew: true,
            ...messageTimeFields(payload.sentAt),
        }
        appendMessage(message)
        return message
    }

    /**
     * 发送文本消息：先本地乐观插入，成功后被接口返回记录替换
     * @returns {Promise<object|null>} 最终消息
     */
    async function sendMessage(content, quote = null) {
        const value = String(content || '').trim()
        if (!value) return null
        const targets = [...new Set(value.match(/@电台[1-9]\d*/g) || [])]
        const mentions = value.includes(MENTION_ALL) ? [MENTION_ALL] : targets
        const tempId = uid()
        messages.value.push({
            id: tempId, from: 'self', type: 'text', content: value, status: 'sending', mentions,
            quote: quote ? { name: quote.name, content: quote.content } : null,
            ...currentMessageTime(),
        })
        trimLiveMessages()
        try {
            const record = await createMessage({
                msgType: 'text',
                content: value,
                mentions: mentions.join(','),
                quoteContent: quote?.content || '',
                direction: 'send',
                senderType: 'self',
            })
            sentCount.value += 1
            return replaceMessage(tempId, record)
        } catch (error) {
            // 发送失败：撤回乐观消息，交由调用方提示
            const index = messages.value.findIndex(item => item.id === tempId)
            if (index > -1) messages.value.splice(index, 1)
            throw error
        }
    }

    /**
     * 发送媒体消息（图片 / 视频 / 位置 / PCM）
     * 后端暂不支持的类型（如通用文件）仅保留本地展示
     */
    async function sendMedia(payload = {}, quote = null) {
        if (!payload.type) return null
        const tempId = uid()
        const optimistic = {
            id: tempId,
            from: 'self',
            status: 'sending',
            mentions: [],
            quote: quote ? { name: quote.name, content: quote.content } : null,
            ...currentMessageTime(),
            ...payload,
        }
        messages.value.push(optimistic)
        trimLiveMessages()

        const body = buildMessagePayload(payload)
        if (!body) return optimistic

        if (quote?.content) body.quoteContent = String(quote.content).slice(0, 500)
        try {
            const record = await createMessage(body)
            sentCount.value += 1
            return replaceMessage(tempId, record)
        } catch (error) {
            const index = messages.value.findIndex(item => item.id === tempId)
            if (index > -1) messages.value.splice(index, 1)
            throw error
        }
    }

    // 加载更多历史：GET /messages 下一页，前插并保持浏览位置由调用方处理
    async function loadOlder() {
        if (!hasMore.value || loadingOlder.value) return
        loadingOlder.value = true
        try {
            const next = pageNum.value + 1
            const data = await pageMessages({ pageNum: next, pageSize: PAGE_SIZE })
            const records = Array.isArray(data?.records) ? data.records : []
            const existing = new Set(messages.value.map(item => item.id))
            const older = records
                .map(item => mapMessage(item, radios.value))
                .reverse()
                .filter(item => !existing.has(item.id))
            if (older.length) messages.value.unshift(...older)
            pageNum.value = next
            hasMore.value = Number(data?.pages || 0) > next
        } catch (error) {
            console.warn('[radioChat] 加载历史消息失败', error)
        } finally {
            loadingOlder.value = false
        }
    }

    async function removeMessage(id) {
        const index = messages.value.findIndex(item => item.id === id)
        if (index === -1) return
        if (isServerId(id)) await deleteMessageApi(id)
        messages.value.splice(index, 1)
    }

    async function removeMessages(ids = []) {
        const set = new Set(ids)
        const serverIds = ids.filter(isServerId)
        if (serverIds.length) await deleteMessagesApi(serverIds)
        const before = messages.value.length
        messages.value = messages.value.filter(item => !set.has(item.id))
        return before - messages.value.length
    }

    async function toggleFavorite(id) {
        const target = messages.value.find(item => item.id === id)
        if (!target) return false
        const next = !target.favorited
        if (isServerId(id)) await favoriteMessageApi(id, next)
        target.favorited = next
        return next
    }

    // 批量收藏：仅处理未收藏项，返回本次新增数量
    async function favoriteMany(ids = []) {
        let count = 0
        for (const id of ids) {
            const target = messages.value.find(item => item.id === id)
            if (!target || target.favorited) continue
            if (isServerId(id)) await favoriteMessageApi(id, true)
            target.favorited = true
            count += 1
        }
        return count
    }

    // 已读：PUT /messages/{id}/read，失败不影响本地标记
    async function markRead(id) {
        const target = messages.value.find(item => item.id === id)
        if (target) {
            if (!target.isNew) return
            target.isNew = false
        }
        // 历史查询结果不在 messages 中，仍按服务端 id 调用接口，避免刷新后又恢复 New 标志
        if (!isServerId(id)) return
        try {
            await markMessageReadApi(id)
        } catch (error) {
            console.warn('[radioChat] 标记已读失败', error)
        }
    }

    function markAllRead() {
        unread.value = 0
    }

    function increaseUnread() {
        unread.value += 1
    }

    return {
        radios,
        messages,
        hasMore,
        loadingOlder,
        loading,
        total,
        sentCount,
        unread,
        onlineRadios,
        offlineRadios,
        favoriteMessages,
        init,
        loadRadios,
        loadMessages, appendMessage,
        receiveText, receiveCall, receiveMessage, sendMessage,
        sendMedia,
        recordIncomingCall,
        loadOlder,
        getMessage,
        removeMessage,
        removeMessages,
        toggleFavorite,
        favoriteMany,
        markRead,
        markAllRead,
        increaseUnread,
    }
}
