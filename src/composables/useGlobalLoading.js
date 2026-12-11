/**
 * 全局加载态
 * ------------------------------------------------------------------
 * 多个来源可同时请求加载（路由切换、手动调用），用 Set 做来源去重：
 * - 只有全部来源结束后才隐藏
 * - 最短显示 320ms，避免闪一下就消失
 */

import { computed, ref } from 'vue'

/** 最短显示时长（毫秒） */
const MIN_DURATION = 320

const sources = ref(new Set())
const visible = ref(false)
const loadingText = ref('数据加载中…')

let shownAt = 0
let hideTimer = null
let pendingText = ''

/**
 * 开始加载
 * @param {string} key 来源标识（同一来源重复调用不会叠加）
 * @param {string} [text] 遮罩文案
 */
export function startLoading(key = 'manual', text = '') {
    if (hideTimer) {
        clearTimeout(hideTimer)
        hideTimer = null
    }
    if (text) pendingText = text
    if (!sources.value.has(key)) {
        const next = new Set(sources.value)
        next.add(key)
        sources.value = next
    }
    if (!visible.value) {
        shownAt = Date.now()
        loadingText.value = pendingText || '数据加载中…'
        visible.value = true
    }
}

/**
 * 结束加载
 * @param {string} key 来源标识
 */
export function stopLoading(key = 'manual') {
    if (!sources.value.has(key)) return
    const next = new Set(sources.value)
    next.delete(key)
    sources.value = next
    if (next.size > 0) return

    const rest = MIN_DURATION - (Date.now() - shownAt)
    if (rest > 0) {
        hideTimer = setTimeout(() => {
            hideTimer = null
            if (sources.value.size === 0) visible.value = false
        }, rest)
    } else {
        visible.value = false
    }
}

/**
 * 包裹一个 Promise：执行期间显示加载态，结束（成功或失败）后关闭
 * @param {Promise} task
 * @param {string} [key]
 * @param {string} [text]
 */
export function withLoading(task, key = 'manual', text = '') {
    startLoading(key, text)
    return Promise.resolve(task).finally(() => stopLoading(key))
}

export function useGlobalLoading() {
    return {
        visible: computed(() => visible.value),
        loadingText: computed(() => loadingText.value),
        startLoading,
        stopLoading,
        withLoading,
    }
}
