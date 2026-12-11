<template>
    <el-drawer v-model="visible" size="85%" :with-header="false" class="ops-drawer">
        <div class="ops-layout">

            <!-- ================= 左侧：业务数据检测模块 ================= -->
            <div class="ops-left-panel">
                <div class="ops-header">
                    <span class="title">业务数据检测模块</span>
                    <div class="connection">
                        <span style="color:#909399; margin-right: 10px; font-size: 12px;">未连接</span>
                        <el-input size="small" v-model="ipAddress" style="width: 160px; margin-right: 10px;" />
                        <el-button size="small" type="primary">连接</el-button>
                    </div>
                </div>
<!-- 
                <div class="data-info">
                    <span>总数据：{{ configStore.receiveDataList && configStore.receiveDataList.length }}</span>
                    <span>数据：</span>
                    <span>状态：</span>
                    <span>事件：已处理：</span>
                </div> -->

                <!-- 🌟 接收区：改造成实时数据流展示 -->
                <div class="io-section receive-section">
                    <div class="io-header">
                        <span class="io-title">接收区 (最新数据)</span>
                        <div style="display: flex; align-items: center;">
                            <el-radio-group v-model="receiveType" size="small"><el-radio
                                    label="HEX">HEX</el-radio><el-radio label="ASCII">ASCII</el-radio></el-radio-group>
                            <el-button size="small" type="primary" style="margin-left: 15px;"
                                @click="configStore.receiveDataList = []">清空接收</el-button>
                        </div>
                    </div>
                    <!-- 滚动数据区 -->
                    <div class="io-box receive-data-box">
                        <div v-if="configStore.receiveDataList.length === 0" class="empty-text">暂无接收数据</div>
                        <div v-for="(item, index) in configStore.receiveDataList" :key="index" class="data-row">
                            <span class="data-time">{{ item.time }}</span>
                            <span class="data-content" :class="receiveType.toLowerCase()">{{ item.content }}</span>
                        </div>
                    </div>
                </div>

                <!-- 发送区 (极简富文本) -->
                <div class="io-section send-section">
                    <div class="io-header">
                        <span class="io-title">发送区</span>
                        <el-radio-group v-model="sendType" size="small"><el-radio label="HEX">HEX</el-radio><el-radio
                                label="ASCII">ASCII</el-radio></el-radio-group>
                    </div>

                    <div class="editor-wrapper">
                        <Toolbar class="simple-toolbar" :editor="editorRef" :defaultConfig="toolbarConfig"
                            mode="default" />
                        <Editor class="editor-content" v-model="editorHtml" :defaultConfig="editorConfig" mode="default"
                            @onCreated="handleCreated" @onPaste="handlePaste" />
                    </div>

                    <div class="send-action-bar">
                        <div class="action-left">
                            <el-button type="primary" size="small" @click="sendDataHandle">发送</el-button>
                            <el-button type="warning" size="small" :loading="isTiming" @click="handleScheduleSend">
                                {{ isTiming ? `定时中 (${countdown}s)` : '定时发送' }}
                            </el-button>
                        </div>
                        <div class="send-right">
                            <span>间隔 (ms)</span>
                            <el-input size="small" v-model="interval" type="number" style="width: 80px; margin: 0 10px;"
                                :disabled="isTiming" />
                            <span style="color:#909399; font-size: 12px;">空闲</span>
                        </div>
                    </div>
                </div>

                <!-- 🌟 接收记录：放大区域 -->
                <div class="io-section record-section">
                    <div class="io-header">
                        <span class="io-title">接收记录</span>
                        <el-button size="small" type="primary" style="margin-left: 15px;"
                            @click="configStore.receiveRecordList = []">清空记录</el-button>
                    </div>
                    <div class="io-box record-box">
                        <el-table :data="configStore.receiveRecordList" height="100%" size="small" stripe border>
                            <el-table-column prop="time" label="时间" width="100" align="center" />
                            <el-table-column prop="type" label="类型" width="80" align="center">
                                <template #default="scope">
                                    <el-tag size="small" :type="scope.row.type === 'HEX' ? 'info' : 'success'"
                                        effect="plain">{{ scope.row.type }}</el-tag>
                                </template>
                            </el-table-column>
                            <el-table-column prop="content" label="内容" show-overflow-tooltip />
                        </el-table>
                    </div>
                </div>
            </div>

            <!-- ================= 右侧：日志(表格) + 信号回放 + 底部按钮 ================= -->
            <div class="ops-right-panel">
                <!-- 日志查询 -->
                <div class="panel log-panel">
                    <div class="log-panel-header"><span>📝 日志查询</span></div>

                    <div class="log-toolbar">
                        <el-date-picker v-model="timeRange" type="datetimerange" range-separator="至"
                            start-placeholder="开始" end-placeholder="结束" size="small" class="toolbar-date-picker" />
                        <el-select v-model="filterLevel" size="small" placeholder="级别" clearable class="toolbar-select">
                            <el-option label="全部" value="" /><el-option label="INFO" value="INFO" /><el-option
                                label="WARN" value="WARN" /><el-option label="ERROR" value="ERROR" />
                        </el-select>
                        <el-input v-model="searchKeyword" size="small" placeholder="搜索..." clearable
                            class="toolbar-input" />
                        <el-button size="small" type="primary" @click="fetchLogs">查询</el-button>
                    </div>

                    <div class="log-table-wrapper">
                        <el-table :data="paginatedLogs" height="100%" size="small" stripe border>
                            <el-table-column prop="time" label="时间" min-width="140" align="center" />
                            <el-table-column prop="level" label="级别" width="80" align="center">
                                <template #default="scope"><span class="log-level"
                                        :class="scope.row.level.toLowerCase()">{{ scope.row.level }}</span></template>
                            </el-table-column>
                            <el-table-column prop="desc" label="内容" min-width="120" show-overflow-tooltip />
                        </el-table>
                    </div>

                    <div class="log-pagination">
                        <el-pagination v-model:current-page="logCurrentPage" v-model:page-size="logPageSize"
                            :page-sizes="[5, 10, 20]" layout="total, prev, pager, next" :total="filteredLogs.length"
                            size="small" />
                    </div>
                </div>

                <!-- 信号回放区 -->
                <div class="panel replay-panel" style="flex: none; margin-top: 15px; padding: 15px;">
                    <div style="font-weight:bold; margin-bottom: 15px; color: var(--text-main);">空中信号回放</div>
                    <el-form label-width="100px" label-position="left" size="small">
                        <el-form-item label="本地文件">
                            <div style="display: flex; width: 100%; gap: 10px;"><el-input placeholder="选择文件" readonly
                                    style="flex: 1;" /><el-button type="primary">选择</el-button></div>
                        </el-form-item>
                        <el-form-item label="指定发送时间"><el-date-picker v-model="sendTime" type="datetime"
                                placeholder="选择时间" style="width: 100%;" /></el-form-item>
                        <el-form-item label="重放模式"><el-select v-model="replayMode" style="width: 100%;"><el-option
                                    label="普通重放" value="normal" /><el-option label="循环重放"
                                    value="loop" /></el-select></el-form-item>
                    </el-form>
                    <div class="replay-tip">选择文件后即可开始重放，重放操作会按当前配置和文件内容执行。</div>
                    <div class="replay-actions"><el-button type="primary"
                            @click="handleReplay">开始回放</el-button><el-button @click="visible = false">取消</el-button>
                    </div>
                </div>

                <div class="bottom-action-buttons">
                    <el-button type="primary" plain class="action-btn-large" @click="emit('sweep')">📡 信道扫频</el-button>
                    <el-button type="success" plain class="action-btn-large" @click="emit('open-rxtx')">💾
                        收端数据存放</el-button>
                </div>
            </div>
        </div>
    </el-drawer>
