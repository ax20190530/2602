<template>
    <header class="top-nav">
        <div class="logo">
            <span class="logo-mark" aria-hidden="true"></span>
            <span class="logo-text">SINCGARS 电台软件系统</span>
            <span class="logo-sub">COMMAND TERMINAL</span>
        </div>
        <div class="user-actions">
            <!-- 🌟 新增：点击图标弹出错误日志 -->
            <div class="bell-wrapper" @click="infoDialogVisible = true">
                <el-badge :value="errorCount" :hidden="errorCount === 0" class="item">
                    <el-icon :size="20" color="var(--status-warning)" class="bell-icon">
                        <Bell />
                    </el-icon>
                </el-badge>
            </div>
            <span class="divider">|</span>
            <span class="action-btn" @click="toggleTheme"><el-icon>
                    <Monitor />
                </el-icon> {{ themeLabel }}</span>
            <span class="divider">|</span>
            <span class="action-btn" @click="$emit('open-stats')">
                <el-icon>
                    <DataLine />
                </el-icon> 统计信息
            </span>
            <span class="divider">|</span>
            <span class="action-btn" @click="$emit('open-system')">
                <el-icon>
                    <Setting />
                </el-icon> 系统管理
            </span>
            <span class="divider">|</span>
            <span class="action-btn" @click="$emit('open-ops')">
                <el-icon>
                    <Tools />
                </el-icon> 调试运维
            </span>
            <span class="divider">|</span>
            <span class="action-btn" @click="$emit('open-api-check')">
                <el-icon>
                    <Connection />
                </el-icon> 接口自检
            </span>
            <!-- <span class="divider">|</span>
            <span class="action-btn" @click="$router.push('/manuals')">
                <el-icon><Connection /></el-icon> AI 手册问答
            </span> -->
            <span class="divider">|</span>
            <span class="identity" :title="operatorLabel">
                <el-icon><User /></el-icon>
                <span class="identity-name">值班员</span>
            </span>
            <span class="divider">|</span>
            <span class="action-btn logout-btn" @click="handleLogout">退出登录</span>
        </div>
    </header>
    <div class="sub-status-bar">
        <div class="status-left">
            <span class="status-badge"
                :class="{ 'is-talking': callStatus.transmitting, 'is-receiving': callStatus.receiving }">
                <span class="dot"></span> {{ statusLabel }}
            </span>
        </div>
        <div class="status-right">
            <span class="status-meta">📶 信道 <strong>CH-{{ channelText }}</strong></span>
            <span class="status-meta">🔗 网络ID <strong>{{ networkIdText }}</strong></span>
            <span class="status-meta">📨 报文类型 <strong :class="`is-${messageModeValue}`">{{ messageTypeText }}</strong></span>
            <span>🌡 温度 {{ temperatureText }}</span>
            <!-- <span class="work-status">
                📡 工作状态：
                <span :class="['status-indicator', workStatus === '发射中' ? 'is-tx' : 'is-idle']">
                    <span class="dot"></span> {{ workStatus }}
                </span>
            </span> -->
            <!-- <span>🌐 电台IP：{{ radioIp }}</span> -->
            <span>📉 误帧率 <span style="color:var(--status-danger);font-weight:bold;">{{ frameErrorRateText }}</span></span>
            <span>📍 GPS {{ gpsText }}</span>
            <span class="time">北京时间：{{ currentTime }}</span>
        </div>
    </div>
    <!-- ================= 🌟 综合信息弹框 ================= -->
    <el-dialog v-model="infoDialogVisible" title="🔔 系统状态与告警" width="650px" class="info-dialog">
        <!-- 1. 状态信息面板 -->
        <div class="status-panel">
            <div class="status-item">
                <span class="label">🌡 环境温度</span>
                <span class="value">{{ temperatureText }}</span>
            </div>
            <div class="status-item">
                <span class="label">📡 工作状态</span>
                <span class="value">
                    <span :class="['status-indicator', workStatus === '发射中' ? 'is-tx' : 'is-idle']">
                        <span class="dot"></span> {{ workStatus }}
                    </span>
                </span>
            </div>
            <div class="status-item">
                <span class="label">🌐 电台IP</span>
                <span class="value">{{ radioIp }}</span>
            </div>
            <div class="status-item">
                <span class="label">📉 接收误帧率</span>
                <span class="value" style="color:var(--status-danger); font-weight:bold;">{{ frameErrorRateText }}</span>
            </div>
            <div class="status-item">
                <span class="label">📍 当前GPS</span>
                <span class="value">{{ gpsText }}</span>
            </div>
        </div>

        <el-divider content-position="left">异常告警记录</el-divider>

        <!-- 2. 异常日志表格 -->
        <div class="error-list-container">
            <el-table :data="errorLogs" height="200" size="small" border stripe>
                <el-table-column prop="time" label="发生时间" width="160" align="center" />
                <el-table-column prop="code" label="错误码" width="120" align="center">
                    <template #default="scope">
                        <el-tag :type="scope.row.level === 'warn' ? 'warning' : scope.row.level === 'info' ? 'info' : 'danger'"
                            size="small" effect="plain">{{ scope.row.code }}</el-tag>
                    </template>
                </el-table-column>
                <el-table-column prop="message" label="错误描述" show-overflow-tooltip />
            </el-table>
        </div>

        <template #footer>
            <div class="dialog-footer">
                <el-button @click="clearLogs" type="danger" plain>清空日志</el-button>
                <el-button type="primary" @click="infoDialogVisible = false">关闭</el-button>
            </div>
        </template>
    </el-dialog>
