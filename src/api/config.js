/**
 * 统一接口配置入口
 * ------------------------------------------------------------------
 * 基础地址只允许在此处配置，业务代码不要写死任何 IP / 端口。
 * 生效优先级：public/config/web.json（运行期） > .env（构建期） > 内置默认值
 *
 * 迁入内网时只需要修改 public/config/web.json 里的 apiBaseUrl：
 *   { "apiBaseUrl": "http://192.168.1.10:8080" }
 */

const ENV = (typeof import.meta !== 'undefined' && import.meta.env) ? import.meta.env : {}

export const DEFAULT_API_CONFIG = {
  /** 后台根地址，不含 /api/v1 */
  apiBaseUrl: ENV.VITE_API_BASE_URL || 'http://127.0.0.1:8080',
  /** WebSocket 根地址（不含路径前缀），留空时由 apiBaseUrl 推导 */
  baseUrlWs: ENV.VITE_BASE_URL_WS || '',
  /** 后台启用 API_KEY 时填写，否则留空 */
  apiKey: ENV.VITE_API_KEY || '',
  /** 单次请求超时（毫秒） */
  apiTimeout: Number(ENV.VITE_API_TIMEOUT) || 8000,
}

export const apiConfig = { ...DEFAULT_API_CONFIG }

const CONFIG_URL = '/config/web.json'

function isLoopbackHost(host) {
  return host === 'localhost' || host === '127.0.0.1' || host === '[::1]'
}

/**
 * web.json 中后端地址写的是本机占位地址（127.0.0.1/localhost）时，
 * 如果页面本身是通过局域网 IP 或域名打开的，则自动替换为当前页面主机名，
 * 避免服务端 IP 变化后其它电脑仍访问自己的 127.0.0.1。
 */
export function resolveRuntimeHost(host) {
  if (!host || typeof window === 'undefined') return host
  const pageHost = window.location.hostname
  if (!pageHost || isLoopbackHost(pageHost)) return host
  return isLoopbackHost(String(host)) ? pageHost : host
}

export function resolveRuntimeUrl(value) {
  if (!value || typeof window === 'undefined') return value
  const pageHost = window.location.hostname
  if (!pageHost || isLoopbackHost(pageHost)) return String(value)
  try {
    const url = new URL(String(value))
    if (!isLoopbackHost(url.hostname)) return String(value)
    url.hostname = pageHost
    return url.toString().replace(/\/$/, '')
  } catch (err) {
    return String(value)
  }
}

/** 把运行期配置合并进 apiConfig（同时兼容旧的 baseUrlWs / timeout 字段） */
export function applyRuntimeConfig(raw = {}) {
  const base = raw.apiBaseUrl || raw.baseUrl
  if (base) apiConfig.apiBaseUrl = resolveRuntimeUrl(String(base)).replace(/\/+$/, '')

  if (raw.baseUrlWs) apiConfig.baseUrlWs = resolveRuntimeUrl(String(raw.baseUrlWs)).replace(/\/+$/, '')

  if (typeof raw.apiKey === 'string') apiConfig.apiKey = raw.apiKey

  const timeout = Number(raw.apiTimeout || raw.timeout)
  if (Number.isFinite(timeout) && timeout > 0) apiConfig.apiTimeout = timeout

  return apiConfig
}

/** 由 HTTP 地址推导 WebSocket 地址，并附带 api_key（若已配置） */
export function buildSocketUrl() {
  const base = apiConfig.apiBaseUrl.replace(/\/+$/, '').replace(/^http/i, 'ws')
  const key = apiConfig.apiKey ? `?api_key=${encodeURIComponent(apiConfig.apiKey)}` : ''
  return `${base}/socket${key}`
}

/** 电台通讯实时通道地址：优先使用 web.json 的 baseUrlWs，缺省时由 apiBaseUrl 推导 */
export function buildRadioSocketUrl() {
  if (!apiConfig.baseUrlWs) return buildSocketUrl()
  return `${apiConfig.baseUrlWs}/socket`
}

/** 实时频谱通道地址：后端 ws://host:8080/spectrum */
export function buildSpectrumSocketUrl() {
  const base = (apiConfig.baseUrlWs
    || apiConfig.apiBaseUrl.replace(/\/+$/, '').replace(/^http/i, 'ws'))
    .replace(/\/+$/, '')
  return `${base}/spectrum`
}

/** 读取 public/config/web.json；失败时退回默认配置，不阻塞启动 */
export async function loadRuntimeConfig() {
  if (typeof window === 'undefined') return apiConfig
  const controller = new AbortController()
  const timer = setTimeout(() => controller.abort(), 2500)
  try {
    const res = await fetch(`${CONFIG_URL}?t=${Date.now()}`, { cache: 'no-store', signal: controller.signal })
    if (res.ok) applyRuntimeConfig(await res.json())
  } catch (err) {
    console.warn('[api] 读取 /config/web.json 失败，使用默认接口配置', err)
  } finally {
    clearTimeout(timer)
  }
  return apiConfig
}
