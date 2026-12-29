<template>
    <div class="admin-view">
        <!-- ============ 顶栏 ============ -->
        <header class="admin-bar">
            <div class="brand">
                <span class="shield" aria-hidden="true"></span>
                <div class="brand-text">
                    <strong>管理控制台</strong>
                    <small>SINCGARS 电台软件系统 · HOPPING SET &amp; KEY MANAGEMENT</small>
                </div>
            </div>

            <div class="admin-actions">
                <span class="config-mode"><i></i>配置模式</span>
                <span class="admin-name">{{ auth.user?.name || '系统管理员' }}</span>
                <el-button class="bar-btn" :title="themeLabel" @click="toggleTheme">
                    <el-icon>
                        <Sunny v-if="isDark" />
                        <Moon v-else />
                    </el-icon>
                    <span>{{ themeLabel }}</span>
                </el-button>
                <el-button class="bar-btn bar-btn-danger" @click="logout">
                    <el-icon><SwitchButton /></el-icon>
                    <span>退出管理</span>
                </el-button>
            </div>
        </header>

        <main class="admin-main">
            <header class="page-head">
                <p class="eyebrow">SEC-01 / INITIAL CONFIG</p>
                <h1>跳频集与密钥管理</h1>
                <p class="lead">初始配置 · 信道 01–07 跳频集与 TSK / TEK 密钥库</p>
            </header>

            <!-- ============ 01 工作信道 ============ -->
            <section class="block">
                <div class="block-head">
                    <span class="block-no">01</span>
                    <h2>工作信道</h2>
                    <span class="block-tag">CHANNEL SELECT</span>
                </div>

                <div class="block-body">
                    <div class="channel-row" role="group" aria-label="工作信道">
                        <button v-for="channel in CHANNELS" :key="channel" type="button" class="channel-btn"
                            :class="{ active: activeChannel === channel }" :aria-pressed="activeChannel === channel"
                            @click="activeChannel = channel">
                            {{ channelLabel(channel) }}
                        </button>
                    </div>
                    <p class="channel-hint">
                        <span class="hint-mark" aria-hidden="true"></span>
                        {{ channelHint }}
                    </p>
                </div>
            </section>

            <!-- ============ 02 标准信道 01–06 ============ -->
            <section v-if="!isCustomChannel" class="block">
                <div class="block-head">
                    <span class="block-no">02</span>
                    <h2>跳频集配置</h2>
                    <span class="block-tag">CHANNEL {{ channelLabel(activeChannel) }} / STANDARD</span>
                </div>

                <div class="block-body">
                    <div class="notice">
                        <span class="notice-dot" aria-hidden="true"></span>
                        <strong>标准跳频配置</strong>
                        <span class="notice-divider" aria-hidden="true"></span>
                        <span>导入文件已加密封装，内容不可查看或编辑。</span>
                    </div>

                    <div class="file-row">
                        <el-icon class="file-icon"><Lock /></el-icon>
                        <div class="file-body">
                            <p class="file-name" :class="{ empty: !currentStandard.fileName }">
                                {{ currentStandard.fileName || '尚未导入跳频集文件' }}
                            </p>
                            <p class="file-meta">
                                信道 {{ channelLabel(activeChannel) }} · 加密频点文件
                                <template v-if="currentStandard.importedAt"> · 导入于 {{ currentStandard.importedAt }}</template>
                            </p>
                        </div>
                    </div>

                    <div class="standard-upload">
                        <label class="fld key-pwd">
                            <span>文件密码</span>
                            <el-input ref="standardPasswordRef" v-model="standardPassword" type="password" show-password
                                :disabled="verifyingStandard" autocomplete="new-password" placeholder="请输入加密文件密码" />
                        </label>
                        <el-button type="primary" class="square-btn" :loading="verifyingStandard" @click="chooseStandardFile">
                            <el-icon v-if="!verifyingStandard"><Upload /></el-icon>
                            <span>{{ verifyingStandard ? '正在校验…' : '导入加密文件' }}</span>
                        </el-button>
                    </div>

                    <p class="key-sim-note">
                        加密文件需输入对应文件的解密密码，本地校验通过后才可导入；密码不上传、不落库。
                    </p>
                </div>
            </section>

            <!-- ============ 02 信道 07 自定义 ============ -->
            <section v-else class="block">
                <div class="block-head">
                    <span class="block-no">02</span>
                    <h2>自定义跳频集</h2>
                    <span class="block-tag">CHANNEL 07 / CUSTOM</span>
                </div>

                <div class="block-body">
                    <!-- 元信息 -->
                    <div class="hop-meta">
                        <span class="meta-item"><b>{{ candidateLabel }}</b> 个候选频点</span>
                        <span class="meta-divider" aria-hidden="true"></span>
                        <span class="meta-item">30,000 kHz 起 · 每点递增 25 kHz</span>
                    </div>

                    <!-- 三种输入方式（第四种为网格点选） -->
                    <div class="mode-grid">
                        <!-- 频率选取 -->
                        <div class="mode-card">
                            <div class="mode-head">
                                <span class="mode-idx">01</span>
                                <h3>频率选取</h3>
                            </div>
                            <label class="fld">
                                <span>中心频率 (kHz)</span>
                                <el-input v-model="freqCenter" inputmode="numeric" placeholder="如 45000" />
                            </label>
                            <label class="fld">
                                <span>带宽 (kHz)</span>
                                <el-input v-model="freqBandwidth" inputmode="numeric" placeholder="如 2000" />
                            </label>
                            <el-button type="primary" class="mode-btn" @click="applyFrequencyRange">
                                应用频率区间
                            </el-button>
                            <p class="mode-note">命中区间内的候选点将整体替换当前选择</p>
                        </div>

                        <!-- 随机新增 -->
                        <div class="mode-card">
                            <div class="mode-head">
                                <span class="mode-idx">02</span>
                                <h3>随机新增</h3>
                            </div>
                            <label class="fld">
                                <span>数量 n</span>
                                <el-input v-model="randomCount" inputmode="numeric" placeholder="如 32" />
                            </label>
                            <el-button type="primary" class="mode-btn" @click="addRandomFreqs">
                                随机加入
                            </el-button>
                            <p class="mode-note">从尚未选中的候选点中随机抽取，已选点保留</p>
                        </div>

                        <!-- 区间选择 -->
                        <div class="mode-card">
                            <div class="mode-head">
                                <span class="mode-idx">03</span>
                                <h3>区间选择</h3>
                            </div>
                            <label class="fld">
                                <span>第 x 个开始</span>
                                <el-input v-model="rangeStart" inputmode="numeric" placeholder="如 1" />
                            </label>
                            <label class="fld">
                                <span>选 n 个</span>
                                <el-input v-model="rangeCount" inputmode="numeric" placeholder="如 64" />
                            </label>
                            <el-button type="primary" class="mode-btn" @click="applyRange">
                                加入区间
                            </el-button>
                            <p class="mode-note">与已有选择合并，越界自动截断</p>
                        </div>
                    </div>

                    <!-- 网格点选 -->
                    <div class="grid-section">
                        <div class="grid-tool">
                            <span class="tool-title">04 · 网格点选</span>
                            <el-button class="square-btn" size="small" @click="selectAllFreqs">
                                全选 {{ candidateLabel }} 频点
                            </el-button>
                            <el-button class="square-btn danger-ghost" size="small" @click="clearFreqs">
                                清空
                            </el-button>
                            <span class="grid-tip">单击频点切换选中状态</span>
                        </div>

                        <div class="hop-grid" role="group" aria-label="候选频点网格">
                            <button v-for="(freq, index) in CANDIDATES" :key="freq" type="button" class="hop-cell"
                                :class="{ on: selectedFreqs.has(freq) }" :aria-pressed="selectedFreqs.has(freq)"
                                :title="`${CANDIDATE_LABELS[index]} kHz · ${CANDIDATE_MHZ[index]} MHz`"
                                @click="toggleFreq(freq)">
                                {{ CANDIDATE_LABELS[index] }}
                            </button>
                        </div>

                        <div class="summary">
                            <div class="sum-left">
                                <span class="sum-label">已选频点数量</span>
                                <strong class="sum-count">{{ selectedCount }}</strong>
                            </div>
                            <div class="sum-right">
                                <span class="sum-label">已选结果 (MHz)</span>
                                <p class="sum-mhz" :class="{ empty: !selectedCount }">{{ selectedMHz }}</p>
                            </div>
                        </div>
                    </div>

                    <!-- 导入 / 导出 / 保存 -->
                    <div class="hop-actions">
                        <el-button class="square-btn" @click="chooseCustomFile">
                            <el-icon><Upload /></el-icon>
                            <span>导入 .txt / .csv / .json</span>
                        </el-button>
                        <el-button class="square-btn" @click="exportHopSet">
                            <el-icon><Download /></el-icon>
                            <span>导出频点 (.txt)</span>
                        </el-button>
                        <el-button type="primary" class="square-btn save-btn" @click="saveHopSet">
                            <el-icon><Key /></el-icon>
                            <span>保存跳频集</span>
                        </el-button>
                    </div>
                </div>
            </section>

            <!-- ============ 03 密钥管理 ============ -->
            <section class="block">
                <div class="block-head">
                    <span class="block-no">03</span>
                    <h2>密钥管理</h2>
                    <span class="block-tag">TSK / TEK / KEY STORE</span>
                </div>

                <div class="block-body">
                    <div class="key-table">
                        <div v-for="row in keyRows" :key="row.code" class="key-row">
                            <div class="kr-name">
                                <strong>{{ row.code }}</strong>
                                <span>{{ row.desc }}</span>
                            </div>
                            <div class="kr-value">{{ row.value }}</div>
                            <div class="kr-state"><i aria-hidden="true"></i>有效</div>
                        </div>
                    </div>

                    <div class="file-row key-store-row">
                        <el-icon class="file-icon"><Lock /></el-icon>
                        <div class="file-body">
                            <p class="file-name">{{ keyStoreName }} · {{ keyState.syncDate }} 已同步</p>
                            <p class="file-meta">加密封装 · 密钥内容不回显</p>
                        </div>
                        <span class="ks-date">更新日期 {{ keyState.updatedAt }}</span>
                    </div>

                    <div class="key-upload">
                        <label class="fld key-pwd">
                            <span>文件密码</span>
                            <el-input ref="keyPasswordRef" v-model="keyPassword" type="password" show-password
                                :disabled="verifyingKey" autocomplete="new-password" placeholder="请输入密钥文件密码" />
                        </label>
                        <el-button type="primary" class="square-btn" :loading="verifyingKey" @click="triggerKeyUpload">
                            <el-icon v-if="!verifyingKey"><Upload /></el-icon>
                            <span>{{ verifyingKey ? '正在校验…' : '上传密钥文件' }}</span>
                        </el-button>
                    </div>

                    <p class="key-sim-note">
                        仅保存密钥文件元数据；密码用于本地解密校验，不上传、不落库，密钥内容不回显、不写入日志、不进入 URL。
                    </p>
                </div>
            </section>
        </main>

        <!-- 隐藏文件选择器 -->
        <input ref="standardFileInput" class="hidden-input" type="file" accept=".enc,.bin,.key,.dat,.txt"
            @change="onStandardFileSelected" />
        <input ref="customFileInput" class="hidden-input" type="file" accept=".txt,.csv,.json"
            @change="onCustomFileSelected" />
        <input ref="keyFileInput" class="hidden-input" type="file" accept=".enc,.bin,.key,.dat"
            @change="onKeyFileSelected" />
    </div>
