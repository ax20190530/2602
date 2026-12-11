/**
 * 登录凭证存储
 * ------------------------------------------------------------------
 * token 与用户信息分开存放：
 * - token 放 localStorage，供 src/api/http.js 的请求拦截器读取（刷新页面后仍可续用）
 * - 用户信息沿用原有 sessionStorage 键 jtrs_auth，关闭标签页即退出
 */

/** token 存储键 */
export const TOKEN_KEY = 'jtrs_token'
/** 用户信息存储键（沿用原有键名，避免影响已有逻辑） */
export const SESSION_KEY = 'jtrs_auth'

/** 读取 token，异常环境（无 localStorage）返回空串 */
export function getToken() {
    try {
        return localStorage.getItem(TOKEN_KEY) || ''
    } catch (error) {
        return ''
    }
}

/** 写入 token；传空值等同于清除 */
export function setToken(token) {
    try {
        if (token) localStorage.setItem(TOKEN_KEY, token)
        else localStorage.removeItem(TOKEN_KEY)
    } catch (error) {
        // 隐私模式等场景下写入失败，忽略即可
    }
}

/** 登录失效监听器：供 store 同步内存中的登录状态 */
const listeners = new Set()

/**
 * 注册登录失效回调（token 被清理时触发）
 * @param {Function} handler
 */
export function onAuthCleared(handler) {
    listeners.add(handler)
}

/** 清除 token 与用户信息（登录失效时统一调用） */
export function clearAuth() {
    try {
        localStorage.removeItem(TOKEN_KEY)
        sessionStorage.removeItem(SESSION_KEY)
    } catch (error) {
        // 忽略存储异常
    }
    listeners.forEach((handler) => {
        try {
            handler()
        } catch (error) {
            // 回调异常不影响清理流程
        }
    })
}
