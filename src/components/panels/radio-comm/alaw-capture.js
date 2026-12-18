// 8 kHz / 单声道 / 20 ms（160 样本）采集：把设备原始采样率线性插值重采样到 8 kHz
class AlawCapture extends AudioWorkletProcessor {
  constructor(options) {
    super()
    const opts = (options && options.processorOptions) || {}
    this.targetRate = opts.targetRate || 8000
    this.frameSize = opts.frameSize || 160
    this.ratio = sampleRate / this.targetRate
    this.pos = 0
    this.offset = 0
    this.frame = new Int16Array(this.frameSize)
    this.last = 0
  }

  process(inputs) {
    const channel = inputs[0] && inputs[0][0]
    if (!channel || !channel.length) return true

    while (this.pos < channel.length) {
      const index = Math.floor(this.pos)
      const frac = this.pos - index
      const current = channel[index] === undefined ? this.last : channel[index]
      const next = channel[index + 1] === undefined ? current : channel[index + 1]
      const sample = current + (next - current) * frac
      this.last = next

      const clamped = Math.max(-1, Math.min(1, sample))
      this.frame[this.offset++] = Math.round(clamped * 32767)
      if (this.offset === this.frameSize) {
        this.port.postMessage(this.frame.buffer, [this.frame.buffer])
        this.frame = new Int16Array(this.frameSize)
        this.offset = 0
      }
      this.pos += this.ratio
    }
    this.pos -= channel.length
    return true
  }
}

registerProcessor('alaw-capture', AlawCapture)