</template>

<script setup>
import { computed, onMounted, reactive, ref } from 'vue'
import { ElMessage, ElMessageBox } from 'element-plus'
import { Download, Key, Lock, Moon, Sunny, SwitchButton, Upload } from '@element-plus/icons-vue'
import { useAuthStore } from '@/store/auth'
import { useTheme } from '@/composables/useTheme'
import {
    getChannelHopsets,
    getKeyStore,
    importStandardHopset,
    saveCustomHopset,
    uploadKeyFile,
} from '@/api/hopset'
import { toErrorMessage } from '@/api/http'
import { decryptSecurePackage, SecurePackageError } from '@/utils/securePackage'

const auth = useAuthStore()
const { isDark, themeLabel, toggleTheme } = useTheme()

// ================= 候选频点 =================
const CANDIDATE_COUNT = 2320
const BASE_FREQ = 30000
const FREQ_STEP = 25
const CANDIDATES = Array.from({ length: CANDIDATE_COUNT }, (_, i) => BASE_FREQ + i * FREQ_STEP)
const CANDIDATE_SET = new Set(CANDIDATES)
const CANDIDATE_LABELS = CANDIDATES.map(freq => freq.toLocaleString('en-US'))
const CANDIDATE_MHZ = CANDIDATES.map(freq => (freq / 1000).toFixed(3))
const TOP_FREQ = CANDIDATES[CANDIDATES.length - 1]
const candidateLabel = CANDIDATE_COUNT.toLocaleString('en-US')