</template>
<script setup>
import { computed, ref, onMounted, onUnmounted } from 'vue'
import { ElMessage, ElMessageBox } from 'element-plus'
import { Bell, Monitor, DataLine, User, Setting, Tools, Connection } from '@element-plus/icons-vue'
import { useConfigStore } from '@/store/config'
import { useAuthStore } from '@/store/auth'
import { useTheme } from '@/composables/useTheme'
import { useCallStatus } from '@/composables/useCallStatus.js'
import { clearSystemAlarms, getSystemStatus, listSystemAlarms } from '@/api/system'
import { socket } from '@/utils/socket'
import { buildRadioSocketUrl } from '@/api/config'
import { toErrorMessage } from '@/api/http'
import dayjs from 'dayjs'

// --- 基础状态 ---
const configStore = useConfigStore()
const auth = useAuthStore()
// 系统状态：GET /system/status 初始快照，后续由 WebSocket systemStatus 事件刷新
const systemStatus = ref({
    temperature: null,
    frameErrorRate: null,
    radioIp: '—',
    workStatus: '待机',
    gpsText: '—',
})
const workStatus = computed(() => systemStatus.value.workStatus || '待机')
const radioIp = computed(() => systemStatus.value.radioIp || '—')
const temperatureText = computed(() => systemStatus.value.temperature == null
    ? '—'
    : `${Number(systemStatus.value.temperature).toFixed(1)} ℃`)
const frameErrorRateText = computed(() => systemStatus.value.frameErrorRate == null
    ? '—'
    : `${Number(systemStatus.value.frameErrorRate).toFixed(2)}%`)
const gpsText = computed(() => systemStatus.value.gpsText || '—')

// 通信配置：与“系统管理 - 通信配置”共用 configStore，保存后顶栏立即联动
const channelText = computed(() => String(configStore.configData.activeChannel || '1'))
const networkIdText = computed(() => configStore.configData.networkId || '0')
const messageTypeText = computed(() => configStore.configData.messageType || '数据')
const messageModeValue = computed(() => (messageTypeText.value === '话音' ? 'voice' : 'data'))
defineEmits(['open-system', 'open-ops', 'open-stats', 'open-api-check'])
const { themeLabel, toggleTheme } = useTheme()
const { callStatus } = useCallStatus()
const statusLabel = computed(() => {
    if (callStatus.receiving) return '接听中'
    if (callStatus.transmitting) return '通话中'
    return '正常通信'
})

function handleLogout() {
    ElMessageBox.confirm('退出后将清除当前会话，是否继续？', '退出登录', {
        type: 'warning',
        confirmButtonText: '退出',
        cancelButtonText: '取消',
    }).then(() => {
        // 确认后清理会话并整页回到登录页，确保退出一定生效
        auth.logout()
        window.location.hash = '#/login'
        window.location.reload()
    }).catch(() => {})
}
const currentTime = ref(dayjs().format('YYYY-MM-DD HH:mm:ss'))
let timer = null
const infoDialogVisible = ref(false)

// 告警记录：GET /system/alarms 初始加载，WebSocket systemAlarm 事件实时追加
const errorLogs = ref([])
const errorCount = computed(() => errorLogs.value.length)