</template>

<script setup>
import { ref, computed, shallowRef, onBeforeUnmount, onMounted, onUnmounted } from 'vue'
import { ElMessage } from 'element-plus'
import '@wangeditor/editor/dist/css/style.css'
import { Editor, Toolbar } from '@wangeditor/editor-for-vue'
import dayjs from 'dayjs'
import { useConfigStore } from '@/store/config'

const configStore = useConfigStore()
const visible = defineModel({ type: Boolean, default: false })
const emit = defineEmits(['open-rxtx', 'sweep'])

// 左侧状态
const ipAddress = ref('192.168.1.253:5001')
const receiveType = ref('HEX')
const sendType = ref('HEX')
const interval = ref(1000)



onUnmounted(() => {

    clearInterval(countdownTimer)
    if (editorRef.value) editorRef.value.destroy()
})

// ================= 定时发送逻辑 =================
const isTiming = ref(false)
const countdown = ref(0)
let countdownTimer = null

const handleScheduleSend = () => {
    if (isTiming.value) {
        cancelSchedule()
        ElMessage.warning('已取消定时发送')
        return
    }
    if (!editorRef.value.getText().trim()) return ElMessage.warning('请输入要发送的内容')
    const ms = Number(interval.value)
    if (!ms || ms <= 0) {
        sendDataHandle()
        return
    }
    isTiming.value = true
    countdown.value = Math.ceil(ms / 1000)
    countdownTimer = setInterval(() => {
        countdown.value -= 1
        if (countdown.value <= 0) {
            clearInterval(countdownTimer)
            isTiming.value = false
            sendDataHandle()
        }
    }, 1000)
}