// ================= 工作信道 =================
const CHANNELS = [1, 2, 3, 4, 5, 6, 7]
const activeChannel = ref(1)
const isCustomChannel = computed(() => activeChannel.value === 7)
const channelHint = computed(() => (
    isCustomChannel.value ? '自定义信道 · 可编辑跳频集' : '标准信道 · 加密频点文件'
))

// 标准信道 01–06 各自的文件状态（互相独立）
const standardChannels = reactive(
    Object.fromEntries([1, 2, 3, 4, 5, 6].map(n => [n, { fileName: '', importedAt: '' }]))
)
const currentStandard = computed(() => (
    standardChannels[activeChannel.value] || { fileName: '', importedAt: '' }
))
const standardFileInput = ref(null)
const standardPassword = ref('')
const standardPasswordRef = ref(null)
const verifyingStandard = ref(false)

// ================= 信道 07 频点选择 =================
const selectedFreqs = ref(new Set())
const savedFreqs = ref(new Set())

const selectedCount = computed(() => selectedFreqs.value.size)
const selectedMHz = computed(() => {
    const list = Array.from(selectedFreqs.value).sort((a, b) => a - b)
    if (!list.length) return '暂无'
    return list.map(freq => (freq / 1000).toFixed(3)).join(' · ')
})

const freqCenter = ref('45000')
const freqBandwidth = ref('2000')
const randomCount = ref('32')
const rangeStart = ref('1')
const rangeCount = ref('64')
const customFileInput = ref(null)

// ================= 密钥状态 =================
const keyState = reactive({
    version: 6,
    fileName: '',
    syncDate: '2026-11-24',
    updatedAt: '2026-11-24',
})
const keyPassword = ref('')
const keyPasswordRef = ref(null)
const verifyingKey = ref(false)
const keyFileInput = ref(null)

const keyRows = computed(() => ([
    { code: 'TSK', desc: '传输加密密钥', value: `TSK${keyState.version}` },
    { code: 'TEK', desc: '流量加密密钥', value: `TEK${keyState.version}` },
]))
const keyStoreName = computed(() => keyState.fileName || '密钥库')

// ================= 后端数据加载 =================
async function loadHopsets() {
    try {
        const channels = await getChannelHopsets()
        channels.forEach(item => {
            if (!item) return
            if (item.channelNo >= 1 && item.channelNo <= 6) {
                const target = standardChannels[item.channelNo]
                if (target) {
                    target.fileName = item.fileName || ''
                    target.importedAt = item.status === 'empty' ? '' : (item.updatedAt || '')
                }
            } else if (item.channelNo === 7) {
                const freqs = (item.freqs || []).filter(freq => CANDIDATE_SET.has(freq))
                savedFreqs.value = new Set(freqs)
                selectedFreqs.value = new Set(freqs)
            }
        })
    } catch (error) {
        console.warn('[admin] 跳频集加载失败', error)
    }
}

function applyKeyStore(data) {
    if (!data) return
    keyState.version = Number(data.version) || keyState.version
    keyState.fileName = data.fileName || ''
    keyState.syncDate = data.syncDate || ''
    keyState.updatedAt = data.updatedAt || ''
}

async function loadKeyStore() {
    try {
        applyKeyStore(await getKeyStore())
    } catch (error) {
        console.warn('[admin] 密钥库加载失败', error)
    }
}

onMounted(() => {
    loadHopsets()
    loadKeyStore()
})

// ================= 工具函数 =================
function channelLabel(channel) {
    return String(channel).padStart(2, '0')
}

