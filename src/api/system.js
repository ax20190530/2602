/**
 * 设备配置 / 用户 / 文件传输接口（Spring Boot）
 */
import { request } from './http'

/* ========================= 工作配置 ========================= */

/** 查询工作配置 GET /config/work */
export function getWorkConfig() {
    return request({ url: '/config/work' })
}

/**
 * 更新工作配置 PUT /config/work
 * @param {{waveform:string,messageMode:'voice'|'data',rateBps:number,radioVersion:string,fskDeviationKhz:number,joinMode:string,channel:number}} data
 */
export function updateWorkConfig(data) {
    return request({ url: '/config/work', method: 'put', data })
}

/* ========================= 网络配置 ========================= */

/** 查询网络配置 GET /config/network */
export function getNetworkConfig() {
    return request({ url: '/config/network' })
}

/**
 * 更新网络配置 PUT /config/network
 * @param {{ip:string,netmask:string,gateway:string,mac:string}} data
 */
export function updateNetworkConfig(data) {
    return request({ url: '/config/network', method: 'put', data })
}

/* ========================= 系统状态与告警 ========================= */

/** 查询系统状态快照 GET /system/status */
export function getSystemStatus() {
    return request({ url: '/system/status' })
}

/**
 * 查询最近告警记录 GET /system/alarms
 * @param {number} [limit=20] 返回条数，1-100
 */
export function listSystemAlarms(limit = 20) {
    return request({ url: '/system/alarms', params: { limit } })
}

/** 清空告警记录 DELETE /system/alarms */
export function clearSystemAlarms() {
    return request({ url: '/system/alarms', method: 'delete' })
}

/* ========================= 用户管理 ========================= */

/**
 * 用户分页 GET /users
 * @param {{pageNum?:number,pageSize?:number,keyword?:string,role?:string,status?:number}} params
 */
export function pageUsers(params) {
    return request({ url: '/users', params })
}

/* ========================= 文件传输 ========================= */

/**
 * 文件传输分页 GET /file-transfers
 * @param {{pageNum?:number,pageSize?:number,keyword?:string,direction?:string,state?:string}} params
 */
export function pageFileTransfers(params) {
    return request({ url: '/file-transfers', params })
}
