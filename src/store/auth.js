import { defineStore } from 'pinia'
import { computed, ref } from 'vue'
import { login as loginApi } from '@/api/auth'
import { SESSION_KEY, getToken, setToken, clearAuth, onAuthCleared } from '@/utils/authToken'

const LANDING = {
    admin: '/admin',
    operator: '/console',
}

// 读取本地会话：用户信息存 sessionStorage，token 存 localStorage
function readSession() {
    try {
        const raw = sessionStorage.getItem(SESSION_KEY)
        const user = raw ? JSON.parse(raw) : null
        if (!user) return null
        // 凭证已失效时视为未登录
        return getToken() ? user : null
    } catch (error) {
        return null
    }
}

export const useAuthStore = defineStore('auth', () => {
    const user = ref(readSession())

    // 请求拦截到 40101 时同步清理内存中的登录态，避免路由守卫在登录页与业务页之间来回跳转
    onAuthCleared(() => {
        user.value = null
    })

    const role = computed(() => user.value?.role || null)
    const isAuthenticated = computed(() => Boolean(user.value))
    const landingPath = computed(() => LANDING[role.value] || '/login')

    /**
     * 登录：调用 POST /auth/login
     * @param {string} identity 登录身份（仅用于界面提示，实际身份以后端返回为准）
     * @param {string} account 账号
     * @param {string} password 密码
     */
    async function login(identity, account, password) {
        const data = await loginApi({ username: String(account).trim(), password })
        if (!data?.token) throw new Error('登录返回数据缺少 token')

        setToken(data.token)
        const info = data.user || {}
        user.value = {
            id: info.id,
            username: info.username || identity,
            // 沿用原有字段名 name，界面无需改动
            name: info.realName || info.username || identity,
            role: info.role,
            radioId: info.radioCode || '',
        }
        sessionStorage.setItem(SESSION_KEY, JSON.stringify(user.value))
        return user.value
    }

    function logout() {
        user.value = null
        clearAuth()
    }

    return { user, role, isAuthenticated, landingPath, login, logout }
})
