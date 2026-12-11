<template>
    <div class="panel stat-panel">
        <!-- 头部区域 (保持原样) -->
        <div class="panel-header custom-stat-header">
            <div class="header-left">
                <div class="title-block">📊 统计信息</div>
            </div>

            <div class="header-right">
                <span class="period-label">统计周期:</span>
                <el-radio-group v-model="period" size="small" class="custom-period-group">
                    <el-radio-button value="half_hour">半小时</el-radio-button>
                    <el-radio-button value="hour">1小时</el-radio-button>
                    <el-radio-button value="day">24小时</el-radio-button>
                </el-radio-group>
                <el-button size="small" class="more-btn" :loading="loading" @click="load">刷新</el-button>
            </div>
        </div>

        <!-- 表格区域 -->
        <div class="table-wrapper">
            <el-table v-loading="loading" :data="statData" height="100%" size="small" stripe border
                :empty-text="errorText || '暂无统计数据'"
                :header-cell-style="headerStyle" :cell-style="cellStyle">
                <!-- 数据结构：流量统计(收/发)、方向、大小、时间 -->
                <el-table-column prop="name" label="流量统计" align="center" min-width="120" />
                <el-table-column prop="direction" label="方向" align="center" min-width="100" />
                <el-table-column prop="size" label="大小" align="center" min-width="100" />
                <el-table-column prop="time" label="时间" align="center" min-width="150" />
            </el-table>
        </div>
    </div>
</template>

<script setup>
import { onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { getStatsOverview } from '@/api/stats'
import { toErrorMessage } from '@/api/http'

const period = ref('half_hour')
const statData = ref([])
const loading = ref(false)
const errorText = ref('')

let refreshTimer = null
let requestId = 0

// 拉取后端统计：表格 10 行由数据库按周期聚合
async function load() {
    const current = ++requestId
    loading.value = true
    try {
        const data = await getStatsOverview(period.value)
        if (current !== requestId) return
        statData.value = (data?.traffic || []).map(row => ({
            name: row.name,
            direction: row.direction,
            size: row.size,
            time: row.time,
        }))
        errorText.value = ''
    } catch (error) {
        if (current !== requestId) return
        statData.value = []
        errorText.value = toErrorMessage(error, '统计数据加载失败')
    } finally {
        if (current === requestId) loading.value = false
    }
}

watch(period, load)
onMounted(() => {
    load()
    refreshTimer = setInterval(load, 30000)
})
onBeforeUnmount(() => {
    clearInterval(refreshTimer)
    refreshTimer = null
    requestId += 1
})

// 提取表头和单元格样式，防止代码过长
const headerStyle = {
    background: 'var(--table-header-bg)',
    color: 'var(--text-main)',
    fontWeight: 'bold',
    borderColor: 'var(--border-soft)',
    padding: '8px 0'
}

const cellStyle = {
    borderColor: 'var(--border-soft)',
    color: 'var(--text-sub)'
}
</script>

<style scoped>
.stat-panel {
    flex: 1;
    min-height: 250px;
    display: flex;
    flex-direction: column;
    border: 1px solid var(--border-color);
}

/* ================= 头部样式定制 (保持不变) ================= */
.custom-stat-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 0;
    background-color: var(--panel-header-bg);
    height: 40px;
}

.header-left {
    height: 100%;
    display: flex;
}

.title-block {
    color: var(--panel-header-text);
    font-size: 16px;
    font-weight: bold;
    padding: 0 15px 0 18px;
    display: flex;
    align-items: center;
    height: 100%;
}

.header-right {
    display: flex;
    align-items: center;
    padding-right: 15px;
    gap: 12px;
}

.period-label {
    font-size: 13px;
    color: var(--panel-header-text);
    font-weight: normal;
}

.custom-period-group :deep(.el-radio-button__inner) {
    padding: 5px 12px;
    border-color: var(--border-color);
    background-color: var(--bg-color);
    color: var(--text-main);
    box-shadow: none !important;
}

.custom-period-group :deep(.el-radio-button__original-radio:checked + .el-radio-button__inner) {
    background-color: var(--bg-color);
    color: var(--text-main);
    border-color: var(--border-color);
}

.more-btn {
    background-color: var(--bg-color);
    border: 1px solid var(--border-color);
    color: var(--text-main);
}

.more-btn:hover {
    color: var(--text-main);
    border-color: var(--border-color);
    background-color: var(--bg-color);
}

/* ================= 表格样式定制 ================= */
.table-wrapper {
    flex: 1;
    width: 100%;
    overflow: hidden;
    padding: 0;
}
</style>