/** 后端告警 → 表格行（occurredAt 可能为 ISO 字符串，统一格式化） */
function toAlarmRow(alarm = {}) {
    const occurred = alarm.occurredAt ? dayjs(alarm.occurredAt) : null
    return {
        id: alarm.id ?? `${alarm.code || 'ERR'}-${alarm.occurredAt || Date.now()}`,
        time: alarm.time || (occurred && occurred.isValid() ? occurred.format('HH:mm:ss') : '—'),
        code: alarm.code || 'ERR_SYS',
        level: alarm.level || 'error',
        module: alarm.module || '',
        message: alarm.message || '',
    }
}

async function loadSystemInfo() {
    try {
        await configStore.loadWorkConfig()
    } catch (error) {
        console.warn('[topNav] 工作配置加载失败', error)
    }
    try {
        const status = await getSystemStatus()
        if (status) Object.assign(systemStatus.value, status)
    } catch (error) {
        console.warn('[topNav] 系统状态加载失败', error)
    }
    try {
        const alarms = await listSystemAlarms()
        errorLogs.value = Array.isArray(alarms) ? alarms.map(toAlarmRow) : []
    } catch (error) {
        console.warn('[topNav] 告警记录加载失败', error)
    }
}

const handleSystemStatusEvent = (payload) => {
    if (payload) Object.assign(systemStatus.value, payload)
}

const handleSystemAlarmEvent = (payload) => {
    if (!payload) return
    errorLogs.value = [toAlarmRow(payload), ...errorLogs.value].slice(0, 50)
}

onMounted(() => {
    timer = setInterval(() => { currentTime.value = dayjs().format('YYYY-MM-DD HH:mm:ss') }, 1000)
    loadSystemInfo()
    try { socket.connect(buildRadioSocketUrl()) } catch (_) { /* 连接失败由 socket 工具负责重连 */ }
    socket.on('systemStatus', handleSystemStatusEvent)
    socket.on('systemAlarm', handleSystemAlarmEvent)
})

onUnmounted(() => {
    clearInterval(timer)
    socket.off('systemStatus', handleSystemStatusEvent)
    socket.off('systemAlarm', handleSystemAlarmEvent)
})

// 清空日志：DELETE /system/alarms
const clearLogs = async () => {
    try {
        await clearSystemAlarms()
        errorLogs.value = []
        ElMessage.success('异常日志已清空')
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '清空异常日志失败'))
    }
}
</script>
<style scoped>
/* --- 新增：铃铛和弹窗样式 --- */
.bell-wrapper {
    cursor: pointer;
    display: flex;
    align-items: center;
    transition: transform 0.2s;
}

.bell-wrapper:hover {
    transform: scale(1.1);
}

.top-nav {
    height: 50px;
    background: var(--topbar-bg);
    color: var(--topbar-text);
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 0 20px;
    border-bottom: 1px solid var(--topbar-line);
    min-width: 120px;
}

.logo {
    display: flex;
    align-items: center;
    gap: 10px;
    min-width: 0;
}

.logo-mark {
    flex: none;
    width: 4px;
    height: 20px;
    border-radius: 1px;
    background: var(--brand-color);
    box-shadow: 0 0 10px var(--brand-glow);
}

.logo-text {
    color: var(--topbar-text);
    font-size: 1.02rem;
    font-weight: 700;
    letter-spacing: 0.1em;
    white-space: nowrap;
    /* 系统标题发光：浅色为浅蓝柔光，暗色为荧光绿辉光 */
    text-shadow: var(--topbar-title-glow);
}

.logo-sub {
    padding-left: 10px;
    border-left: 1px solid var(--topbar-line);
    color: var(--topbar-muted);
    font-family: var(--font-mono);
    font-size: 9px;
    letter-spacing: 0.2em;
    white-space: nowrap;
}

.user-actions {
    display: flex;
    align-items: center;
    gap: 15px;
    color: var(--topbar-muted);
    font-size: 0.88rem;
}

/* 系统运行模式切换 */
.mode-switch {
    display: inline-flex;
    align-items: center;
    gap: 2px;
    padding: 2px;
    border: 1px solid var(--topbar-line);
    border-radius: var(--radius);
    background: rgba(127, 210, 240, 0.06);
}

