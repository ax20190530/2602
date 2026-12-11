import { computed, ref } from 'vue'

const STORAGE_KEY = 'theme'
const isDark = ref(localStorage.getItem(STORAGE_KEY) === 'dark')

function applyTheme(dark) {
    const root = document.documentElement
    root.classList.toggle('dark', dark)
    root.classList.toggle('dark-theme', dark)
    localStorage.setItem(STORAGE_KEY, dark ? 'dark' : 'light')
}

applyTheme(isDark.value)

export function useTheme() {
    const themeLabel = computed(() => (isDark.value ? '白昼模式' : '战术暗色'))

    function toggleTheme() {
        isDark.value = !isDark.value
        applyTheme(isDark.value)
    }

    function setTheme(dark) {
        isDark.value = Boolean(dark)
        applyTheme(isDark.value)
    }

    return { isDark, themeLabel, toggleTheme, setTheme }
}
