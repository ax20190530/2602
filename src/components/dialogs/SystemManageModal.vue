<template>
    <el-dialog v-model="visible" title="⚙ 系统管理 - 通信配置" width="550px" :close-on-click-modal="true" draggable="true"
        class="system-manage-dialog">
        <div class="manage-layout">
            <div class="left-config">
                <el-form label-width="auto">
                    <el-form-item label="工作波形">
                        <div class="waveform-groups">
                            <el-radio-group v-model="editForm.waveBase" size="small">
                                <el-radio-button label="数据模式" />
                                <el-radio-button label="增强型数据模式" />
                            </el-radio-group>
                            <el-radio-group v-model="editForm.waveFreq" size="small">
                                <el-radio-button label="定频" />
                                <el-radio-button label="跳频" />
                            </el-radio-group>
                            <el-radio-group v-model="editForm.waveEnc" size="small">
                                <el-radio-button label="明文" />
                                <el-radio-button label="密文" />
                            </el-radio-group>
                        </div>
                    </el-form-item>
                    <el-form-item label="报文类型">
                        <el-radio-group v-model="editForm.messageType" size="small">
                            <el-radio-button label="数据" />
                            <el-radio-button label="话音" />
                        </el-radio-group>
                    </el-form-item>
                    <el-form-item label="数据速率">
                        <div class="rate-stepper">
                            <el-button size="small" :disabled="editForm.messageType === '话音'"
                                @click="stepRate(-1)">-</el-button>
                            <span class="rate-value">{{ editForm.dataRate }} bps</span>
                            <el-button size="small" :disabled="editForm.messageType === '话音'"
                                @click="stepRate(1)">+</el-button>
                        </div>
                    </el-form-item>
                    <el-form-item label="电台版本">
                        <el-radio-group v-model="editForm.version" size="small">
                            <el-radio-button label="出口版" />
                            <el-radio-button label="本土版" />
                        </el-radio-group>
                    </el-form-item>
                    <el-form-item label="FSK移频宽度">
                        <el-radio-group v-model="editForm.fskWidth" size="small">
                            <el-radio-button label="±5K" />
                            <el-radio-button label="±10K" />
                        </el-radio-group>
                    </el-form-item>
                    <el-form-item label="入网模式">
                        <el-radio-group v-model="editForm.networkMode" size="small">
                            <el-radio-button label="在网" />
                            <el-radio-button label="迟网" />
                        </el-radio-group>
                    </el-form-item>
                    <el-form-item label="信道">
                        <el-radio-group v-model="editForm.activeChannel" size="small">
                            <el-radio-button v-for="i in [0,1,2,3,4,5,6,7]" :key="i" :label="`${i}`" :value="`${i}`" />
                        </el-radio-group>
                    </el-form-item>
                    <el-form-item label="网络ID"> <el-input v-model="editForm.networkId" placeholder="0–999"
                            size="small" style="width: 200px;" /></el-form-item>
                </el-form>
            </div>
        </div>
        <template #footer>
            <div class="footer-actions">
                <el-button @click="visible = false">取消</el-button>
                <el-button type="primary" @click="handleSave">保存配置</el-button>
            </div>
        </template>
    </el-dialog>
</template>

<script setup>
import { reactive, watch } from 'vue'
import { ElMessage } from 'element-plus'
import { useConfigStore } from '@/store/config.js'
import { toErrorMessage } from '@/api/http'

const visible = defineModel({ type: Boolean, default: false })
const store = useConfigStore()

// 数据速率选项列表
const rateOptions = [600, 1200, 2400, 4800, 9600, 16000]

// 临时表单数据
const editForm = reactive({
    waveBase: '数据模式',
    waveFreq: '定频',
    waveEnc: '密文',
    messageType: '数据',
    dataRate: 2400,
    version: '出口版',
    fskWidth: '±5K',
    networkMode: '迟网',
    activeChannel: '1',
    // 隐藏的其他字段
    networkId: '0',
    freqSet: '未选择'
})

