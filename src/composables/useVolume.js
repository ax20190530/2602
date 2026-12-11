import { ref, watch } from 'vue'

// 跨组件共享的话音音量（0-100）：同时作用于 PTT 按键音与通讯记录语音回放
const STORAGE_KEY = 'jtx-voice-volume'

function readStoredVolume() {
    const storedText = localStorage.getItem(STORAGE_KEY)
    if (storedText === null) return 70
    const stored = Number(storedText)
    return Number.isFinite(stored) ? Math.min(100, Math.max(0, stored)) : 70
}

const volume = ref(readStoredVolume())

watch(volume, (value) => {
    localStorage.setItem(STORAGE_KEY, String(value))
})

export function useVolume() {
    return { volume }
}
