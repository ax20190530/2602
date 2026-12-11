#!/usr/bin/env node
/**
 * 显控后台接口冒烟测试（命令行）
 * ------------------------------------------------------------------
 * 用法：
 *   npm run api:test                     只测只读接口
 *   npm run api:test -- --writes         同时测下发类接口（会真实发往电台）
 *   npm run api:test -- --base http://192.168.1.10:8080
 *   set API_BASE_URL=http://192.168.1.10:8080 && npm run api:test
 *   set API_KEY=xxx && npm run api:test  后台启用鉴权时
 */
import { readFile } from 'node:fs/promises'
import { fileURLToPath } from 'node:url'
import path from 'node:path'

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..')

function getArg(name) {
  const index = process.argv.indexOf(`--${name}`)
  return index > -1 ? process.argv[index + 1] : undefined
}

async function resolveBase() {
  const fromArg = getArg('base')
  if (fromArg) return fromArg.replace(/\/+$/, '')
  if (process.env.API_BASE_URL) return process.env.API_BASE_URL.replace(/\/+$/, '')
  try {
    const raw = await readFile(path.join(root, 'public/config/web.json'), 'utf8')
    const json = JSON.parse(raw)
    if (json.apiBaseUrl) return String(json.apiBaseUrl).replace(/\/+$/, '')
  } catch {
    /* 使用默认值 */
  }
  return 'http://127.0.0.1:8080'
}

const base = await resolveBase()
const apiKey = process.env.API_KEY || ''
const timeoutMs = Number(process.env.API_TIMEOUT || 8000)
const includeWrites = process.argv.includes('--writes')

async function call(method, url, body) {
  const controller = new AbortController()
  const timer = setTimeout(() => controller.abort(), timeoutMs)
  try {
    const res = await fetch(`${base}${url}`, {
      method,
      signal: controller.signal,
      headers: {
        Accept: 'application/json',
        ...(body ? { 'Content-Type': 'application/json' } : {}),
        ...(apiKey ? { 'X-API-Key': apiKey } : {}),
      },
      body: body ? JSON.stringify(body) : undefined,
    })
    const text = await res.text()
    let payload
    try {
      payload = text ? JSON.parse(text) : null
    } catch {
      payload = text
    }
    if (!res.ok) {
      throw new Error(`HTTP ${res.status} ${payload?.message || ''}`.trim())
    }
    if (payload && typeof payload === 'object' && typeof payload.code === 'number' && 'data' in payload) {
      if (payload.code !== 0) throw new Error(`code ${payload.code} ${payload.message || ''}`.trim())
      return payload.data
    }
    return payload
  } finally {
    clearTimeout(timer)
  }
}

const readCases = [
  ['GET', '/health', undefined, '健康检查'],
  ['GET', '/device', undefined, '设备信息'],
  ['GET', '/network/peer', undefined, 'TCP 对端'],
  ['GET', '/capabilities', undefined, '能力集'],
  ['GET', '/config', undefined, '配置快照'],
  ['GET', '/config/work', undefined, '查询工作配置'],
  ['GET', '/config/network', undefined, '查询网络配置'],
  ['GET', '/data/latest', undefined, '最近接收数据'],
  ['GET', '/data/file', undefined, '文件传输列表'],
  ['GET', '/debug/print', undefined, '查询打印开关'],
  ['GET', '/recv/storage', undefined, '查询收端存储'],
  ['GET', '/requests', undefined, '请求记录列表'],
]

const writeCases = [
  ['POST', '/config/work', { message_mode: 'data', channel: 1 }, '下发工作配置'],
  ['POST', '/data/text', { node_id: 1, text: 'SINCGARS API self-test' }, '下发文本数据'],
  ['POST', '/recv/storage', { enabled: true, path: '', type: 'bin' }, '设置收端存储'],
  ['POST', '/time/set', { utc_ms: Date.now() }, '设置 UTC 时间'],
  ['POST', '/debug/print', { node: 2, enable: 1 }, '开启打印节点'],
]

const rows = []
let unreachable = false

async function run([method, url, body, name]) {
  const started = Date.now()
  try {
    const data = await call(method, url, body)
    rows.push({ name, method, url, ok: true, ms: Date.now() - started, info: preview(data) })
    return true
  } catch (error) {
    const reason = error?.name === 'AbortError'
      ? `请求超时（${timeoutMs}ms）`
      : error?.cause?.code === 'ECONNREFUSED'
        ? `无法连接 ${base}`
        : error.message
    rows.push({ name, method, url, ok: false, ms: Date.now() - started, info: reason })
    if (error?.name === 'AbortError' || error?.cause?.code === 'ECONNREFUSED') unreachable = true
    return false
  }
}

function preview(data) {
  if (data === null || data === undefined) return 'null'
  if (Array.isArray(data)) return `数组 ${data.length} 条`
  if (typeof data === 'object') {
    const keys = Object.keys(data)
    if (Array.isArray(data.items)) return `items ${data.items.length} 条`
    return `字段 ${keys.slice(0, 4).join(', ')}${keys.length > 4 ? ' …' : ''}`
  }
  return String(data).slice(0, 60)
}

console.log(`\n目标后台：${base}${apiKey ? '（已带 X-API-Key）' : ''}\n`)

let failed = 0
for (const item of readCases) {
  if (unreachable) {
    rows.push({ name: item[3], method: item[0], url: item[1], ok: null, ms: 0, info: '后台不可达，已终止' })
    continue
  }
  if (!(await run(item))) failed += 1
}

if (unreachable) {
  for (const [method, url, , name] of writeCases) {
    rows.push({ name, method, url, ok: null, ms: 0, info: '后台不可达，已终止' })
  }
} else if (includeWrites) {
  for (const item of writeCases) {
    if (!(await run(item))) failed += 1
  }
} else {
  for (const [method, url, , name] of writeCases) {
    rows.push({ name: `${name}（已跳过）`, method, url, ok: null, ms: 0, info: '加 --writes 才会执行' })
  }
}

const pad = (text, width) => String(text).padEnd(width)
console.log(`${pad('结果', 8)}${pad('耗时', 8)}${pad('方法', 7)}${pad('路径', 22)}${pad('接口', 20)}返回`)
console.log('-'.repeat(96))
for (const row of rows) {
  const mark = row.ok === true ? '✓ 正常' : row.ok === false ? '✗ 失败' : '- 跳过'
  console.log(`${pad(mark, 8)}${pad(`${row.ms}ms`, 8)}${pad(row.method, 7)}${pad(row.url, 22)}${pad(row.name, 20)}${row.info}`)
}

console.log(`\n共 ${rows.length} 项，失败 ${failed} 项。`)
if (failed > 0) {
  console.log('排查建议：确认后台已启动、apiBaseUrl 配置正确、后台与板子的 TCP 链路可用。\n')
  process.exitCode = 1
} else {
  console.log('全部接口调用正常。\n')
}