// 把 store 中的配置回显到表单
function syncFormFromStore() {
    // 组合工作波形回显
    const wf = store.configData.waveform || '数据模式-定频-密文'
    const parts = wf.split('-')
    if (parts.length === 3) {
        editForm.waveBase = ({ SDM: '数据模式', EDM: '增强型数据模式' })[parts[0]] || parts[0]
        editForm.waveFreq = parts[1]
        editForm.waveEnc = parts[2]
    }

    // 其他字段回显
    editForm.messageType = store.configData.messageType || '数据'
    editForm.dataRate = parseInt(store.configData.dataRate) || 2400
    editForm.version = store.configData.version || '出口版'
    editForm.fskWidth = store.configData.fskWidth || '±5K'
    editForm.networkMode = store.configData.networkMode || '迟网'
    editForm.activeChannel = store.configData.activeChannel || '1'
    editForm.networkId = store.configData.networkId || '0'
}

// 监听弹窗打开，从后端拉取最新配置后回显
watch(visible, async (val) => {
    if (!val) return
    try {
        await store.loadWorkConfig()
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '工作配置加载失败'))
    }
    syncFormFromStore()
})

// 数据速率加减逻辑
const stepRate = (direction) => {
    const currentIndex = rateOptions.indexOf(editForm.dataRate)
    if (currentIndex === -1) return

    const nextIndex = currentIndex + direction
    if (nextIndex >= 0 && nextIndex < rateOptions.length) {
        editForm.dataRate = rateOptions[nextIndex]
    }
}

// 保存配置：PUT /config/work
const handleSave = async () => {
    // 将拆分的波形字段拼合回去
    const finalWaveform = `${editForm.waveBase}-${editForm.waveFreq}-${editForm.waveEnc}`

    const patch = {
        waveform: finalWaveform,
        messageType: editForm.messageType,
        dataRate: `${editForm.dataRate} bps`,
        version: editForm.version,
        fskWidth: editForm.fskWidth,
        networkMode: editForm.networkMode,
        activeChannel: editForm.activeChannel,
        networkId: editForm.networkId
    }
    if (!/^[0-9]{1,3}$/.test(patch.networkId.trim())) return ElMessage.warning("网络 ID 须为 0–999 的数字")

    try {
        await store.saveWorkConfig(patch)
        visible.value = false
        ElMessage.info('参数已保存，等待本站收发程序确认')
    } catch (error) {
        ElMessage.error(toErrorMessage(error, '参数配置保存失败'))
    }
}
</script>

<style scoped>
/* 弹窗整体布局 */
.manage-layout {
    display: flex;
    gap: 20px;
}

/* ================= 左侧配置区 ================= */
.left-config {
    flex: 1;
    background: var(--card-bg-color);
    border: 1px solid var(--border-color);
    border-radius: 6px;
    padding: 20px;
}

.config-item {
    margin-bottom: 20px;
}

.config-label {
    font-size: 13px;
    color: var(--text-sub);
    margin-bottom: 8px;
    font-weight: 500;
}

.waveform-groups {
    display: flex;
    flex-direction: column;
    gap: 8px;
}

/* 数据速率加减器 */
.rate-stepper {
    display: flex;
    align-items: center;
    gap: 15px;
}

.rate-value {
    font-family: monospace;
    font-size: 16px;
    font-weight: bold;
    color: var(--text-main);
    min-width: 80px;
    text-align: center;
}

/* 底部按钮区 */
.footer-actions {
    display: flex;
    justify-content: flex-end;
    gap: 10px;
}

/* 暗黑模式下的单选按钮组适配 */
:deep(.el-radio-button__inner) {
    background-color: var(--input-bg);
    border-color: var(--border-color);
    color: var(--text-sub);
}

:deep(.el-radio-button__original-radio:checked + .el-radio-button__inner) {
    background-color: var(--brand-color);
    border-color: var(--brand-color);
    color: var(--text-on-brand);
}

</style>