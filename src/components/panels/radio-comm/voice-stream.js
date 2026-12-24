import { ref } from 'vue'
import workletUrl from './alaw-capture.js?url'
import { ALAW_AUDIO, base64ToBytes, bytesToBase64, decodeAlaw, encodeAlaw } from './alaw-codec'
import { socket } from '@/utils/socket'
import { getToken } from '@/utils/authToken'
import { voiceDevice } from '@/utils/voiceDevice'

// 公共组只使用 /socket。录音消息的 MediaRecorder 由 RadioComposer 独立管理。
export function createIntercom({ volume, onGrant, onEnd, onReceive, warn }) {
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
        if (!enabled || !ready || !socket.isConnected) return
        send('voiceJoin', { token: getToken(), device: voiceDevice() })
    }

    async function enable() {
        enabled = true
        try {
            if (!window.isSecureContext) throw new Error('实时话音需要 HTTPS 或 localhost')
            if (!voiceDevice() || !getToken()) throw new Error('请允许本地存储并重新登录')
            const audio = new AudioContext()
            ctx = audio
            output = ctx.createGain()
            output.gain.value = volume.value / 100
            output.connect(ctx.destination)
            await audio.resume()
            if (ctx !== audio) return
            await audio.audioWorklet.addModule(workletUrl)
            if (ctx !== audio) return
            ready = true
            join()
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

    function stopPlayback() {
        playing.forEach(source => source.stop())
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
            if (!connected) warn('C++ 话音桥接未连接，恢复后可重新按住')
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
            if (!joined.value) return
            // 保留 C++ 控制台独立测试音。公共组优先，测试音永不进入组内录音。
            if (p.relay !== 'group' && (tx || rx || !p.callId?.startsWith('cpp-voice-'))) return
            if (rx) stopPlayback()
            if (tx) release(true)
            rx = { id: p.callId, seq: 0 }
        },
        voiceFrame(p) {
            if (!rx || p.callId !== rx.id || p.seq !== rx.seq) return
            rx.seq++
            if (ctx.state !== 'running') return warn('浏览器限制播放，请重新开启实时话音', true)
            const pcm = decodeAlaw(base64ToBytes(p.frame))
            const buffer = ctx.createBuffer(1, pcm.length, ALAW_AUDIO.sampleRate)
            const data = buffer.getChannelData(0)
            for (let i = 0; i < pcm.length; i++) data[i] = pcm[i] / 32768
            const source = ctx.createBufferSource()
            source.buffer = buffer
            source.connect(output)
            playing.add(source)
            source.onended = () => playing.delete(source)
            if (nextTime < ctx.currentTime + 0.01) nextTime = ctx.currentTime + 0.08
            source.start(nextTime)
            if (rx.seq === 1) onReceive(true, p.relay === "group")
            nextTime += buffer.duration
        },
        voiceStop(p) {
            if (tx?.request === p.request && p.request) release(false, false)
            if (rx?.id !== p.callId) return
            rx = null
            onReceive(false)
            if (p.interrupted) stopPlayback()
        },
    }
    Object.entries(events).forEach(([type, fn]) => socket.on(type, fn))
    function dispose() {
        disable()
        Object.entries(events).forEach(([type, fn]) => socket.off(type, fn))
    }
    return { enable, disable, dispose, press, release, joined, pending, bridgeOnline,
        setVolume(v) { if (output) output.gain.value = v / 100 } }
}
