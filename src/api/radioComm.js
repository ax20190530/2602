/**
 * 电台台站与通信消息接口（Spring Boot）
 * ------------------------------------------------------------------
 * 注意：分页入参后端为 pageNum/pageSize（见 PageQuery），
 * 出参 PageResult 字段为 { records, total, pageNum, pageSize, pages }。
 */
import { request } from './http'

/* ========================= 电台台站 ========================= */

/**
 * 电台列表 GET /radios/list
 * @returns {Promise<Array<object>>} 字段见 RadioStation 实体
 */
export function listRadios() {
    return request({ url: '/radios/list' })
}

/**
 * 电台分页 GET /radios
 * @param {{pageNum?:number,pageSize?:number,keyword?:string,status?:string}} params
 */
export function pageRadios(params) {
    return request({ url: '/radios', params })
}

/* ========================= 通信消息 ========================= */

/**
 * 消息分页 GET /messages（按 sentAt 倒序）
 * @param {{pageNum?:number,pageSize?:number,msgType?:string,radioCode?:string,keyword?:string,favorite?:boolean,readFlag?:boolean,direction?:'send'|'receive',peerName?:string,startTime?:string,endTime?:string}} params
 * @returns {Promise<{records:Array<object>,total:number,pageNum:number,pageSize:number,pages:number}>}
 */
export function pageMessages(params) {
    return request({ url: '/messages', params })
}

/** 未读消息数 GET /messages/unread-count */
export function countUnreadMessages() {
    return request({ url: '/messages/unread-count' })
}

/**
 * 发送消息 POST /messages
 * @param {object} data { msgType, content, duration, fileSize, mediaUrl, mimeType, sampleRate, area, longitude, latitude, accuracy, mentions, quoteContent }
 * @returns {Promise<object>} 落库后的消息记录
 */
export function sendMessage(data) {
    return request({ url: '/messages', method: 'post', data })
}

/** 标记已读 PUT /messages/{id}/read */
export function markMessageRead(id) {
    return request({ url: `/messages/${id}/read`, method: 'put' })
}

/**
 * 话音通话记录 POST /messages/call-record
 * 对讲结束后落库一条接收方向的话音记录，后端会通过 WebSocket 广播。
 * @param {{radioCode?:string,radioName?:string,duration:string,fileSize?:string,mimeType?:string,sampleRate?:string,content?:string}} data
 * @returns {Promise<object>} 落库后的消息记录
 */
export function recordCall(data) {
    return request({ url: '/messages/call-record', method: 'post', data })
}

/**
 * 电台业务数据下发 POST /radio/data
 * 后端经 C++ 桥接（127.0.0.1:9100）转为 FPGA 发送帧。
 * @param {{text?:string, content?:string, payload?:string}} data text/content 为文本，payload 为 Base64 二进制
 * @returns {Promise<{forwarded:boolean, bytes:number, frames:number}>}
 */
export function sendRadioData(data) {
    return request({ url: '/radio/data', method: 'post', data })
}

/**
 * 上传前台话音文件到 C++ 桥接 POST /radio/voice-file
 * 桥接端会打印文件前 100 字节，并按原文件名/原格式保存到本地。
 * @param {{fileName:string, payload:string}} data payload 为文件内容 Base64
 * @returns {Promise<{forwarded:boolean, fileName:string, bytes:number, first100Hex:string, first100Ascii:string, savedPath:string}>}
 */
export function sendRadioVoiceFile(data) {
    return request({ url: '/radio/voice-file', method: 'post', data })
}

/** 电台桥接状态 GET /radio/status */
export function radioBridgeStatus() {
    return request({ url: '/radio/status' })
}

/**
 * 收藏/取消收藏 PUT /messages/{id}/favorite?value=true|false
 * @param {number|string} id
 * @param {boolean} value
 */
export function favoriteMessage(id, value) {
    return request({ url: `/messages/${id}/favorite`, method: 'put', params: { value } })
}

/** 删除单条 DELETE /messages/{id} */
export function deleteMessage(id) {
    return request({ url: `/messages/${id}`, method: 'delete' })
}

/**
 * 批量删除 DELETE /messages/batch
 * @param {Array<number>} ids
 */
export function deleteMessages(ids) {
    return request({ url: '/messages/batch', method: 'delete', data: { ids } })
}