function todayString() {
    const now = new Date()
    const pad = n => String(n).padStart(2, '0')
    return `${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())}`
}

const confirmOptions = (extra = {}) => ({
    type: 'warning',
    cancelButtonText: '取消',
    customClass: 'adm-msgbox',
    ...extra,
})

// ================= 退出 =================
function logout() {
    ElMessageBox.confirm('当前会话将结束，未保存的配置改动将丢失。', '退出管理', confirmOptions({
        confirmButtonText: '退出',
        confirmButtonClass: 'adm-danger-confirm',
    })).then(() => {
        // 确认后清理会话并整页回到登录页，确保退出一定生效
        auth.logout()
        window.location.hash = '#/login'
        window.location.reload()
    }).catch(() => {})
}

// ================= 标准信道导入 =================
function chooseStandardFile() {
    if (isCustomChannel.value) return
    if (!standardPassword.value.trim()) {
        ElMessage.warning('请先输入加密文件密码')
        standardPasswordRef.value?.focus()
        return
    }
    standardFileInput.value?.click()
}

async function onStandardFileSelected(event) {
    const file = event.target.files?.[0]
    event.target.value = ''
    if (!file) return
    const channel = activeChannel.value
    if (!standardChannels[channel]) return
    const label = channelLabel(channel)

    // 本地用输入的密码解密文件，密码错误或文件不匹配时阻止导入
    let payload
    verifyingStandard.value = true
    try {
        payload = await decryptSecurePackage(await file.arrayBuffer(), standardPassword.value, 'hopset')
    } catch (error) {
        const message = error instanceof SecurePackageError ? error.message : `无法读取文件：${file.name}`
        ElMessage.error(message)
        standardPasswordRef.value?.focus()
        return
    } finally {
        verifyingStandard.value = false
    }

    const freqCount = Number(payload.freqCount) > 0 ? Number(payload.freqCount) : 0
    try {
        await ElMessageBox.confirm(
            `解密校验通过。信道 ${label} 将载入『${file.name}』${freqCount ? `（${freqCount} 个频点）` : ''}。文件为加密封装，导入后不可查看或编辑。`,
            '导入加密跳频集',
            confirmOptions({ confirmButtonText: '导入' }),
        )
    } catch (error) {
        return
    }

    try {
        const result = await importStandardHopset(channel, { fileName: file.name, freqCount })
        standardChannels[channel].fileName = result?.fileName || file.name
        standardChannels[channel].importedAt = result?.updatedAt || todayString()
        standardPassword.value = ''
        ElMessage.success(`信道 ${label} 已导入 ${file.name}`)
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '跳频集导入失败'))
    }
}

// ================= 频率选取 =================
function applyFrequencyRange() {
    const center = Number(freqCenter.value)
    const bandwidth = Number(freqBandwidth.value)
    if (!Number.isFinite(center) || center <= 0 || !Number.isFinite(bandwidth) || bandwidth <= 0) {
        ElMessage.warning('请输入有效的中心频率与带宽')
        return
    }
    const low = center - bandwidth / 2
    const high = center + bandwidth / 2
    const hit = CANDIDATES.filter(freq => freq >= low && freq <= high)
    if (!hit.length) {
        ElMessage.warning('该中心与带宽区间内没有候选频点')
        return
    }
    selectedFreqs.value = new Set(hit)
    ElMessage.success(`频率选取完成，命中 ${hit.length} 个候选频点`)
}

// ================= 随机新增 =================
function addRandomFreqs() {
    const amount = Math.floor(Number(randomCount.value))
    if (!Number.isFinite(amount) || amount <= 0) {
        ElMessage.warning('请输入有效的随机数量')
        return
    }
    const pool = CANDIDATES.filter(freq => !selectedFreqs.value.has(freq))
    if (!pool.length) {
        ElMessage.warning('没有可用的未选频点')
        return
    }
    const take = Math.min(amount, pool.length)
    const next = new Set(selectedFreqs.value)
    for (let i = 0; i < take; i += 1) {
        const index = Math.floor(Math.random() * pool.length)
        next.add(pool[index])
        pool.splice(index, 1)
    }
    selectedFreqs.value = next
    ElMessage.success(`随机加入 ${take} 个频点`)
}

// ================= 区间选择 =================
function applyRange() {
    const start = Math.floor(Number(rangeStart.value))
    const amount = Math.floor(Number(rangeCount.value))
    if (!Number.isFinite(start) || start < 1 || !Number.isFinite(amount) || amount < 1) {
        ElMessage.warning('请输入有效的起始序号与数量')
        return
    }
    const startIndex = Math.min(start, CANDIDATE_COUNT) - 1
    const rawEnd = start + amount - 1
    const truncated = rawEnd > CANDIDATE_COUNT
    const endIndex = Math.min(rawEnd, CANDIDATE_COUNT) - 1

    const next = new Set(selectedFreqs.value)
    let added = 0
    for (let i = startIndex; i <= endIndex; i += 1) {
        if (!next.has(CANDIDATES[i])) {
            next.add(CANDIDATES[i])
            added += 1
        }
    }

    if (!added) {
        ElMessage.warning('所选区间内频点已全部选中')
        return
    }
    selectedFreqs.value = next
    ElMessage.success(`加入 ${added} 个频点`)
    if (truncated) {
        ElMessage.warning(`已自动截断至第 ${CANDIDATE_COUNT} 个`)
    }
}

// ================= 网格点选 =================
function toggleFreq(freq) {
    const next = new Set(selectedFreqs.value)
    if (next.has(freq)) next.delete(freq)
    else next.add(freq)
    selectedFreqs.value = next
}

