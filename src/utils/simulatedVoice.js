// 模拟"对讲机通话"音频合成器 —— 用 OfflineAudioContext 渲染一段像真实话音的波形
// 输出 WAV 格式 Blob，src 为空的 audio 记录直接用它播放就能"有声音"

function encodeWav(sampleRate, channelData) {
    const bytesPerSample = 2 // 16-bit PCM
    const numChannels = channelData.length
    const numSamples = channelData[0].length
    const blockAlign = numChannels * bytesPerSample
    const byteRate = sampleRate * blockAlign
    const dataSize = numSamples * blockAlign
    const buffer = new ArrayBuffer(44 + dataSize)
    const view = new DataView(buffer)

    const writeStr = (offset, str) => { for (let i = 0; i < str.length; i += 1) view.setUint8(offset + i, str.charCodeAt(i)) }
    writeStr(0, 'RIFF')
    view.setUint32(4, 36 + dataSize, true)
    writeStr(8, 'WAVE')
    writeStr(12, 'fmt ')
    view.setUint32(16, 16, true) // fmt chunk size
    view.setUint16(20, 1, true) // PCM format
    view.setUint16(22, numChannels, true)
    view.setUint32(24, sampleRate, true)
    view.setUint32(28, byteRate, true)
    view.setUint16(32, blockAlign, true)
    view.setUint16(34, bytesPerSample * 8, true)
    writeStr(36, 'data')
    view.setUint32(40, dataSize, true)

    const step = numChannels
    let o = 44
    for (let i = 0; i < numSamples; i += 1) {
        for (let ch = 0; ch < numChannels; ch += 1) {
            const s = Math.max(-1, Math.min(1, channelData[ch][i]))
            view.setInt16(o, s < 0 ? s * 0x8000 : s * 0x7fff, true)
            o += 2
        }
    }
    return new Blob([buffer], { type: 'audio/wav' })
}

/**
 * 渲染一段"模拟对讲通话"的 WAV Blob
 * @param {number} durationSec 目标时长（秒），实际可能略有出入
 * @returns {Blob} audio/wav blob，可用 URL.createObjectURL() 生成 src
 */
export async function renderSimulatedSpeech(durationSec = 8) {
    const sampleRate = 16000
    const offline = new OfflineAudioContext(1, Math.ceil(sampleRate * durationSec), sampleRate)
    const now = 0

    // 1. 白噪声 buffer（比 durationSec 多 0.2 秒余量）
    const noiseLen = Math.ceil(sampleRate * (durationSec + 0.2))
    const noiseBuf = offline.createBuffer(1, noiseLen, sampleRate)
    const noiseData = noiseBuf.getChannelData(0)
    for (let i = 0; i < noiseLen; i += 1) noiseData[i] = Math.random() * 2 - 1

    const noise = offline.createBufferSource()
    noise.buffer = noiseBuf
    noise.start(now)

    // 2. 带通滤波：模拟对讲机 300–3200Hz 话音频段
    const filter = offline.createBiquadFilter()
    filter.type = 'bandpass'
    filter.frequency.value = 900
    filter.Q.value = 0.65

    // 3. 随机断句包络：模拟"说话 1–3s → 停顿 0.6–1.2s → 再说话..."
    const envelope = offline.createGain()
    let cursor = 0
    let state = 'on'
    while (cursor < durationSec) {
        const onLen = state === 'on' ? 0.8 + Math.random() * 2.2 : 0
        const offLen = state === 'off' ? 0.5 + Math.random() * 0.9 : 0
        if (state === 'on') {
            envelope.gain.setValueAtTime(0.0001, now + cursor)
            envelope.gain.exponentialRampToValueAtTime(0.28, now + cursor + 0.03) // 快速起音
            envelope.gain.setValueAtTime(0.28, now + cursor + Math.max(0.1, onLen - 0.08))
            envelope.gain.exponentialRampToValueAtTime(0.0001, now + cursor + onLen) // 快速收尾
            cursor += onLen
            state = 'off'
        } else {
            // off 段静音
            cursor += offLen
            state = 'on'
        }
    }
    // 整体 30ms 淡入 + 末 200ms 淡出，避免突然切到/切走生硬
    envelope.gain.setValueAtTime(0.0001, now)
    envelope.gain.exponentialRampToValueAtTime(0.22, now + 0.03)
    envelope.gain.setValueAtTime(envelope.gain.value, now + durationSec - 0.2)
    envelope.gain.exponentialRampToValueAtTime(0.0001, now + durationSec)

    noise.connect(filter)
    filter.connect(envelope)
    envelope.connect(offline.destination)

    const rendered = await offline.startRendering()
    return encodeWav(sampleRate, [rendered.getChannelData(0)])
}

