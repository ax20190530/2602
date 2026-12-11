<template>
    <el-dialog v-model="visible" width="880px" align-center class="api-check-dialog" :show-close="false">
        <template #header>
            <div class="ac-head">
                <div class="ac-title">
                    <span class="ac-dot"></span>
                    接口自检 · 显控后台
                </div>
                <div class="ac-head-right">
                    <span class="ac-base" :title="baseUrl">{{ baseUrl }}</span>
                    <button type="button" class="ac-close" @click="visible = false">
                        <el-icon><Close /></el-icon>
                    </button>
                </div>
            </div>
        </template>

        <div class="ac-toolbar">
            <div class="ac-summary">
                <span class="ac-chip is-ok">成功 {{ result.ok }}</span>
                <span class="ac-chip is-fail">失败 {{ result.fail }}</span>
                <span class="ac-chip">跳过 {{ result.skipped }}</span>
                <span class="ac-chip is-muted">
                    耗时 {{ result.finishedAt ? result.finishedAt - result.startedAt : 0 }}ms
                </span>
            </div>
            <div class="ac-actions">
                <el-switch v-model="includeWrites" size="small" active-text="含下发类" inline-prompt
                    style="--el-switch-on-color: var(--status-warning)" />
                <el-button size="small" type="primary" :loading="running" @click="start">重新检测</el-button>
            </div>
        </div>

        <el-table :data="result.rows" size="small" height="380" border stripe class="ac-table">
            <el-table-column type="expand">
                <template #default="{ row }">
                    <pre class="ac-json">{{ pretty(row.data) }}</pre>
                </template>
            </el-table-column>
            <el-table-column label="状态" width="82" align="center">
                <template #default="{ row }">
                    <span class="ac-status" :class="`is-${row.status}`">{{ STATUS_TEXT[row.status] }}</span>
                </template>
            </el-table-column>
            <el-table-column prop="name" label="接口" width="130" show-overflow-tooltip />
            <el-table-column label="方法" width="72" align="center">
                <template #default="{ row }">
                    <span class="ac-method" :class="`is-${row.method.toLowerCase()}`">{{ row.method }}</span>
                </template>
            </el-table-column>
            <el-table-column prop="path" label="路径" width="150" show-overflow-tooltip />
            <el-table-column label="耗时" width="72" align="right">
                <template #default="{ row }">{{ row.durationMs }}ms</template>
            </el-table-column>
            <el-table-column label="返回摘要 / 错误" min-width="220" show-overflow-tooltip>
                <template #default="{ row }">
                    <span v-if="row.status === 'fail'" class="ac-error">{{ row.error }}</span>
                    <span v-else class="ac-ok">{{ row.summary }}</span>
                </template>
            </el-table-column>
        </el-table>

        <template #footer>
            <div class="ac-footer">
                <span class="ac-hint">下发类接口会真实发往电台，请确认链路状态后再开启</span>
                <el-button size="small" @click="visible = false">关闭</el-button>
            </div>
        </template>
    </el-dialog>
</template>

<script setup>
import { computed, ref, watch } from 'vue'
import { Close } from '@element-plus/icons-vue'
import { apiConfig } from '@/api/config'
import { runSelfTest } from '@/api/selftest'

const props = defineProps({
    modelValue: { type: Boolean, default: false },
})
const emit = defineEmits(['update:modelValue'])

const STATUS_TEXT = { ok: '正常', fail: '失败', skipped: '跳过' }

const visible = computed({
    get: () => props.modelValue,
    set: (value) => emit('update:modelValue', value),
})

const baseUrl = ref(apiConfig.apiBaseUrl)
const running = ref(false)
const includeWrites = ref(false)
const result = ref({
    baseUrl: apiConfig.apiBaseUrl,
    startedAt: 0,
    finishedAt: 0,
    rows: [],
    ok: 0,
    fail: 0,
    skipped: 0,
})

function pretty(data) {
    if (data === null || data === undefined) return 'null'
    try {
        return JSON.stringify(data, null, 2)
    } catch {
        return String(data)
    }
}

async function start() {
    if (running.value) return
    running.value = true
    baseUrl.value = apiConfig.apiBaseUrl
    result.value = {
        baseUrl: apiConfig.apiBaseUrl,
        startedAt: 0,
        finishedAt: 0,
        rows: [],
        ok: 0,
        fail: 0,
        skipped: 0,
    }
    try {
        result.value = await runSelfTest({ includeWrites: includeWrites.value })
    } finally {
        running.value = false
    }
}

watch(visible, (open) => {
    if (open && result.value.rows.length === 0) start()
})
</script>

<style scoped>
.ac-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
}

.ac-title {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    color: var(--text-main);
    font-size: 15px;
    font-weight: 700;
    letter-spacing: 0.04em;
}

.ac-dot {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: var(--status-success);
    box-shadow: 0 0 8px var(--status-success);
}

.ac-head-right {
    display: inline-flex;
    align-items: center;
    gap: 12px;
}

.ac-base {
    max-width: 360px;
    padding: 2px 8px;
    overflow: hidden;
    border: 1px solid var(--border-soft);
    border-radius: var(--radius-sm);
    background: var(--input-bg);
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 11px;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.ac-close {
    display: grid;
    width: 26px;
    height: 26px;
    border: 1px solid var(--border-soft);
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--text-sub);
    cursor: pointer;
    place-items: center;
    transition: color 0.16s ease, border-color 0.16s ease;
}

.ac-close:hover {
    border-color: var(--status-danger);
    color: var(--status-danger);
}

.ac-toolbar {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    margin-bottom: 10px;
}

.ac-summary {
    display: flex;
    align-items: center;
    gap: 8px;
}

.ac-chip {
    padding: 2px 9px;
    border: 1px solid var(--border-soft);
    border-radius: 999px;
    background: var(--input-bg);
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 11px;
}

.ac-chip.is-ok {
    border-color: color-mix(in srgb, var(--status-success) 45%, transparent);
    color: var(--status-success);
}

.ac-chip.is-fail {
    border-color: color-mix(in srgb, var(--status-danger) 45%, transparent);
    color: var(--status-danger);
}

.ac-chip.is-muted {
    color: var(--text-muted);
}

.ac-actions {
    display: inline-flex;
    align-items: center;
    gap: 12px;
}

.ac-status {
    font-size: 11px;
    font-weight: 600;
}

.ac-status.is-ok {
    color: var(--status-success);
}

.ac-status.is-fail {
    color: var(--status-danger);
}

.ac-status.is-skipped {
    color: var(--text-muted);
}

.ac-method {
    font-family: var(--font-mono);
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 0.06em;
}

.ac-method.is-get {
    color: var(--brand-color);
}

.ac-method.is-post {
    color: var(--status-warning);
}

.ac-ok {
    color: var(--text-main);
}

.ac-error {
    color: var(--status-danger);
}

.ac-json {
    max-height: 220px;
    margin: 0;
    padding: 10px 12px;
    overflow: auto;
    border-radius: var(--radius-sm);
    background: var(--input-bg);
    color: var(--text-sub);
    font-family: var(--font-mono);
    font-size: 11px;
    line-height: 1.6;
    white-space: pre-wrap;
    word-break: break-all;
}

.ac-footer {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
}

.ac-hint {
    color: var(--text-muted);
    font-size: 11px;
}

:deep(.el-dialog__body) {
    padding: 4px 0 0;
}
</style>
