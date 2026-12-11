/**
 * WebSocket 实时通道（对接 /socket）
 * ------------------------------------------------------------------
 * 服务端事件：{ event, event_id, ts, data }
 * 客户端动作：{ action: 'ping' | 'snapshot' | 'subscribe' | 'unsubscribe' }
 * 地址由 src/api/config.js 的 apiBaseUrl 自动推导，无需单独配置 IP。
 */
import { buildSocketUrl } from './config'

export const RADIO_TOPICS = ['status', 'config', 'data', 'file', 'link', 'request']

export class RadioSocket {
  constructor() {
    this.ws = null
    this.url = ''
    this.connected = false
    this.listeners = new Map()
    this.retry = 0
    this.manualClose = false
    this.retryTimer = null
    this.pingTimer = null
  }

  /** 订阅事件，返回取消函数；'*' 可监听全部事件 */
  on(event, handler) {
    if (!this.listeners.has(event)) this.listeners.set(event, new Set())
    this.listeners.get(event).add(handler)
    return () => this.off(event, handler)
  }

  off(event, handler) {
    const set = this.listeners.get(event)
    if (set) set.delete(handler)
  }

  emit(event, payload) {
    this.listeners.get(event)?.forEach((handler) => handler(payload))
    if (event !== '*') this.listeners.get('*')?.forEach((handler) => handler({ event, payload }))
  }

  connect(url = buildSocketUrl()) {
    if (this.ws && (this.ws.readyState === WebSocket.OPEN || this.ws.readyState === WebSocket.CONNECTING)) return

    this.url = url
    this.manualClose = false

    try {
      this.ws = new WebSocket(url)
    } catch (err) {
      this.emit('socket_error', err)
      this.scheduleReconnect()
      return
    }

    this.ws.onopen = () => {
      this.connected = true
      this.retry = 0
      this.startPing()
      this.emit('open', { url: this.url })
    }

    this.ws.onmessage = (message) => {
      let envelope = null
      try {
        envelope = JSON.parse(message.data)
      } catch {
        this.emit('raw', message.data)
        return
      }
      const name = envelope?.event || 'raw'
      this.emit(name, envelope)
    }

    this.ws.onclose = () => {
      this.connected = false
      this.stopPing()
      this.emit('close', { url: this.url })
      if (!this.manualClose) this.scheduleReconnect()
    }

    this.ws.onerror = (err) => this.emit('socket_error', err)
  }

  scheduleReconnect() {
    if (this.retryTimer) return
    const delay = Math.min(30000, 1000 * 2 ** this.retry)
    this.retry += 1
    this.retryTimer = setTimeout(() => {
      this.retryTimer = null
      this.connect(this.url)
    }, delay)
  }

  startPing() {
    this.stopPing()
    this.pingTimer = setInterval(() => this.ping(), 20000)
  }

  stopPing() {
    if (this.pingTimer) clearInterval(this.pingTimer)
    this.pingTimer = null
  }

  send(payload) {
    if (!this.connected || this.ws?.readyState !== WebSocket.OPEN) {
      throw new Error('WebSocket 未连接，指令未发送')
    }
    this.ws.send(JSON.stringify(payload))
  }

  ping() {
    if (this.connected) this.send({ action: 'ping' })
  }

  snapshot() {
    this.send({ action: 'snapshot' })
  }

  /** 替换当前订阅集合（非追加） */
  subscribe(topics = RADIO_TOPICS) {
    this.send({ action: 'subscribe', topics })
  }

  unsubscribe(topics = []) {
    this.send({ action: 'unsubscribe', topics })
  }

  close() {
    this.manualClose = true
    this.stopPing()
    if (this.retryTimer) clearTimeout(this.retryTimer)
    this.retryTimer = null
    this.ws?.close()
    this.ws = null
    this.connected = false
  }
}

export const radioSocket = new RadioSocket()
