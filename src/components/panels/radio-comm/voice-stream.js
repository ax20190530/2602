/**
 * 实时话音流：发送端 8 kHz / 8 bit A-law 分帧经 /socket 推送，接收端解码播放
 * 帧长 20 ms（160 字节），码率 64 kbit/s
 */
import workletUrl from './alaw-capture.js?url'
import { ALAW_AUDIO, base64ToBytes, bytesToBase64, decodeAlaw, encodeAlaw } from './alaw-codec'
import { socket } from '@/utils/socket'

const TX_EVENTS = ['voiceStart', 'voiceFrame', 'voiceStop']

/** 一次发话会话标识：前端生成并贯穿 voiceStart/voiceFrame/voiceStop，后端据此映射桥接 callId */
function createCallId() {
    if (typeof crypto !== 'undefined' && typeof crypto.randomUUID === 'function') {
        return `vc-${crypto.randomUUID()}`
    }
    return `vc-${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 10)}`
}

/* ==================== 发送端 ==================== */

let tx = null

export function isVoiceSending() {
    return Boolean(tx)
}

/**
 * 开始采集并实时推送
 * @param {{name?: string, radioCode?: string}} meta 发送方标识
 */
export async function startVoiceStream(meta = {}) {
    if (tx) return true
    const name = meta.name || '本机'
    const radioCode = meta.radioCode || ''
    const callId = createCallId()

    const stream = await navigator.mediaDevices.getUserMedia({
        audio: { channelCount: 1, echoCancellation: true, noiseSuppression: true, autoGainControl: true },
    })
    const Ctx = window.AudioContext || window.webkitAudioContext
    const ctx = new Ctx()
    await ctx.audioWorklet.addModule(workletUrl)

    const source = ctx.createMediaStreamSource(stream)
    const node = new AudioWorkletNode(ctx, 'alaw-capture', {
        numberOfInputs: 1,
        numberOfOutputs: 1,
        channelCount: 1,
        processorOptions: { targetRate: ALAW_AUDIO.sampleRate, frameSize: ALAW_AUDIO.frameSize },
    })

    // 静音连接到 destination，避免节点被浏览器判定为无输出而挂起
    const mute = ctx.createGain()
    mute.gain.value = 0
    node.connect(mute).connect(ctx.destination)

    let seq = 0
    node.port.onmessage = (event) => {
        const pcm = new Int16Array(event.data)
        const alaw = encodeAlaw(pcm)
        socket.send({
            type: 'voiceFrame',
            payload: { from: name, code: radioCode, callId, seq: seq++, frame: bytesToBase64(alaw) },
        })
    }

    source.connect(node)
    socket.send({
        type: 'voiceStart',
        payload: { from: name, code: radioCode, callId, sampleRate: ALAW_AUDIO.sampleRate },
    })

    tx = { ctx, node, source, stream, name, radioCode, callId }
    return true
}

/** 结束采集并广播 voiceStop */
export function stopVoiceStream() {
    if (!tx) return
    const { ctx, node, source, stream, name, radioCode, callId } = tx
    tx = null
    try {
        socket.send({ type: 'voiceStop', payload: { from: name, code: radioCode, callId } })
    } catch (_) { /* 连接已断开时忽略 */ }
    node.port.onmessage = null
    try { source.disconnect() } catch (_) { /* ignore */ }
    try { node.disconnect() } catch (_) { /* ignore */ }
    stream.getTracks().forEach(track => track.stop())
    ctx.close().catch(() => {})
}

/* ==================== 接收端 ==================== */

class AlawPlayer {
    constructor() {
        this.ctx = null
        this.nextTime = 0
        this.receiving = false
    }

    ensureContext() {
        if (!this.ctx) {
            const Ctx = window.AudioContext || window.webkitAudioContext
            this.ctx = new Ctx({ sampleRate: ALAW_AUDIO.sampleRate })
            this.nextTime = 0
        }
        if (this.ctx.state === 'suspended') this.ctx.resume().catch(() => {})
    }

    start() {
        this.ensureContext()
        this.receiving = true
        this.nextTime = 0
    }

    /** 推入一帧 A-law 字节，按 80 ms 抖动缓冲顺序排播 */
    push(bytes) {
        this.ensureContext()
        const pcm = decodeAlaw(bytes)
        const buffer = this.ctx.createBuffer(1, pcm.length, ALAW_AUDIO.sampleRate)
        const channel = buffer.getChannelData(0)
        for (let i = 0; i < pcm.length; i += 1) channel[i] = pcm[i] / 32768
        const src = this.ctx.createBufferSource()
        src.buffer = buffer
        src.connect(this.ctx.destination)

        const now = this.ctx.currentTime
        if (this.nextTime < now + 0.02) this.nextTime = now + 0.08
        src.start(this.nextTime)
        this.nextTime += buffer.duration
    }

    stop() {
        this.receiving = false
        this.nextTime = 0
    }
}

export const voicePlayer = new AlawPlayer()

/**
 * 订阅实时话音事件
 * @param {{onStart?: Function, onFrame?: Function, onStop?: Function}} handlers
 * @returns {Function} 取消订阅
 */
export function subscribeVoiceStream(handlers = {}) {
    const onStart = payload => handlers.onStart && handlers.onStart(payload)
    const onFrame = payload => {
        if (!payload || !payload.frame) return
        try {
            handlers.onFrame && handlers.onFrame(payload)
            voicePlayer.push(base64ToBytes(payload.frame))
        } catch (e) {
            console.warn('[voice] 话音帧解码失败', e)
        }
    }
    const onStop = payload => {
        voicePlayer.stop()
        handlers.onStop && handlers.onStop(payload)
    }
    socket.on('voiceStart', onStart)
    socket.on('voiceFrame', onFrame)
    socket.on('voiceStop', onStop)
    return () => {
        socket.off('voiceStart', onStart)
        socket.off('voiceFrame', onFrame)
        socket.off('voiceStop', onStop)
    }
}

export { TX_EVENTS }