function selectAllFreqs() {
    selectedFreqs.value = new Set(CANDIDATES)
}

function clearFreqs() {
    const count = selectedCount.value
    if (!count) {
        ElMessage.warning('当前没有已选频点')
        return
    }
    ElMessageBox.confirm(`将清空的 ${count} 个频点。`, '清空频点', confirmOptions({
        confirmButtonText: '清空',
        confirmButtonClass: 'adm-danger-confirm',
    })).then(() => {
        selectedFreqs.value = new Set()
        ElMessage.success(`已清空 ${count} 个频点`)
    }).catch(() => {})
}

// ================= 导入 =================
function chooseCustomFile() {
    customFileInput.value?.click()
}

async function onCustomFileSelected(event) {
    const file = event.target.files?.[0]
    event.target.value = ''
    if (!file) return

    let text = ''
    try {
        text = await file.text()
    } catch (error) {
        ElMessage.warning(`无法读取文件：${file.name}`)
        return
    }

    const tokens = text.match(/-?\d+(?:\.\d+)?/g) || []
    const valid = new Set()
    tokens.forEach(token => {
        const value = Number(token)
        if (!Number.isFinite(value) || value <= 0) return
        const khz = Math.round(value < 1000 ? value * 1000 : value)
        if (CANDIDATE_SET.has(khz)) valid.add(khz)
    })

    selectedFreqs.value = valid
    const message = `导入 ${file.name}：识别 ${tokens.length} 个数字，有效频点 ${valid.size} 个`
    if (valid.size === 0) ElMessage.warning(message)
    else ElMessage.success(message)
}

// ================= 导出 =================
function exportHopSet() {
    const list = Array.from(selectedFreqs.value).sort((a, b) => a - b)
    if (!list.length) {
        ElMessage.warning('没有可导出的频点')
        return
    }
    const blob = new Blob([list.join('\n')], { type: 'text/plain;charset=utf-8' })
    const url = URL.createObjectURL(blob)
    const link = document.createElement('a')
    link.href = url
    link.download = 'custom-hop-set.txt'
    document.body.appendChild(link)
    link.click()
    document.body.removeChild(link)
    URL.revokeObjectURL(url)
    ElMessage.success(`已导出 ${list.length} 个频点至 custom-hop-set.txt`)
}

// ================= 保存 =================
function saveHopSet() {
    const count = selectedCount.value
    if (!count) {
        ElMessage.warning('当前没有已选频点，无法保存')
        return
    }
    ElMessageBox.confirm(
        `将 ${count} 个频点保存至信道 07（30,000 – ${TOP_FREQ.toLocaleString('en-US')} kHz）。保存后立即生效。`,
        '保存跳频集',
        confirmOptions({ confirmButtonText: '保存' }),
    ).then(async () => {
        try {
            const freqs = Array.from(selectedFreqs.value).sort((a, b) => a - b)
            const result = await saveCustomHopset({ freqs })
            savedFreqs.value = new Set(selectedFreqs.value)
            ElMessage.success(`已保存 ${result?.freqCount || freqs.length} 个频点`)
        } catch (error) {
            ElMessage.error(toErrorMessage(error, '跳频集保存失败'))
        }
    }).catch(() => {
        selectedFreqs.value = new Set(savedFreqs.value)
        ElMessage.info('已取消保存，跳频选择已恢复')
    })
}

// ================= 密钥上传 =================
function triggerKeyUpload() {
    if (!keyPassword.value.trim()) {
        ElMessage.warning('请先输入密钥文件密码')
        keyPasswordRef.value?.focus()
        return
    }
    keyFileInput.value?.click()
}

async function onKeyFileSelected(event) {
    const file = event.target.files?.[0]
    event.target.value = ''
    if (!file) return

    // 本地用输入的密码解密文件，密码错误或文件不匹配时阻止上传
    let payload
    verifyingKey.value = true
    try {
        payload = await decryptSecurePackage(await file.arrayBuffer(), keyPassword.value, 'keyset')
    } catch (error) {
        const message = error instanceof SecurePackageError ? error.message : `无法读取文件：${file.name}`
        ElMessage.error(message)
        keyPasswordRef.value?.focus()
        return
    } finally {
        verifyingKey.value = false
    }

    const versionText = payload.version ? `（密钥版本 ${payload.version}）` : ''
    ElMessageBox.confirm(
        `解密校验通过。将使用『${file.name}』${versionText}更新 TSK / TEK。密钥文件内容与密码不会上传到服务器。`,
        '上传密钥文件',
        confirmOptions({ confirmButtonText: '上传' }),
    ).then(async () => {
        try {
            applyKeyStore(await uploadKeyFile({ fileName: file.name }))
            keyPassword.value = ''
            ElMessage.success(`密钥库已更新：${file.name}`)
        } catch (error) {
            ElMessage.error(toErrorMessage(error, '密钥文件上传失败'))
        }
    }).catch(() => {})
}
</script>

<style scoped>
.admin-view {
    /* 指挥终端全局令牌映射：切换主题时整页自动同步 */
    --adm-brand: var(--brand-color);
    --adm-brand-ink: var(--brand-strong);
    --adm-brand-soft: var(--brand-soft);
    --adm-ink: var(--text-main);
    --adm-muted: var(--text-muted);
    --adm-line: var(--border-color);
    --adm-line-soft: var(--border-soft);
    --adm-panel: var(--panel-bg);
    --adm-panel-alt: var(--bg-color);
    --adm-bg: var(--bg-color);
    --adm-danger: var(--status-danger);
    --adm-warn: var(--status-warning);
    --adm-ok: var(--status-success);
    --adm-bar: var(--topbar-bg);
    --adm-bar-ink: var(--topbar-text);
    --adm-mint: var(--topbar-hover);

    height: 100vh;
    overflow-y: auto;
    background:
        linear-gradient(180deg, var(--brand-soft), transparent 240px),
        var(--adm-bg);
    color: var(--adm-ink);
    font-family: 'Segoe UI', 'PingFang SC', 'Microsoft YaHei', sans-serif;
}