.mode-btn {
    height: 22px;
    padding: 0 9px;
    border: 0;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--topbar-muted);
    cursor: pointer;
    font-size: 11px;
    letter-spacing: 0.06em;
    white-space: nowrap;
    transition: background 0.16s ease, color 0.16s ease;
}

.mode-btn:hover {
    color: var(--topbar-hover);
}

.mode-btn.active {
    background: var(--brand-color);
    color: var(--text-on-brand);
    font-weight: 600;
}

.action-btn {
    cursor: pointer;
    display: flex;
    align-items: center;
    gap: 4px;
    white-space: nowrap;
    transition: color 0.16s ease;
}

.action-btn:hover {
    color: var(--topbar-hover);
}

.text-primary {
    color: var(--topbar-hover);
}

.identity {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    color: var(--topbar-text);
    font-weight: 600;
    white-space: nowrap;
}

.identity .el-icon {
    color: var(--brand-color);
}

.identity-name {
    font-size: 0.85rem;
    letter-spacing: 0.02em;
}

.logout-btn {
    color: #e0a95e;
}

.logout-btn:hover {
    color: #ff8f7a;
}

.divider {
    color: var(--topbar-line);
}

.sub-status-bar {
    height: 30px;
    background: var(--panel-bg);
    border-bottom: 1px solid var(--border-color);
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 0 20px;
    font-size: 0.73rem;
    color: var(--text-sub);
}

.status-left {
    display: flex;
    align-items: center;
    gap: 14px;
    min-width: 0;
}

.status-meta {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    color: var(--text-muted);
    white-space: nowrap;
}

.status-meta strong {
    color: var(--brand-color);
    font-family: var(--font-mono);
    font-variant-numeric: tabular-nums;
    font-weight: 600;
    letter-spacing: 0.03em;
}

.status-meta strong.is-voice {
    color: var(--status-success);
}

.status-meta strong.is-data {
    color: var(--brand-color);
}

.status-badge {
    background: var(--input-bg) !important;
    border: 1px solid var(--border-color);
    color: var(--text-sub);
    padding: 2px 8px;
    border-radius: var(--radius);
    display: inline-flex;
    align-items: center;
}

.status-badge .dot {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--status-success);
    margin-right: 5px;
}

.status-badge.is-talking {
    border-color: var(--status-danger);
    background: rgba(193, 74, 61, 0.12) !important;
    color: var(--status-danger);
}

.status-badge.is-talking .dot {
    background: var(--status-danger);
    animation: badge-pulse 1s ease-in-out infinite;
}

.status-badge.is-receiving {
    border-color: var(--status-success);
    background: rgba(47, 143, 99, 0.14) !important;
    color: var(--status-success);
}

.status-badge.is-receiving .dot {
    background: var(--status-success);
    animation: badge-pulse 1.2s ease-in-out infinite;
}

@keyframes badge-pulse {
    0%,
    100% {
        opacity: 1;
    }

    50% {
        opacity: 0.35;
    }
}

.status-right {
    display: flex;
    align-items: center;
    gap: 20px;
    font-family: var(--font-mono);
    font-variant-numeric: tabular-nums;
}

.time {
    color: var(--brand-color);
    font-weight: bold;
    font-size: 0.8rem;
}

.work-status {
    display: flex;
    align-items: center;
}

.status-indicator {
    display: inline-flex;
    align-items: center;
    margin-left: 4px;
    font-weight: bold;
}

.status-indicator .dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    margin-right: 5px;
}

.status-indicator.is-tx {
    color: var(--status-danger);
}

.status-indicator.is-tx .dot {
    background-color: var(--status-danger);
    box-shadow: 0 0 6px var(--status-danger);
    animation: pulse-red 1s infinite alternate;
}

.status-indicator.is-idle {
    color: var(--status-success);
}

.status-indicator.is-idle .dot {
    background-color: var(--status-success);
}


/* ================= 综合信息弹框样式 ================= */
/* 状态信息面板 */
.status-panel {
    display: grid;
    grid-template-columns: repeat(2, 1fr);
    /* 两列布局 */
    gap: 15px;
    background: var(--input-bg);
    padding: 15px;
    border-radius: var(--radius);
    border: 1px solid var(--border-color);
}

.status-item {
    display: flex;
    justify-content: space-between;
    align-items: center;
    font-size: 13px;
}

.status-item .label {
    color: var(--text-sub);
}

.status-item .value {
    font-weight: bold;
    color: var(--text-main);
}
</style>