const cancelSchedule = () => {
    clearInterval(countdownTimer)
    isTiming.value = false
    countdown.value = 0
}

const sendDataHandle = () => {
    if (!editorRef.value.getText().trim()) return ElMessage.warning('请输入要发送的内容')
    ElMessage.success('数据发送成功')
    // 你也可以在这里把发送的数据推入到某个列表中
}

// ================= WangEditor 极简配置 =================
const editorRef = shallowRef()
const editorHtml = ref('<p><br></p>')
const toolbarConfig = { toolbarKeys: ['bold', 'italic', 'underline', '|', 'insertLink', 'uploadImage', '|', 'undo', 'redo'] }
const editorConfig = {
    placeholder: '请输入要发送的报文内容...',
    MENU_CONF: {
        uploadImage: {
            customUpload(file, insertFn) {
                const reader = new FileReader()
                reader.onload = (e) => insertFn(e.target.result, file.name, e.target.result)
                reader.readAsDataURL(file)
            }
        }
    }
}
const handleCreated = (editor) => { editorRef.value = editor }

const handlePaste = (editor, event) => {
    const clipboardData = event.clipboardData || window.clipboardData
    if (!clipboardData) return
    if (clipboardData.files && clipboardData.files.length > 0) {
        const file = clipboardData.files[0]
        if (file.type.includes('image')) {
            event.preventDefault()
            const reader = new FileReader()
            reader.onload = (e) => editor.dangerouslyInsertHtml(`<img src="${e.target.result}" style="max-width:100%;" />`)
            reader.readAsDataURL(file)
            return
        }
    }
    if (clipboardData.items && clipboardData.items.length > 0) {
        for (let i = 0; i < clipboardData.items.length; i++) {
            if (clipboardData.items[i].type.indexOf('image') !== -1) {
                const file = clipboardData.items[i].getAsFile()
                event.preventDefault()
                const reader = new FileReader()
                reader.onload = (e) => editor.dangerouslyInsertHtml(`<img src="${e.target.result}" style="max-width:100%;" />`)
                reader.readAsDataURL(file)
                break
            }
        }
    }
}

// ================= 日志数据 =================
const sysLogs = ref(Array.from({ length: 35 }).map((_, i) => {
    const levels = ['INFO', 'WARN', 'ERROR']
    const level = levels[Math.floor(Math.random() * levels.length)]
    const time = dayjs().subtract(Math.random() * 48, 'hour').format('YYYY-MM-DD HH:mm:ss')
    return { time, level, desc: `系统自动生成测试日志 [${i + 1}] - 模块 ${Math.floor(Math.random() * 5) + 1}` }
}).sort((a, b) => dayjs(b.time).valueOf() - dayjs(a.time).valueOf()))