/**
 * 流式"模拟通话"实时发声 —— 用于全屏接听浮层期间
 * 边生成边播，持续运行直到 stop() 被调用
 * @param {AudioContext} ctx 外部 audioCtx（RadioComposer 里已经有一个）
 * @param {object} opts { volume: number }
 * @returns {{ stop: () => void, updateVolume: (v: number) => void }}
 */
export function playSimulatedSpeechStream(ctx, opts = {}) {
    if (!ctx) return { stop: () => {} }
    if (ctx.state === 'suspended') ctx.resume()

    // 构造环形 buffer source：不断生成新的白噪声片段 + 断句包络
    const sampleRate = ctx.sampleRate
    const filter = ctx.createBiquadFilter()
    filter.type = 'bandpass'
    filter.frequency.value = 900
    filter.Q.value = 0.65

    const envelope = ctx.createGain()
    envelope.gain.value = 0

    const masterGain = ctx.createGain()
    masterGain.gain.value = ((opts.volume ?? 70) / 100) * 0.3

    filter.connect(envelope)
    envelope.connect(masterGain)
    masterGain.connect(ctx.destination)

    let active = true
    let scheduledNodes = []

    // 每 0.5 秒一段：说话/静音随机节奏
    function scheduleNext() {
        if (!active || !ctx) return
        const isSilence = Math.random() < 0.35 // 35% 概率静音段
        const segLen = isSilence ? (0.4 + Math.random() * 0.8) : (0.7 + Math.random() * 2.0)
        const segSamples = Math.floor(segLen * sampleRate)
        const noiseBuf = ctx.createBuffer(1, segSamples, sampleRate)
        const data = noiseBuf.getChannelData(0)
        for (let i = 0; i < segSamples; i += 1) data[i] = Math.random() * 2 - 1

        const src = ctx.createBufferSource()
        src.buffer = noiseBuf
        src.start()
        scheduledNodes.push(src)

        const startGain = isSilence ? 0.0001 : 0.0001
        const peakGain = isSilence ? 0.0001 : 0.22
        const t = ctx.currentTime
        envelope.gain.cancelScheduledValues(t)
        envelope.gain.setValueAtTime(startGain, t)
        if (!isSilence) {
            envelope.gain.exponentialRampToValueAtTime(peakGain, t + 0.04)
            envelope.gain.setValueAtTime(peakGain, t + Math.max(0.08, segLen - 0.15))
        }
        envelope.gain.exponentialRampToValueAtTime(0.0001, t + segLen - 0.02)

        src.onended = () => {
            scheduledNodes = scheduledNodes.filter(n => n !== src)
            src.disconnect()
        }
        setTimeout(scheduleNext, Math.floor(segLen * 1000) - 50)
    }

    scheduleNext()

    return {
        stop() {
            active = false
            try { envelope.gain.cancelScheduledValues(ctx.currentTime) } catch (_) {}
            envelope.gain.setValueAtTime(envelope.gain.value, ctx.currentTime)
            envelope.gain.exponentialRampToValueAtTime(0.0001, ctx.currentTime + 0.08)
            setTimeout(() => {
                scheduledNodes.forEach(n => { try { n.stop() } catch (_) {} try { n.disconnect() } catch (_) {} })
                scheduledNodes = []
            }, 150)
        },
        updateVolume(volumePercent) {
            masterGain.gain.value = ((volumePercent ?? 70) / 100) * 0.3
        },
    }
}
