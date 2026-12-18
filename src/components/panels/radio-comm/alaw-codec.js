/**
 * G.711 A-law 编解码（8 kHz / 8 bit / 单声道，64 kbit/s）
 * 参考 ITU-T G.711：16 bit 线性 PCM <-> 8 bit A-law
 */

const ALAW_BIAS = 0x84
const ALAW_CLIP = 32635

/** 单个 16 bit 线性样本 -> A-law 字节 */
export function encodeSample(sample) {
    let value = sample
    let sign = (value >> 8) & 0x80
    if (sign !== 0) value = -value
    if (value > ALAW_CLIP) value = ALAW_CLIP
    if (sign !== 0) value -= 8
    else value += 8

    let exponent = 7
    for (let mask = 0x4000; (value & mask) === 0 && exponent > 0; exponent -= 1, mask >>= 1) {
        // 找到最高有效位
    }
    const mantissa = (value >> (exponent + 3)) & 0x0f
    return (sign | (exponent << 4) | mantissa) ^ 0x55
}

/** A-law 字节 -> 16 bit 线性样本 */
export function decodeSample(alaw) {
    const value = (alaw ^ 0x55) & 0xff
    const sign = value & 0x80
    const exponent = (value >> 4) & 0x07
    let sample = ((value & 0x0f) << 4) + 8
    if (exponent !== 0) sample = (sample + 0x100) << (exponent - 1)
    else sample <<= 1
    return sign !== 0 ? -sample : sample
}

/** Int16Array -> Uint8Array（A-law） */
export function encodeAlaw(pcm) {
    const out = new Uint8Array(pcm.length)
    for (let i = 0; i < pcm.length; i += 1) out[i] = encodeSample(pcm[i])
    return out
}

/** Uint8Array（A-law）-> Int16Array */
export function decodeAlaw(alaw) {
    const out = new Int16Array(alaw.length)
    for (let i = 0; i < alaw.length; i += 1) out[i] = decodeSample(alaw[i])
    return out
}

/** Uint8Array -> base64（分块，避免超长参数栈溢出） */
export function bytesToBase64(bytes) {
    let binary = ''
    const chunk = 0x2000
    for (let i = 0; i < bytes.length; i += chunk) {
        binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk))
    }
    return btoa(binary)
}

/** base64 -> Uint8Array */
export function base64ToBytes(base64) {
    const binary = atob(base64)
    const out = new Uint8Array(binary.length)
    for (let i = 0; i < binary.length; i += 1) out[i] = binary.charCodeAt(i)
    return out
}

/** 采样率、帧长等约定，供发送端与接收端共用 */
export const ALAW_AUDIO = {
    sampleRate: 8000,
    frameSize: 160, // 20 ms
    frameBytes: 160, // 1 字节/样本
    bitRate: 64000,
}
