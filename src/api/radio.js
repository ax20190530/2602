/**
 * 显控 Python 后台接口封装（对接《显控Python_API_v1》）
 * ------------------------------------------------------------------
 * 所有函数均返回已解包的 data，失败抛出 ApiError（见 http.js）。
 * 基础地址、API Key、超时统一在 src/api/config.js 配置，本文件不出现任何 IP。
 */
import { request } from './http'

/* ========================= 系统信息 ========================= */

/**
 * 健康检查 GET /health
 * @returns {Promise<{service:string,version:string,transport:string,tcp_connected:boolean,radio_ip:string,radio_port:number,radio_online:boolean,radio_peer:string,last_seen_at:number}>}
 */
export function health() {
  return request({ url: '/health' })
}

/**
 * 设备信息 GET /device
 * @returns {Promise<{radio_ip:string,radio_port:number,transport:string,protocol_version:string,api_version:string,node_id:number,network_id:number,mac:string,online:boolean}>}
 */
export function device() {
  return request({ url: '/device' })
}

/**
 * TCP 对端 GET /network/peer
 * @returns {Promise<{ip:string,port:number,online:boolean,last_seen_at:number|null}>}
 */
export function peer() {
  return request({ url: '/network/peer' })
}

/**
 * 能力集 GET /capabilities
 * @returns {Promise<{work:object,tx_power_dbm:object,rx_attenuation_db:object,text_max_bytes:number,file_chunk_bytes:number,file_max_bytes:number}>}
 */
export function capabilities() {
  return request({ url: '/capabilities' })
}

/**
 * 配置快照 GET /config
 * @returns {Promise<{work:object|null,network:object|null,work_updated_at:number|null,network_updated_at:number|null}>}
 */
export function configSnapshot() {
  return request({ url: '/config' })
}

/* ========================= 工作配置 ========================= */

/**
 * 查询工作配置 GET /config/work（未收到配置报告时为 null）
 * @returns {Promise<{waveform:string,message_mode:string,rate_bps:number,radio_version:string,fsk_deviation_khz:number,join_mode:string,channel:number}|null>}
 */
export function getWorkConfig() {
  return request({ url: '/config/work' })
}

/**
 * 下发工作配置 POST /config/work（支持部分字段，每个字段一帧）
 * @param {{waveform?:string,message_mode?:'voice'|'data',rate_bps?:number,radio_version?:'export'|'domestic',fsk_deviation_khz?:5|10,join_mode?:'late'|'in_network',channel?:number}} payload channel 取值 1..6
 * @returns {Promise<{request_id:string,type:string,state:string,sent_at:number,finished_at:number|null,error:string|null,sent_fields:string[],reboot_required:boolean}>}
 */
export function setWorkConfig(payload) {
  return request({ url: '/config/work', method: 'post', data: payload })
}

/* ========================= 网络配置 ========================= */

/**
 * 查询网络配置 GET /config/network
 * @returns {Promise<{ip:string,netmask:string,gateway:string,mac:string}|null>}
 */
export function getNetworkConfig() {
  return request({ url: '/config/network' })
}

/**
 * 下发网络配置 POST /config/network（需重启生效）
 * @param {{ip:string,netmask:string,gateway:string,mac:string}} payload
 * @returns {Promise<{request_id:string,type:string,state:string,sent_fields:string[],reboot_required:boolean}>}
 */
export function setNetworkConfig(payload) {
  return request({ url: '/config/network', method: 'post', data: payload })
}

/* ========================= 数据下发 ========================= */

/**
 * 下发文本数据 POST /data/text（仅数据模式；UTF-8 ≤ 3996 字节）
 * @param {number} nodeId 0..65535
 * @param {string} text 文本内容
 * @returns {Promise<{request_id:string,type:string,state:string,node_id:number,bytes:number,frames_sent:number}>}
 */
export function sendText(nodeId, text) {
  return request({ url: '/data/text', method: 'post', data: { node_id: nodeId, text } })
}

/**
 * 下发文件 POST /data/file（仅入队，立即返回）
 * 话音模式仅支持 .wav/.pcm（8000Hz/16bit/单声道）；数据模式支持任意格式
 * @param {string} path 后台可访问的本地文件绝对路径
 * @param {number} nodeId 目标节点
 * @returns {Promise<{transfer_id:string,type:string,state:string,mode:string,node_id:number,path:string,file_name:string,total_bytes:number,chunks:number,sent_chunks:number,created_at:number,finished_at:number|null,error:string|null}>}
 */
