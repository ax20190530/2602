import { parseJsonSafe } from './jsonSafe'

class SocketService {
    constructor() {
        this.ws = null
        this.url = ''
        this.isConnected = false
        this.reconnectTimer = null
        this.heartbeatTimer = null
        this.listeners = {} // 存储不同消息类型的回调
        this.isManualClose = false
    }

    // 初始化并连接
    connect(url) {
        if (this.ws && (this.ws.readyState === WebSocket.OPEN || this.ws.readyState === WebSocket.CONNECTING)) {
            return
        }
        if (this.reconnectTimer) {
            clearTimeout(this.reconnectTimer)
            this.reconnectTimer = null
        }

        this.url = url
        this.isManualClose = false

        try {
            this.ws = new WebSocket(url)
            this.initEvent()
        } catch (e) {
            console.error('WebSocket 连接失败:', e)
            this.reconnect()
        }
    }

    initEvent() {
        const ws = this.ws

        ws.onopen = () => {
            if (this.ws !== ws) return
            console.log('WebSocket 已连接')
            this.isConnected = true
            if (this.reconnectTimer) {
                clearTimeout(this.reconnectTimer)
                this.reconnectTimer = null
            }
            this.startHeartbeat() // 开启心跳
            this.emit('open') // 触发自定义的 open 事件
        }

        ws.onmessage = (event) => {
            if (this.ws !== ws) return
            try {
                const data = parseJsonSafe(event.data)
                // 后端返回格式：{ type: 'xxx', payload: {...} }

                if (data.type) {
                    this.emit(data.type, data.payload)
                } else {
                    this.emit('message', data)
                }
            } catch (e) {
                // 如果不是 JSON，直接作为普通字符串传递
                this.emit('message', event.data)
            }
        }

        ws.onclose = () => {
            if (this.ws !== ws) return
            console.log('WebSocket 已断开')
            this.isConnected = false
            this.ws = null
            this.stopHeartbeat()
            this.emit('close')

            if (!this.isManualClose) {
                this.reconnect() // 非手动关闭，尝试重连
            }
        }

        ws.onerror = (error) => {
            if (this.ws !== ws) return
            console.error('WebSocket 发生错误:', error)
            this.emit('error', error)
        }
    }

    // 断线重连机制
    reconnect() {
        if (this.reconnectTimer) return
        this.reconnectTimer = setTimeout(() => {
            // 必须先清空定时器标识，否则本次重连失败后 onclose 再次调用 reconnect() 会被直接跳过
            this.reconnectTimer = null
            console.log('尝试重连 WebSocket...')
            this.connect(this.url)
        }, 3000) // 3秒后重连
    }

    // 心跳机制 (防止连接因长时间闲置被代理服务器断开)
    startHeartbeat() {
        this.stopHeartbeat()
        this.heartbeatTimer = setInterval(() => {
            if (this.isConnected) {
                this.send({ type: 'ping', payload: Date.now() })
            }
        }, 15000) // 每 15 秒发送一次心跳
    }

    stopHeartbeat() {
        if (this.heartbeatTimer) {
            clearInterval(this.heartbeatTimer)
            this.heartbeatTimer = null
        }
    }

    // 发送数据
    send(data) {
        if (this.isConnected && this.ws.readyState === WebSocket.OPEN) {
            const message = typeof data === 'string' ? data : JSON.stringify(data)
            this.ws.send(message)
        } else {
            console.warn('WebSocket 未连接，消息发送失败')
        }
    }

    // 手动断开
    close() {
        this.isManualClose = true
        if (this.ws) {
            this.ws.close()
        }
        this.stopHeartbeat()
        clearTimeout(this.reconnectTimer)
        this.reconnectTimer = null
    }

    // === 发布订阅机制 ===
    on(event, callback) {
        if (!this.listeners[event]) {
            this.listeners[event] = []
        }
        this.listeners[event].push(callback)
    }

    off(event, callback) {
        if (!this.listeners[event]) return
        if (callback) {
            this.listeners[event] = this.listeners[event].filter(cb => cb !== callback)
        } else {
            delete this.listeners[event]
        }
    }

    emit(event, data) {
        if (this.listeners[event]) {
            this.listeners[event].forEach(callback => callback(data))
        }
    }
}

// 导出单例
export const socket = new SocketService()