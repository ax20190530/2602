/**
 * 统一接口配置入口
 * ------------------------------------------------------------------
 * 基础地址只允许在此处配置，业务代码不要写死任何 IP / 端口。
 * 生效优先级：public/config/web.json（运行期） > .env（构建期） > 内置默认值
 *
 * 迁入内网时只需要修改 public/config/web.json 里的 apiBaseUrl：
 *   { "apiBaseUrl": "http://192.168.1.10:8080" }
 *
 * 地图底图地址与模式也在 public/config/web.json 中配置（JSON 不支持注释）：
 *   "mapMode": "online" | "local"      // online=线上底图，local=内网底图
 *   "mapOnlineUrl": "https://tile.openstreetmap.org/{z}/{x}/{y}.png"
 *   "mapIntranetUrl": "http://192.168.1.252:7050/v10"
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
  /** 地图底图：online=线上地址，local=内网地址 */
  mapMode: normalizeMapMode(ENV.VITE_MAP_MODE) || 'online',
  /** 线上瓦片地址 */
  mapOnlineUrl: ENV.VITE_MAP_ONLINE_URL || 'https://tile.openstreetmap.org/{z}/{x}/{y}.png',
  /** 内网瓦片服务地址（不含 /{z}/{x}/{y}.png 时自动拼接） */
  mapIntranetUrl: ENV.VITE_MAP_INTRANET_URL || 'http://192.168.1.252:7050/v10',
}

/** 归一化地图底图模式：兼容 online/public/线上 与 local/intranet/内网 */
export function normalizeMapMode(value) {
  const mode = String(value == null ? '' : value).trim().toLowerCase()
  if (['local', 'intranet', '内网', 'offline'].includes(mode)) return 'local'
  if (['online', 'public', '线上', '外网'].includes(mode)) return 'online'
  return ''
}

export const apiConfig = { ...DEFAULT_API_CONFIG }

const CONFIG_URL = '/config/web.json'

/** 局域网访问时，把 127.0.0.1/localhost 形式的主机地址替换为当前页面主机名 */
export function resolveRuntimeHost(host) {
  if (!host || typeof window === 'undefined') return host
  const pageHost = window.location.hostname
  if (!pageHost || ['localhost', '127.0.0.1', '[::1]'].includes(pageHost)) return host
  return ['localhost', '127.0.0.1', '[::1]'].includes(String(host)) ? pageHost : host
}

/** 把运行期配置合并进 apiConfig（同时兼容旧的 baseUrlWs / timeout 字段） */
export function applyRuntimeConfig(raw = {}) {
  const base = raw.apiBaseUrl || raw.baseUrl
  if (base) apiConfig.apiBaseUrl = String(base).replace(/\/+$/, '')

  if (raw.baseUrlWs) apiConfig.baseUrlWs = String(raw.baseUrlWs).replace(/\/+$/, '')

  if (typeof raw.apiKey === 'string') apiConfig.apiKey = raw.apiKey

  // 局域网客户端不能把服务器的回环地址当作自己的地址。
  // HTTPS 部署由同源入口代理 /api、/socket、/spectrum，显式远程地址保持不变。
  if (typeof location !== 'undefined') {
    const local = /^(https?|wss?):\/\/(localhost|127\.0\.0\.1)(?=[:/]|$)/i
    const secure = location.protocol === 'https:'
    const remote = !['localhost', '127.0.0.1', '[::1]'].includes(location.hostname)
    if (secure || remote) {
      if (local.test(apiConfig.apiBaseUrl)) apiConfig.apiBaseUrl = secure
        ? location.origin + '/api' : apiConfig.apiBaseUrl.replace(local, 'http://' + location.hostname)
      if (!apiConfig.baseUrlWs || local.test(apiConfig.baseUrlWs)) apiConfig.baseUrlWs = secure
        ? 'wss://' + location.host : apiConfig.apiBaseUrl.replace(/^http/, 'ws')
    }
  }

  const timeout = Number(raw.apiTimeout || raw.timeout)
  if (Number.isFinite(timeout) && timeout > 0) apiConfig.apiTimeout = timeout

  // 地图底图地址与模式：优先读取 web.json 的新字段，兼容旧字段 mapUrlV / mapAddressIp
  // 旧字段仅在新字段缺失时兜底，避免覆盖 web.json 中显式配置的内网地址
  if (!raw.mapIntranetUrl && raw.mapUrlV) apiConfig.mapIntranetUrl = String(raw.mapUrlV)
  if (!raw.mapIntranetUrl && raw.mapAddressIp && typeof window !== 'undefined') {
    // 兼容旧配置：由 mapAddressIp 推导内网瓦片根地址（默认 7050/v10）
    const mapHost = resolveRuntimeHost(raw.mapAddressIp)
    apiConfig.mapIntranetUrl = `http://${mapHost}:7050/v10`
  }
  // 去掉末尾斜杠，后续由地图组件统一拼接 /{z}/{x}/{y}.png
  if (raw.mapIntranetUrl) apiConfig.mapIntranetUrl = String(raw.mapIntranetUrl).replace(/\/+$/, '')
  if (raw.mapOnlineUrl) apiConfig.mapOnlineUrl = String(raw.mapOnlineUrl).trim()
  // 支持 online / local 及 intranet、内网等别名，非法值保持默认
  const mapMode = normalizeMapMode(raw.mapMode)
  if (mapMode) apiConfig.mapMode = mapMode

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