const timeRange = ref([])
const filterLevel = ref('')
const searchKeyword = ref('')
const logCurrentPage = ref(1)
const logPageSize = ref(10)

const filteredLogs = computed(() => {
    return sysLogs.value.filter(log => {
        const matchLevel = filterLevel.value ? log.level === filterLevel.value : true
        const matchKeyword = log.desc.includes(searchKeyword.value)
        let matchTime = true
        if (timeRange.value && timeRange.value.length === 2) {
            const logTime = dayjs(log.time).valueOf()
            const start = dayjs(timeRange.value[0]).valueOf()
            const end = dayjs(timeRange.value[1]).valueOf()
            matchTime = logTime >= start && logTime <= end
        }
        return matchLevel && matchKeyword && matchTime
    })
})

const paginatedLogs = computed(() => {
    const start = (logCurrentPage.value - 1) * logPageSize.value
    return filteredLogs.value.slice(start, start + logPageSize.value)
})

const fetchLogs = () => {
    logCurrentPage.value = 1
    ElMessage.success(`共找到 ${filteredLogs.value.length} 条日志`)
}

// ================= 信号回放 =================
const sendTime = ref('')
const replayMode = ref('normal')
const handleReplay = () => {
    if (!sendTime.value) return ElMessage.warning('请选择指定的发送时间')
    ElMessage.success(`已在 ${sendTime.value.toLocaleString()} 安排信号回放`)
}
</script>

<style scoped>
/* 布局基础 */
.ops-drawer :deep(.el-drawer__body) {
    padding: 0;
    background: var(--bg-main);
}

.ops-layout {
    display: flex;
    height: 100vh;
    padding: 15px;
    gap: 15px;
}

/* 左侧面板 */
.ops-left-panel {
    flex: 0 0 58%;
    background: var(--panel-bg);
    display: flex;
    flex-direction: column;
    border: 1px solid var(--border-color);
    border-radius: 4px;
    overflow: hidden;
}

.ops-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 10px 15px;
    border-bottom: 1px solid var(--border-color);
}

.ops-header .title {
    font-size: 14px;
    font-weight: bold;
    color: var(--text-main);
}

.connection {
    display: flex;
    align-items: center;
}

.data-info {
    padding: 8px 15px;
    font-size: 12px;
    color: var(--text-sub);
    border-bottom: 1px solid var(--border-color);
    display: flex;
    gap: 15px;
}

/* Flex 高度重新分配 */
.io-section {
    display: flex;
    flex-direction: column;
    padding: 10px 15px;
    border-bottom: 1px solid var(--border-color);
}

.receive-section {
    flex: 2.5;
    min-height: 0;
}

/* 接收区最大 */
.send-section {
    flex: 2;
    min-height: 0;
}

/* 发送区适中 */
.record-section {
    flex: 1.5;
    min-height: 0;
}

/* 接收记录稍微放大 */

.io-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 8px;
}

.io-title {
    font-weight: bold;
    font-size: 13px;
    color: var(--text-main);
}

/* 通用方框样式 */
.io-box {
    flex: 1;
    background: var(--input-bg);
    border: 1px solid var(--border-color);
    border-radius: 4px;
    overflow: hidden;
    /* 统一改成滚动内部 */
    display: flex;
    flex-direction: column;
}

/* 🌟 实时数据展示区样式 */
.receive-data-box {
    padding: 10px;
    overflow-y: auto;
}

.empty-text {
    display: flex;
    justify-content: center;
    align-items: center;
    height: 100%;
    color: var(--text-sub);
    font-size: 12px;
}

.data-row {
    display: flex;
    gap: 15px;
    font-family: monospace;
    font-size: 13px;
    padding: 4px 0;
    border-bottom: 1px dashed rgba(255, 255, 255, 0.05);
}

.data-time {
    color: var(--text-muted);
    flex-shrink: 0;
}

