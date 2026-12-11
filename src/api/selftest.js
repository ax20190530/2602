/**
 * 接口自检
 * ------------------------------------------------------------------
 * READ_CASES 只读，可随时执行；
 * WRITE_CASES 会真实下发到电台，默认跳过，需显式 includeWrites: true。
 * 结果可直接用于页面渲染（见 components/dialogs/ApiCheckDialog.vue）
 * 或命令行（scripts/api-smoke.mjs）。
 */
import * as radio from './radio'
import { apiConfig } from './config'

const none = '无数据（null）'

export const READ_CASES = [
  {
    key: 'health',
    name: '健康检查',
    method: 'GET',
    path: '/health',
    run: radio.health,
    describe: (d) => (d ? `TCP ${d.tcp_connected ? '已连接' : '断开'} · ${d.radio_ip}:${d.radio_port} · v${d.version}` : none),
  },
  {
    key: 'device',
    name: '设备信息',
    method: 'GET',
    path: '/device',
    run: radio.device,
    describe: (d) => (d ? `节点 ${d.node_id} · 网络 ${d.network_id} · ${d.mac} · ${d.online ? '在线' : '离线'}` : none),
  },
  {
    key: 'peer',
    name: 'TCP 对端',
    method: 'GET',
    path: '/network/peer',
    run: radio.peer,
    describe: (d) => (d ? `${d.ip}:${d.port} · ${d.online ? '在线' : '离线'}` : none),
  },
  {
    key: 'capabilities',
    name: '能力集',
    method: 'GET',
    path: '/capabilities',
    run: radio.capabilities,
    describe: (d) => (d ? `文本上限 ${d.text_max_bytes}B · 文件上限 ${d.file_max_bytes}B` : none),
  },
  {
    key: 'config',
    name: '配置快照',
    method: 'GET',
    path: '/config',
    run: radio.configSnapshot,
    describe: (d) => (d ? `工作配置 ${d.work ? '已就绪' : '未上报'} · 网络配置 ${d.network ? '已就绪' : '未上报'}` : none),
  },
  {
    key: 'work-config-get',
    name: '查询工作配置',
    method: 'GET',
    path: '/config/work',
    run: radio.getWorkConfig,
    describe: (d) => (d ? `${d.waveform} · ${d.message_mode} · ${d.rate_bps}bps · 信道 ${d.channel}` : none),
  },
  {
    key: 'network-config-get',
    name: '查询网络配置',
    method: 'GET',
    path: '/config/network',
    run: radio.getNetworkConfig,
    describe: (d) => (d ? `${d.ip} / ${d.netmask} · ${d.mac}` : none),
  },
  {
    key: 'data-latest',
    name: '最近接收数据',
    method: 'GET',
    path: '/data/latest',
    run: radio.getLatestData,
    describe: (d) => (d ? `${d.data_type} · 节点 ${d.node_id}${d.text ? ` · ${d.text}` : ''}` : '暂无接收数据'),
  },
  {
    key: 'file-list',
    name: '文件传输列表',
    method: 'GET',
    path: '/data/file',
    run: radio.listFileTransfers,
    describe: (d) => {
      const items = Array.isArray(d) ? d : d?.items
      return Array.isArray(items) ? `共 ${items.length} 条传输记录` : '无传输记录'
    },
  },
  {
    key: 'debug-print-get',
    name: '查询打印开关',
    method: 'GET',
    path: '/debug/print',
    run: radio.getDebugPrint,
    describe: (d) => {
      if (!d?.state) return none
      const open = Object.entries(d.state).filter(([, v]) => Number(v) === 1).map(([k]) => d.nodes?.[k] || k)
      return open.length ? `已开启：${open.join('、')}` : '全部关闭'
    },
  },
  {
    key: 'recv-storage-get',
    name: '查询收端存储',
    method: 'GET',
    path: '/recv/storage',
    run: radio.getRecvStorage,
    describe: (d) => (d ? `${d.enabled ? '已启用' : '未启用'} · ${d.path || '默认目录'} · ${d.type}` : none),
  },
  {
    key: 'requests',
    name: '请求记录列表',
    method: 'GET',
    path: '/requests',
    run: radio.listRequests,
    describe: (d) => `共 ${(Array.isArray(d) ? d : d?.items || []).length} 条记录`,
  },
]

