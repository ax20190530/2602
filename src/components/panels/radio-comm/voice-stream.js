import { ref } from 'vue'
import workletUrl from './alaw-capture.js?url'
import { ALAW_AUDIO, base64ToBytes, bytesToBase64, decodeAlaw, encodeAlaw } from './alaw-codec'
import { socket } from '@/utils/socket'
import { getToken } from '@/utils/authToken'
import { voiceDevice } from '@/utils/voiceDevice'

// 订阅与接收归档不依赖浏览器播放权限。
export function createIntercom({ volume, playback, onGrant, onEnd, onReceive, warn }) {
    const joined = ref(false)
    const pending = ref(false)
    const bridgeOnline = ref(false)
    let enabled = false
    let ctx, output, ready, tx, rx, timer
    let nextTime = 0
    const playing = new Set()
    const send = (type, payload = {}) => {
        if (socket.isConnected) socket.send({ type, payload })
    }

    function join() {
        if (!enabled || !socket.isConnected) return
        send('voiceJoin', { token: getToken(), device: voiceDevice() })
    }

    async function enable() {
        if (enabled) return
        enabled = true
        join()
        try {
            if (!window.isSecureContext) throw new Error('实时话音需要 HTTPS 或 localhost')
            if (!voiceDevice() || !getToken()) throw new Error('请允许本地存储并重新登录')
            const audio = new AudioContext()
            ctx = audio
            output = ctx.createGain()
            output.gain.value = volume.value / 100
            output.connect(ctx.destination)
            if (playback.value) audio.resume().catch(() => {})
            if (ctx !== audio) return
            await audio.audioWorklet.addModule(workletUrl)
            if (ctx !== audio) return
            ready = true
        } catch (e) {
            if (enabled) warn(e.message || '音频初始化失败', true)
        }
    }

    function release(interrupted = false, notify = true) {
        const old = tx
        if (!old) return
        tx = null
        pending.value = false
        clearTimeout(timer)
        if (old.node) {
            old.node.port.onmessage = null
            old.node.disconnect()
            old.source.disconnect()
        }
        old.stream?.getTracks().forEach(track => track.stop())
        if (notify && old.requested) send('voiceStop', { request: old.request, interrupted })
        onEnd(!!old.callId)
    }

    async function press() {
        if (tx) return
        if (!ready) return warn('音频未就绪，请检查 HTTPS 和麦克风权限')
        if (!joined.value) return warn('实时话音尚未连接')
        if (!bridgeOnline.value) return warn('C++ 话音桥接未连接')
        if (rx) return warn('当前正在收话，请稍后重新按住')
        const current = { request: crypto.randomUUID(), seq: 0 }
        tx = current
        pending.value = true
        try {
            await ctx.resume()
            if (tx !== current) return
            const stream = await navigator.mediaDevices.getUserMedia({
                audio: { channelCount: 1, echoCancellation: true, noiseSuppression: true, autoGainControl: true },
            })
            if (tx !== current) {
                stream.getTracks().forEach(track => track.stop())
                return
            }
            current.stream = stream
            stream.getAudioTracks()[0].onended = () => {
                if (tx === current) { release(true); warn('麦克风已断开') }
            }
            current.source = ctx.createMediaStreamSource(stream)
            current.node = new AudioWorkletNode(ctx, 'alaw-capture', {
                numberOfInputs: 1, numberOfOutputs: 1, channelCount: 1,
                processorOptions: { targetRate: ALAW_AUDIO.sampleRate, frameSize: ALAW_AUDIO.frameSize },
            })
            current.node.port.onmessage = ({ data }) => {
                if (tx !== current || !current.callId) return
                send('voiceFrame', {
                    request: current.request, callId: current.callId, seq: current.seq++,
                    frame: bytesToBase64(encodeAlaw(new Int16Array(data))),
                })
            }
            current.requested = true
            send('voiceStart', { request: current.request })
            timer = setTimeout(() => {
                if (tx === current) { release(true); warn('申请发话超时') }
            }, 3500)
        } catch {
            if (tx === current) { release(true); warn('无法启动麦克风，请检查设备和权限') }
        }
    }

    let drainTimer
    let idleTimer
    function stopPlayback() {
        clearTimeout(idleTimer)
        clearTimeout(drainTimer)
        playing.forEach(source => { source.onended = null; source.stop() })
        playing.clear()
        nextTime = 0
        rx = null
        onReceive(false)
    }

    function disconnect() {
        joined.value = false
        release(true, false)
        stopPlayback()
    }

    function disable() {
        enabled = ready = false
        release(true)
        send('voiceLeave')
        disconnect()
        ctx?.close().catch(() => {})
        ctx = output = null
    }

    const events = {
        open: join,
        close: disconnect,
        voiceJoined(connected) {
            if (!enabled) return
            joined.value = true
            bridgeOnline.value = connected

        },
        voiceBridge(connected) { bridgeOnline.value = connected },
        voiceGranted(p) {
            if (!tx || tx.request !== p.request || tx.callId) return
            clearTimeout(timer)
            tx.callId = p.callId
            pending.value = false
            // 采集器不写入输出，连接目的节点仅用于维持 Worklet 调度。
            tx.source.connect(tx.node).connect(ctx.destination)
            onGrant()
        },
        voiceError(p) {
            if (tx?.request === p.request) release(true, false)
            if (enabled) warn(p.message, !p.request)
        },
        voiceSaveError(message) { warn(message) },
        voiceStart(p) {
            if (!enabled || !joined.value) return
            if (rx) stopPlayback()
            if (tx) release(true)
            rx = { id: p.callId, seq: 0, play: playback.value }
            onReceive(true, false)
            idleTimer = setTimeout(stopPlayback, 8000)
        },
        voiceFrame(p) {
            if (!rx || p.callId !== rx.id || rx.ended || p.seq < rx.seq) return
            rx.seq = p.seq + 1
            clearTimeout(idleTimer)
            idleTimer = setTimeout(stopPlayback, 8000)
            if (!rx.play) return
            try {
                if (ctx?.state !== 'running') throw new Error()
                const pcm = decodeAlaw(base64ToBytes(p.frame))
                const buffer = ctx.createBuffer(1, pcm.length, ALAW_AUDIO.sampleRate)
                const data = buffer.getChannelData(0)
                for (let i = 0; i < pcm.length; i++) data[i] = pcm[i] / 32768
                const source = ctx.createBufferSource()
                source.buffer = buffer
                source.connect(output)
                playing.add(source)
                source.onended = () => {
                    playing.delete(source)
                    if (rx?.id === p.callId && rx.ended && !playing.size) stopPlayback()
                }
                if (nextTime < ctx.currentTime + 0.01) nextTime = ctx.currentTime + 0.08
                source.start(nextTime)
                nextTime += buffer.duration
                if (!rx.started) {
                    rx.started = true
                    onReceive(true, true, p.radioCode)
                }
            } catch {
                rx.play = false
                onReceive(true, false)
                warn('浏览器播放失败，仍在接收，可稍后从通讯列表回放')
            }
        },
        voiceStop(p) {
            if (tx?.request === p.request && p.request) release(false, false)
            if (rx?.id !== p.callId) return
            clearTimeout(idleTimer)
            rx.ended = true
            if (p.interrupted || !playing.size) return stopPlayback()
            // 正常通过最后一个播放节点的 ended 解锁，音频设备异常时兜底。
            drainTimer = setTimeout(stopPlayback, Math.max(0, nextTime - ctx.currentTime) * 1000 + 2500)
        },
    }
    Object.entries(events).forEach(([type, fn]) => socket.on(type, fn))
    function dispose() {
        disable()
        Object.entries(events).forEach(([type, fn]) => socket.off(type, fn))
    }
    return { enable, disable, dispose, press, release, joined, pending, bridgeOnline,
        resume() { ctx?.resume().catch(() => {}) },
        setVolume(v) { if (output) output.gain.value = v / 100 } }
}
