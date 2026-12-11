/**
 * 跳频集与密钥管理接口（Spring Boot）
 * ------------------------------------------------------------------
 * 后端只保存文件元数据与自定义频点，不保存加密内容与密钥密码。
 */
import { request } from './http'

/**
 * 信道 01-07 跳频集状态 GET /hopsets/channels
 * @returns {Promise<Array<{channelNo:number,type:string,name:string,fileName:string,freqCount:number,status:string,updatedAt:string,freqs:number[]}>>}
 */
export function getChannelHopsets() {
    return request({ url: '/hopsets/channels' })
}

/**
 * 导入标准信道 01-06 加密跳频集文件（只登记元数据）
 * POST /hopsets/standard/{channelNo}
 * @param {number} channelNo 1-6
 * @param {{fileName:string,freqCount?:number}} data
 */
export function importStandardHopset(channelNo, data) {
    return request({ url: `/hopsets/standard/${channelNo}`, method: 'post', data })
}

/**
 * 保存信道 07 自定义跳频集 PUT /hopsets/custom
 * @param {{fileName?:string,freqs:number[]}} data 频点单位 kHz
 */
export function saveCustomHopset(data) {
    return request({ url: '/hopsets/custom', method: 'put', data })
}

/** 当前密钥库状态 GET /keys */
export function getKeyStore() {
    return request({ url: '/keys' })
}

/**
 * 上传密钥文件（只登记文件名，密码不传输） POST /keys/upload
 * @param {{fileName:string}} data
 */
export function uploadKeyFile(data) {
    return request({ url: '/keys/upload', method: 'post', data })
}
