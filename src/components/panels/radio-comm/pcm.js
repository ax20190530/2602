export function pcmToWavBlob(buffer, sampleRate = 16000) {
    const data = new Uint8Array(buffer)
    const header = new ArrayBuffer(44)
    const view = new DataView(header)
    const writeTag = (offset, tag) => {
        for (let i = 0; i < tag.length; i += 1) view.setUint8(offset + i, tag.charCodeAt(i))
    }
    writeTag(0, 'RIFF')
    view.setUint32(4, 36 + data.length, true)
    writeTag(8, 'WAVE')
    writeTag(12, 'fmt ')
    view.setUint32(16, 16, true)
    view.setUint16(20, 1, true)
    view.setUint16(22, 1, true)
    view.setUint32(24, sampleRate, true)
    view.setUint32(28, sampleRate * 2, true)
    view.setUint16(32, 2, true)
    view.setUint16(34, 16, true)
    writeTag(36, 'data')
    view.setUint32(40, data.length, true)
    return new Blob([header, buffer], { type: 'audio/wav' })
}

// ArrayBuffer → Base64（分块转二进制字符串，避免大文件参数过多导致栈溢出）