export function sendFile(path, nodeId) {
  return request({ url: '/data/file', method: 'post', data: { path, node_id: nodeId } })
}

/**
 * 查询单个文件传输 GET /data/file/{transfer_id}
 * @param {string} transferId
 */
export function getFileTransfer(transferId) {
  return request({ url: `/data/file/${encodeURIComponent(transferId)}` })
}

/**
 * 查询文件传输列表 GET /data/file
 * @returns {Promise<{items:Array<object>}|object>}
 */
export function listFileTransfers() {
  return request({ url: '/data/file' })
}

/* ========================= 接收数据 ========================= */

/**
 * 最近一次接收数据 GET /data/latest（无数据时为 null）
 * @returns {Promise<{data_type:'text'|'file'|'location',node_id:number,text?:string,file_name?:string,file_size?:number,complete?:boolean,gps_valid?:boolean,latitude?:number,longitude?:number,altitude_m?:number,received_at?:number,message_id?:number,utc_time_ms?:number}|null>}
 */
export function getLatestData() {
  return request({ url: '/data/latest' })
}

/* ========================= 收端存储 / 时间 ========================= */

/**
 * 查询收端存储设置 GET /recv/storage
 * @returns {Promise<{enabled:boolean,path:string,type:'bin'|'text'|'json'}>}
 */
export function getRecvStorage() {
  return request({ url: '/recv/storage' })
}

/**
 * 设置收端存储 POST /recv/storage
 * @param {{enabled:boolean,path:string,type:'bin'|'text'|'json'}} payload
 */
export function setRecvStorage(payload) {
  return request({ url: '/recv/storage', method: 'post', data: payload })
}

/**
 * 设置 UTC 时间 POST /time/set（utcMs 省略时后台取本机当前 UTC）
 * @param {number} [utcMs]
 * @returns {Promise<{utc_ms:number,state:string}>}
 */
export function setTime(utcMs) {
  const data = utcMs === undefined ? {} : { utc_ms: utcMs }
  return request({ url: '/time/set', method: 'post', data })
}

/* ========================= 串口打印控制 ========================= */

/** ARM 节点编号 → 名称 */
export const DEBUG_NODES = {
  1: 'tcp',
  2: 'dma_write',
  3: 'dma_read',
  4: 's_tx',
  5: 's_rx',
  6: 'pl_rx',
  7: 'ps_to_net',
}

/**
 * 查询打印开关 GET /debug/print（state 为后台最近一次下发状态）
 * @returns {Promise<{nodes:Record<string,string>,state:Record<string,number>}>}
 */
export function getDebugPrint() {
  return request({ url: '/debug/print' })
}

/**
 * 开关打印 POST /debug/print
 * @param {number} node 1..7
 * @param {0|1} enable
 * @returns {Promise<{node:number,name:string,enable:number,state:string}>}
 */
export function setDebugPrint(node, enable) {
  return request({ url: '/debug/print', method: 'post', data: { node, enable } })
}

/* ========================= 请求记录 ========================= */

/**
 * 查询单条配置请求 GET /requests/{request_id}
 * @param {string} requestId
 * @returns {Promise<{request_id:string,type:'work_config'|'network_config',state:'pending'|'applied'|'timeout',sent_at:number,finished_at:number|null,error:string|null,sent_fields:string[],reboot_required:boolean}>}
 */
export function getRequest(requestId) {
  return request({ url: `/requests/${encodeURIComponent(requestId)}` })
}

/**
 * 查询请求记录列表 GET /requests（最多 50 条）
 * @returns {Promise<{items:Array<object>}>}
 */
export function listRequests() {
  return request({ url: '/requests' })
}

/**
 * 轮询等待配置请求完成（applied / timeout）
 * @param {string} requestId
 * @param {{intervalMs?:number,maxMs?:number}} [options]
 * @returns {Promise<object>} 最终 RequestRecord
 */
export async function waitRequest(requestId, { intervalMs = 500, maxMs = 10000 } = {}) {
  const deadline = Date.now() + maxMs
  /* eslint-disable no-await-in-loop */
  while (Date.now() < deadline) {
    const record = await getRequest(requestId)
    if (record && record.state !== 'pending') return record
    await new Promise((resolve) => setTimeout(resolve, intervalMs))
  }
  /* eslint-enable no-await-in-loop */
  throw new Error(`等待配置请求 ${requestId} 超时（${maxMs}ms）`)
}