:global(.dark-theme .admin-view) {
    background:
        linear-gradient(180deg, var(--brand-soft), transparent 240px),
        var(--adm-bg);
}

/* ============ 顶栏 ============ */
.admin-bar {
    position: sticky;
    top: 0;
    z-index: 20;
    display: flex;
    height: 60px;
    align-items: center;
    justify-content: space-between;
    gap: 16px;
    padding: 0 22px;
    background: var(--adm-bar);
    color: var(--adm-bar-ink);
}

.brand {
    display: flex;
    min-width: 0;
    align-items: center;
    gap: 12px;
}

.shield {
    flex: none;
    width: 18px;
    height: 21px;
    border: 1px solid var(--adm-mint);
    clip-path: polygon(50% 0, 100% 18%, 100% 62%, 50% 100%, 0 62%, 0 18%);
}

.brand-text {
    min-width: 0;
}

.brand-text strong {
    display: block;
    font-size: 15px;
    letter-spacing: 0.12em;
}

.brand-text small {
    display: block;
    font-family: var(--font-mono);
    font-size: 11px;
    letter-spacing: 0.1em;
    opacity: 0.58;
    white-space: nowrap;
}

.admin-actions {
    display: flex;
    flex: none;
    align-items: center;
    gap: 14px;
    font-size: 12px;
}

.config-mode {
    display: inline-flex;
    align-items: center;
    gap: 7px;
    color: var(--adm-mint);
    font-size: 11px;
    letter-spacing: 0.08em;
}

.config-mode i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: #57c99a;
    box-shadow: 0 0 0 3px rgba(87, 201, 154, 0.18);
    animation: config-pulse 2.4s ease-out infinite;
}

@keyframes config-pulse {
    0% {
        box-shadow: 0 0 0 0 rgba(87, 201, 154, 0.45);
    }

    70% {
        box-shadow: 0 0 0 7px rgba(87, 201, 154, 0);
    }

    100% {
        box-shadow: 0 0 0 0 rgba(87, 201, 154, 0);
    }
}

.admin-name {
    max-width: 150px;
    overflow: hidden;
    font-size: 12px;
    opacity: 0.85;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.admin-bar .bar-btn {
    height: 28px;
    padding: 0 10px;
    border: 1px solid var(--topbar-line) !important;
    border-radius: var(--radius) !important;
    background: transparent !important;
    color: var(--adm-bar-ink) !important;
    font-size: 11px;
    letter-spacing: 0.06em;
}

.admin-bar .bar-btn:hover {
    border-color: var(--topbar-hover) !important;
    background: rgba(127, 210, 240, 0.1) !important;
    color: #ffffff !important;
}

.admin-bar .bar-btn .el-icon {
    margin-right: 5px;
    font-size: 13px;
}

.admin-bar .bar-btn-danger {
    border-color: rgba(224, 120, 100, 0.5) !important;
    color: #f0b4a6 !important;
}

.admin-bar .bar-btn-danger:hover {
    border-color: rgba(224, 120, 100, 0.9) !important;
    background: rgba(180, 67, 47, 0.22) !important;
    color: #ffd8ce !important;
}

/* ============ 主体 ============ */
.admin-main {
    max-width: 1360px;
    margin: 0 auto;
    padding: 26px 28px 46px;
}

.page-head .eyebrow {
    margin: 0;
    color: var(--adm-muted);
    font-family: var(--font-mono);
    font-size: 11px;
    letter-spacing: 0.16em;
}

.page-head h1 {
    margin: 7px 0 5px;
    font-size: 23px;
    letter-spacing: 0.06em;
}

.page-head .lead {
    margin: 0;
    color: var(--adm-muted);
    font-size: 12px;
    letter-spacing: 0.03em;
}

/* ============ 区块 ============ */
.block {
    margin-top: 18px;
    border: 1px solid var(--adm-line);
    background: var(--adm-panel);
}

.block-head {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 9px 14px;
    border-bottom: 1px solid var(--adm-line);
    background: var(--adm-panel-alt);
}

.block-no {
    padding: 1px 6px;
    border: 1px solid var(--adm-brand);
    color: var(--adm-brand-ink);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
    letter-spacing: 0.1em;
}

.block-head h2 {
    margin: 0;
    font-size: 13px;
    letter-spacing: 0.14em;
}

.block-tag {
    margin-left: auto;
    color: var(--adm-muted);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
    letter-spacing: 0.12em;
}

.block-body {
    padding: 16px 14px 18px;
}

/* ============ 信道 ============ */
.channel-row {
    display: flex;
    gap: 8px;
    flex-wrap: nowrap;
}

.channel-btn {
    flex: none;
    width: 38px;
    height: 34px;
    border: 1px solid var(--adm-line);
    border-radius: 0;
    background: var(--adm-panel);
    color: var(--adm-muted);
    cursor: pointer;
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 13px;
    letter-spacing: 0.06em;
    transition: border-color 0.16s ease, color 0.16s ease, background 0.16s ease;
}

.channel-btn:hover {
    border-color: var(--adm-brand);
    color: var(--adm-brand-ink);
}

.channel-btn.active {
    border-color: var(--adm-brand);
    background: var(--adm-brand);
    color: #eef6fa;
}

.channel-hint {
    display: flex;
    align-items: center;
    gap: 7px;
    margin: 12px 0 0;
    color: var(--adm-muted);
    font-size: 12px;
}

.hint-mark {
    width: 12px;
    height: 1px;
    background: var(--adm-brand);
}

/* ============ 说明条 ============ */
.notice {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 9px 12px;
    border-left: 3px solid var(--adm-warn);
    background: rgba(184, 134, 47, 0.09);
    color: var(--adm-muted);
    font-size: 12px;
}

.notice strong {
    color: var(--adm-ink);
    font-size: 12px;
    letter-spacing: 0.06em;
}

.notice-dot {
    flex: none;
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--adm-warn);
}

