// 同一账号可在不同电脑使用。原始随机标识不放在 URL 或可分享的消息中。
export function voiceDevice() {
    try {
        const key = 'sincgars.voice.device'
        let id = localStorage.getItem(key)
        if (!/^[a-f0-9]{64}$/.test(id || '')) {
            id = Array.from(crypto.getRandomValues(new Uint8Array(32)), n => n.toString(16).padStart(2, '0')).join('')
            localStorage.setItem(key, id)
        }
        return id
    } catch {
        return ''
    }
}
