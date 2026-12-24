/**
 * 统一 HTTP 客户端
 * ------------------------------------------------------------------
 * 1. 基础地址 / API Key / 超时来自 src/api/config.js
 * 2. 统一解包 { code, message, data }，成功直接返回 data
 * 3. 统一异常：网络错误、超时、参数校验(422)、鉴权(401)、未完成请求(409)、TCP 异常(500)
 */
import axios from 'axios'
import { voiceDevice } from '@/utils/voiceDevice'
import { apiConfig } from './config'
import { clearAuth, getToken } from '@/utils/authToken'
import { parseJsonSafe } from '@/utils/jsonSafe'

/** 后台业务错误码 → 中文提示 */
const ERROR_TEXT = {
  40001: '请求内容不完整',
  40101: '登录已失效，请重新登录',
  40401: '资源不存在',
  40901: '请求冲突，请稍后再试',
  42201: '参数校验失败，请检查提交内容',
  50001: '服务器内部错误',
}

/** 登录失效：清理本地凭证并回到登录页（登录接口本身失败不跳转） */
function handleUnauthorized(url = '') {
  if (String(url).includes('/auth/login')) return
  clearAuth()
  if (typeof window === 'undefined') return
  if (!window.location.hash.startsWith('#/login')) window.location.hash = '#/login'
}

export class ApiError extends Error {
  /**
   * @param {string} message 可直接展示给用户的提示
   * @param {{code?: number|null, httpStatus?: number|null, type?: string, raw?: any}} meta
   */
  constructor(message, { code = null, httpStatus = null, type = 'api', raw = null } = {}) {
    super(message)
    this.name = 'ApiError'
    this.code = code
    this.httpStatus = httpStatus
    /** network | timeout | api | http */
    this.type = type
    this.raw = raw
  }
}

function createHttp() {
  const instance = axios.create({
    baseURL: apiConfig.apiBaseUrl,
    timeout: apiConfig.apiTimeout,
    headers: { Accept: 'application/json' },
    // 雪花 ID 为 19 位长整型，直接 JSON.parse 会丢精度，统一走安全解析
    transformResponse: [(data) => {
      if (typeof data !== 'string' || !data) return data
      try {
        return parseJsonSafe(data)
      } catch (error) {
        return data
      }
    }],
  })

  instance.interceptors.request.use((cfg) => {
    const isFormData = typeof FormData !== 'undefined' && cfg.data instanceof FormData
    if (typeof Blob !== 'undefined' && cfg.data instanceof Blob) {
      cfg.headers['Content-Type'] = 'application/octet-stream'
    } else if (cfg.data !== undefined && cfg.data !== null && !isFormData) {
      cfg.headers['Content-Type'] = 'application/json'
    }
    // 除登录接口外，所有请求自动附加 JWT
    const token = getToken()
    if (token) cfg.headers['Authorization'] = `Bearer ${token}`
    if (/^\/(messages|stats)(\/|$)/.test(cfg.url)) cfg.headers['X-Voice-Device'] = voiceDevice()
    if (apiConfig.apiKey) cfg.headers['X-API-Key'] = apiConfig.apiKey
    return cfg
  })

  return instance
}

let http = null

/** 配置发生变化后调用，强制下次请求重建实例 */
export function resetHttp() {
  http = null
}

function getHttp() {
  if (!http) http = createHttp()
  return http
}

/** 兼容「带 code 信封」与「裸对象」两种返回 */
function unwrap(body) {
  if (body && typeof body === 'object' && typeof body.code === 'number' && 'data' in body) {
    if (body.code !== 0) {
      throw new ApiError(body.message || ERROR_TEXT[body.code] || `接口返回错误码 ${body.code}`, {
        code: body.code,
        raw: body,
      })
    }
    return body.data
  }
  return body
}

function normalizeError(error) {
  if (error instanceof ApiError) return error

  const status = error?.response?.status ?? null
  const body = error?.response?.data
  const url = error?.config?.url || ''

  if (body && typeof body === 'object' && typeof body.code === 'number') {
    if (body.code === 40101) handleUnauthorized(url)
    return new ApiError(body.message || ERROR_TEXT[body.code] || `接口返回错误码 ${body.code}`, {
      code: body.code,
      httpStatus: status,
      raw: body,
    })
  }

  if (status === 401) {
    handleUnauthorized(url)
    return new ApiError(ERROR_TEXT[40101], { code: 40101, httpStatus: status, type: 'api' })
  }

  if (error?.code === 'ECONNABORTED' || /timeout/i.test(error?.message || '')) {
    return new ApiError(`请求超时（${apiConfig.apiTimeout}ms），请检查后台服务与网络`, {
      httpStatus: status,
      type: 'timeout',
    })
  }

  if (!error?.response) {
    return new ApiError(`无法连接后台服务：${apiConfig.apiBaseUrl}，请确认服务已启动或地址配置正确`, {
      type: 'network',
    })
  }

  return new ApiError(`接口请求失败（HTTP ${status}）`, { httpStatus: status, type: 'http', raw: body })
}

/**
 * 发起请求
 * @param {{method?: string, url: string, params?: object, data?: any, timeout?: number}} options
 * @returns {Promise<any>} 已解包的 data
 */
export async function request({ method = 'get', url, params, data, timeout } = {}) {
  try {
    const res = await getHttp().request({ method, url, params, data, timeout })
    return unwrap(res.data)
  } catch (error) {
    throw normalizeError(error)
  }
}

/** 把任意异常转成可直接展示的文案 */
export function toErrorMessage(error, fallback = '接口调用失败') {
  if (error instanceof ApiError) return error.message
  return error?.message || fallback
}

export async function fetchRecording(path) {
  if (!/^\/messages\/voice\/ptt-[a-f0-9-]+$/.test(path)) throw new Error('录音地址无效')
  const { data } = await getHttp().get(path, { responseType: 'blob', headers: { Accept: 'audio/wav, application/json' } })
  if (!data.type.startsWith('audio/') || data.size <= 44) throw new Error('录音不可用或无权限')
  return data
}

export async function uploadAttachment(type, file, duration) {
  try {
    const res = await getHttp().post('/messages/attachments', file, {
      params: { type, name: file.name, duration }, timeout: 0,
    })
    return unwrap(res.data)
  } catch (error) {
    throw normalizeError(error)
  }
}

export async function fetchAttachment(path) {
  if (!/^\/messages\/attachments\/[a-f0-9-]{36}$/.test(path)) throw new Error('附件地址无效')
  const { data } = await getHttp().get(path, { responseType: 'blob', timeout: 0 })
  if (data.type !== 'application/octet-stream') throw new Error('附件不存在或无权访问')
  return data
}