.notice-divider {
    width: 1px;
    height: 12px;
    background: var(--adm-line);
}

/* ============ 文件行 ============ */
.file-row {
    display: flex;
    align-items: center;
    gap: 12px;
    margin-top: 12px;
    padding: 12px 14px;
    border: 1px solid var(--adm-line-soft);
    background: var(--adm-panel-alt);
}

.file-icon {
    flex: none;
    color: var(--adm-brand-ink);
    font-size: 17px;
}

.file-body {
    min-width: 0;
    flex: 1;
}

.file-name {
    margin: 0;
    overflow: hidden;
    color: var(--adm-ink);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 13px;
    letter-spacing: 0.02em;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.file-name.empty {
    color: var(--adm-muted);
    font-family: inherit;
    font-style: normal;
}

.file-meta {
    margin: 4px 0 0;
    color: var(--adm-muted);
    font-size: 11px;
    letter-spacing: 0.03em;
}

.ks-date {
    flex: none;
    color: var(--adm-muted);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
}

/* ============ 自定义信道 ============ */
.hop-meta {
    display: flex;
    align-items: center;
    gap: 12px;
    padding-bottom: 12px;
    border-bottom: 1px solid var(--adm-line-soft);
    color: var(--adm-muted);
    font-size: 12px;
}

.meta-item {
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    letter-spacing: 0.03em;
}

.meta-item b {
    color: var(--adm-ink);
    font-size: 13px;
}

.meta-divider {
    width: 1px;
    height: 12px;
    background: var(--adm-line);
}

.mode-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(240px, 1fr));
    gap: 12px;
    margin-top: 14px;
}

.mode-card {
    display: flex;
    flex-direction: column;
    gap: 8px;
    padding: 12px;
    border: 1px solid var(--adm-line-soft);
    background: var(--adm-panel-alt);
}

.mode-head {
    display: flex;
    align-items: center;
    gap: 8px;
}

.mode-idx {
    padding: 0 5px;
    border: 1px solid var(--adm-line);
    color: var(--adm-muted);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
}

.mode-head h3 {
    margin: 0;
    font-size: 12px;
    letter-spacing: 0.1em;
}

.fld {
    display: flex;
    min-width: 0;
    flex: 1;
    flex-direction: column;
    gap: 4px;
}

.fld>span {
    color: var(--adm-muted);
    font-size: 11px;
    letter-spacing: 0.05em;
}

.mode-btn {
    height: 30px;
    margin-top: auto;
    border-radius: 0;
    font-size: 12px;
    letter-spacing: 0.08em;
}

.mode-card .fld {
    flex: none;
}

.mode-note {
    margin: 0;
    color: var(--adm-muted);
    font-size: 11px;
    line-height: 1.5;
}

/* Element Plus 方角与配色 */
.admin-view :deep(.el-input__wrapper) {
    border-radius: 0 !important;
    box-shadow: 0 0 0 1px var(--adm-line) inset !important;
    background-color: var(--adm-panel) !important;
}

.admin-view :deep(.el-input__wrapper.is-focus) {
    box-shadow: 0 0 0 1px var(--adm-brand) inset !important;
}

.admin-view :deep(.el-input__inner) {
    height: 30px;
    color: var(--adm-ink) !important;
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 12px;
}

.admin-view :deep(.el-input__inner::placeholder) {
    color: var(--adm-muted);
    font-family: inherit;
    opacity: 0.75;
}

.admin-view :deep(.el-input__password),
.admin-view :deep(.el-input__suffix) {
    color: var(--adm-muted);
}

.admin-view .square-btn {
    border-radius: 0;
    font-size: 12px;
    letter-spacing: 0.04em;
}

.admin-view .square-btn .el-icon {
    margin-right: 5px;
}

.admin-view .danger-ghost {
    border-color: rgba(180, 67, 47, 0.55);
    background: transparent;
    color: var(--adm-danger);
}

.admin-view .danger-ghost:hover {
    border-color: var(--adm-danger);
    background: rgba(180, 67, 47, 0.1);
    color: var(--adm-danger);
}

/* ============ 网格 ============ */
.grid-section {
    margin-top: 16px;
}

.grid-tool {
    display: flex;
    align-items: center;
    gap: 10px;
    margin-bottom: 8px;
}

.tool-title {
    color: var(--adm-muted);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
    letter-spacing: 0.1em;
}

.grid-tip {
    margin-left: auto;
    color: var(--adm-muted);
    font-size: 11px;
}

.hop-grid {
    display: grid;
    max-height: 240px;
    padding: 1px;
    border: 1px solid var(--adm-line);
    background: var(--adm-line-soft);
    gap: 1px;
    grid-template-columns: repeat(8, minmax(0, 1fr));
    overflow-y: auto;
}