.data-content {
    color: var(--brand-color);
    word-break: break-all;
}

.data-content.ascii {
    color: #67c23a;
    /* ASCII 用绿色区分 */
}

/* 🌟 接收记录表格样式 */
.record-box {
    background: transparent;
    border: none;
    /* 让表格自己撑开 */
}

.record-box :deep(.el-table) {
    --el-table-border-color: var(--border-color);
}

/* 富文本高度限制 */
.editor-wrapper {
    flex: 1;
    display: flex;
    flex-direction: column;
    border: 1px solid var(--border-color);
    border-radius: 4px;
    background: var(--input-bg);
    overflow: hidden;
    margin-bottom: 10px;
    min-height: 0;
}

.simple-toolbar {
    border-bottom: 1px solid var(--border-color) !important;
    background-color: var(--bg-color) !important;
    flex-shrink: 0;
    /* padding: 2px 10px !important; */
}

.editor-content {
    flex: 1;
    overflow-y: auto;
    background-color: var(--input-bg);
}

:deep(.w-e-text-container) {
    background-color: transparent !important;
    color: var(--text-main) !important;
    height: 100% !important;
}

:deep(.w-e-text-container [data-slate-editor]) {
    min-height: 100% !important;
    color: var(--text-main) !important;
}

:deep(.w-e-text-placeholder) {
    color: var(--text-muted) !important;
    font-style: normal !important;
}

:deep(.w-e-text-container p) {
    color: var(--text-main) !important;
}

:global(.dark-theme .w-e-toolbar .w-e-bar-item button svg) {
    fill: var(--text-main) !important;
}

:global(.dark-theme .w-e-toolbar .w-e-bar-item button:hover) {
    background-color: var(--border-color) !important;
}

.send-action-bar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-top: 5px;
}

.action-left {
    display: flex;
    gap: 10px;
}

.send-right {
    display: flex;
    align-items: center;
    font-size: 12px;
    color: var(--text-sub);
    gap: 10px;
}

/* ================= 右侧面板 ================= */
.ops-right-panel {
    flex: 1;
    display: flex;
    flex-direction: column;
    overflow: hidden;
}

.log-panel {
    flex: 1;
    display: flex;
    flex-direction: column;
    background: var(--panel-bg);
    border: 1px solid var(--border-color);
    border-radius: 4px;
    min-height: 0;
}

.log-panel-header {
    padding: 10px 15px;
    font-weight: bold;
    color: var(--text-main);
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-header-bg);
}

.log-toolbar {
    display: flex;
    align-items: center;
    padding: 10px 15px;
    gap: 8px;
    flex-wrap: wrap;
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-bg);
}

.toolbar-date-picker {
    width: 240px;
}

.toolbar-select {
    width: 80px;
}

.toolbar-input {
    width: 120px;
}

.log-table-wrapper {
    flex: 1;
    overflow: hidden;
    padding: 0;
}

.log-level {
    font-weight: bold;
    font-size: 12px;
}

.log-level.warn {
    color: #E6A23C;
}

.log-level.info {
    color: var(--brand-color);
}

.log-level.error {
    color: #F56C6C;
}

.log-pagination {
    padding: 8px 15px;
    border-top: 1px solid var(--border-color);
    display: flex;
    justify-content: flex-end;
    background: var(--panel-bg);
}

.replay-panel :deep(.el-form-item) {
    margin-bottom: 15px;
}

.replay-tip {
    background: var(--input-bg);
    color: var(--text-sub);
    padding: 8px 12px;
    border-radius: 4px;
    font-size: 12px;
    margin: 10px 0;
    border: 1px solid var(--border-color);
}

.replay-actions {
    display: flex;
    justify-content: flex-end;
    gap: 10px;
    margin-top: 15px;
}

.bottom-action-buttons {
    display: flex;
    gap: 15px;
    margin-top: 15px;
}

.action-btn-large {
    flex: 1;
    height: 40px;
    font-size: 14px;
    font-weight: bold;
    border-radius: 4px;
}
</style>