export const WRITE_CASES = [
  {
    key: 'work-config-post',
    name: '下发工作配置',
    method: 'POST',
    path: '/config/work',
    payload: { message_mode: 'data', channel: 1 },
    run: () => radio.setWorkConfig({ message_mode: 'data', channel: 1 }),
    describe: (d) => (d ? `请求 ${d.request_id} · ${d.state}` : none),
  },
  {
    key: 'data-text-post',
    name: '下发文本数据',
    method: 'POST',
    path: '/data/text',
    payload: { node_id: 1, text: 'SINCGARS API self-test' },
    run: () => radio.sendText(1, 'SINCGARS API self-test'),
    describe: (d) => (d ? `${d.bytes}B / ${d.frames_sent} 帧 · ${d.state}` : none),
  },
  {
    key: 'recv-storage-post',
    name: '设置收端存储',
    method: 'POST',
    path: '/recv/storage',
    payload: { enabled: true, path: '', type: 'bin' },
    run: () => radio.setRecvStorage({ enabled: true, path: '', type: 'bin' }),
    describe: (d) => (d ? `${d.enabled ? '已启用' : '未启用'} · ${d.type}` : none),
  },
  {
    key: 'time-set',
    name: '设置 UTC 时间',
    method: 'POST',
    path: '/time/set',
    payload: { utc_ms: '当前时间' },
    run: () => radio.setTime(Date.now()),
    describe: (d) => (d ? `utc_ms=${d.utc_ms} · ${d.state}` : none),
  },
  {
    key: 'debug-print-post',
    name: '开启/关闭打印',
    method: 'POST',
    path: '/debug/print',
    payload: { node: 2, enable: 1 },
    run: () => radio.setDebugPrint(2, 1),
    describe: (d) => (d ? `${d.name} → ${d.enable === 1 ? '开' : '关'}` : none),
  },
]

/**
 * 执行自检
 * @param {{includeWrites?: boolean, onProgress?: (row: object) => void}} [options]
 * @returns {Promise<{baseUrl:string, startedAt:number, finishedAt:number, rows:Array<object>, ok:number, fail:number, skipped:number}>}
 */
export async function runSelfTest({ includeWrites = false, onProgress } = {}) {
  const startedAt = Date.now()
  const rows = []

  const execute = async (item, isWrite) => {
    const started = performance.now()
    try {
      const data = await item.run()
      const row = {
        key: item.key,
        name: item.name,
        method: item.method,
        path: item.path,
        write: isWrite,
        status: 'ok',
        durationMs: Math.round(performance.now() - started),
        summary: item.describe ? item.describe(data) : '',
        data,
        error: '',
      }
      rows.push(row)
      onProgress?.(row)
      return row
    } catch (error) {
      const row = {
        key: item.key,
        name: item.name,
        method: item.method,
        path: item.path,
        write: isWrite,
        status: 'fail',
        durationMs: Math.round(performance.now() - started),
        summary: '',
        data: error?.raw ?? null,
        error: error?.message || '调用失败',
        code: error?.code ?? null,
        type: error?.type || 'api',
      }
      rows.push(row)
      onProgress?.(row)
      return row
    }
  }

  let unreachable = ''

  const buildResult = () => ({
    baseUrl: apiConfig.apiBaseUrl,
    startedAt,
    finishedAt: Date.now(),
    rows,
    ok: rows.filter((r) => r.status === 'ok').length,
    fail: rows.filter((r) => r.status === 'fail').length,
    skipped: rows.filter((r) => r.status === 'skipped').length,
  })

  const markRemainingSkipped = (cases, reason) => {
    for (const item of cases) {
      rows.push({
        key: item.key,
        name: item.name,
        method: item.method,
        path: item.path,
        write: item.method === 'POST',
        status: 'skipped',
        durationMs: 0,
        summary: reason,
        data: null,
        error: '',
      })
    }
  }

  for (let i = 0; i < READ_CASES.length; i += 1) {
    if (unreachable) {
      markRemainingSkipped(READ_CASES.slice(i), unreachable)
      break
    }
    const row = await execute(READ_CASES[i], false)
    // 后台不可达或整体超时，后续接口必然同样失败，直接终止避免长时间等待
    if (row.status === 'fail' && (row.type === 'network' || row.type === 'timeout')) {
      unreachable = `后台不可达，剩余接口未检测（${row.error}）`
    }
  }

  if (unreachable) {
    markRemainingSkipped(WRITE_CASES, unreachable)
    return buildResult()
  }

  for (const item of WRITE_CASES) {
    if (!includeWrites) {
      const row = {
        key: item.key,
        name: item.name,
        method: item.method,
        path: item.path,
        write: true,
        status: 'skipped',
        durationMs: 0,
        summary: '下发类接口，未勾选时跳过',
        data: item.payload ?? null,
        error: '',
      }
      rows.push(row)
      onProgress?.(row)
      continue
    }
    // eslint-disable-next-line no-await-in-loop
    await execute(item, true)
  }

  return buildResult()
}