.hop-cell {
    height: 24px;
    min-width: 0;
    padding: 0 4px;
    border: 1px solid transparent;
    border-radius: 0;
    background: var(--adm-panel);
    color: var(--adm-muted);
    cursor: pointer;
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
    letter-spacing: 0.02em;
    overflow: hidden;
    text-align: center;
    text-overflow: ellipsis;
    transition: background 0.12s ease, color 0.12s ease, border-color 0.12s ease;
    white-space: nowrap;
}

.hop-cell:hover {
    border-color: var(--adm-brand);
    color: var(--adm-brand-ink);
}

.hop-cell.on {
    border-color: var(--adm-brand);
    background: var(--adm-brand);
    color: #eef6fa;
}

/* ============ 汇总 ============ */
.summary {
    display: grid;
    margin-top: 10px;
    border: 1px solid var(--adm-line-soft);
    background: var(--adm-panel-alt);
    grid-template-columns: 190px minmax(0, 1fr);
}

.sum-left,
.sum-right {
    display: flex;
    flex-direction: column;
    gap: 4px;
    padding: 10px 12px;
}

.sum-left {
    border-right: 1px solid var(--adm-line-soft);
}

.sum-label {
    color: var(--adm-muted);
    font-size: 11px;
    letter-spacing: 0.06em;
}

.sum-count {
    color: var(--adm-brand-ink);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 20px;
    letter-spacing: 0.04em;
}

.sum-mhz {
    max-height: 92px;
    margin: 0;
    color: var(--adm-ink);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 11px;
    line-height: 1.7;
    overflow-y: auto;
    word-break: break-all;
}

.sum-mhz.empty {
    color: var(--adm-muted);
}

/* ============ 操作行 ============ */
.hop-actions {
    display: flex;
    align-items: center;
    gap: 10px;
    margin-top: 14px;
    padding-top: 14px;
    border-top: 1px solid var(--adm-line-soft);
    flex-wrap: wrap;
}

.hop-actions .save-btn {
    margin-left: auto;
}

/* ============ 密钥 ============ */
.key-table {
    border: 1px solid var(--adm-line-soft);
}

.key-row {
    display: grid;
    align-items: center;
    background: var(--adm-panel-alt);
    grid-template-columns: minmax(0, 1fr) 160px 80px;
}

.key-row+.key-row {
    border-top: 1px solid var(--adm-line-soft);
}

.kr-name {
    display: flex;
    align-items: baseline;
    gap: 10px;
    padding: 10px 12px;
}

.kr-name strong {
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 13px;
    letter-spacing: 0.1em;
}

.kr-name span {
    color: var(--adm-muted);
    font-size: 11px;
}

.kr-value {
    padding: 10px 12px;
    color: var(--adm-brand-ink);
    font-family: 'Consolas', 'JetBrains Mono', monospace;
    font-size: 13px;
    letter-spacing: 0.08em;
}

.kr-state {
    display: flex;
    align-items: center;
    gap: 6px;
    padding: 10px 12px;
    color: var(--adm-ok);
    font-size: 11px;
}

.kr-state i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--adm-ok);
}

.key-store-row {
    margin-top: 12px;
}

.key-upload,
.standard-upload {
    display: flex;
    align-items: flex-end;
    gap: 12px;
    margin-top: 12px;
}

.key-pwd {
    max-width: 320px;
}

.key-upload .square-btn,
.standard-upload .square-btn {
    height: 32px;
}

.key-sim-note {
    margin: 10px 0 0;
    padding-left: 10px;
    border-left: 2px solid var(--adm-warn);
    color: var(--adm-muted);
    font-size: 11px;
    line-height: 1.7;
}

.hidden-input {
    display: none;
}

/* ============ 自适应 ============ */
@media (max-width: 1100px) {
    .admin-main {
        padding: 22px 20px 40px;
    }

    .summary {
        grid-template-columns: 150px minmax(0, 1fr);
    }

    .key-row {
        grid-template-columns: minmax(0, 1fr) 120px 70px;
    }

    .brand-text small {
        letter-spacing: 0.06em;
    }
}

@media (max-width: 900px) {
    .hop-grid {
        grid-template-columns: repeat(4, minmax(0, 1fr));
    }

    .summary {
        grid-template-columns: minmax(0, 1fr);
    }

    .sum-left {
        border-right: 0;
        border-bottom: 1px solid var(--adm-line-soft);
    }
}
</style>

<style>
/* 确认框（挂载于 body，需非 scoped 样式） */
.adm-msgbox {
    border-radius: 0 !important;
    font-family: 'Segoe UI', 'PingFang SC', 'Microsoft YaHei', sans-serif;
}

.adm-msgbox .el-message-box__title {
    font-size: 15px;
    letter-spacing: 0.08em;
}

.adm-msgbox .el-message-box__message {
    font-size: 12px;
    line-height: 1.7;
}

.adm-msgbox .el-button {
    border-radius: var(--radius) !important;
    font-size: 12px;
}

.adm-msgbox .el-button--primary {
    background-color: var(--brand-color) !important;
    border-color: var(--brand-color) !important;
}

.adm-msgbox .el-button--primary:hover {
    background-color: var(--brand-strong) !important;
    border-color: var(--brand-strong) !important;
}

.adm-msgbox .adm-danger-confirm {
    background-color: var(--status-danger) !important;
    border-color: var(--status-danger) !important;
    color: #ffffff !important;
}

.adm-msgbox .adm-danger-confirm:hover {
    background-color: #9a3625 !important;
    border-color: #9a3625 !important;
}
</style>
