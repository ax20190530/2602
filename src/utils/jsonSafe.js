/**
 * JSON 大整数安全解析
 * ------------------------------------------------------------------
 * 后端主键使用雪花算法（19 位 Long），直接 JSON.parse 会丢失精度
 * （例如 2130256509420986370 → 2130256509420986400），导致
 * 已读 / 收藏 / 删除等按 id 的接口调用命中不到记录。
 *
 * 这里在解析前把长整型 id 字段转成字符串，业务侧统一按字符串处理 id。
 */

/** 需要保护的 id 类字段（值为 16 位以上整数时才转换） */
const BIG_ID_RE = /("(?:id|radioId|userId|senderId|receiverId|parentId|messageId|transferId|nodeId)"\s*:\s*)(-?\d{16,})/g

/**
 * 解析 JSON 文本，保留长整型 id 的精度
 * @param {string} text
 * @returns {any}
 */
export function parseJsonSafe(text) {
    if (typeof text !== 'string') return text
    return JSON.parse(text.replace(BIG_ID_RE, '$1"$2"'))
}
