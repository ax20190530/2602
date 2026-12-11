<template>
    <el-dialog v-model="visible" title="📊 统计信息" width="900px" top="8vh" class="stat-dialog" draggable>
        <div class="stat-dialog-body">
            <StatTable />
        </div>
        <template #footer>
            <div class="stat-dialog-footer">
                <el-button type="primary" @click="visible = false">关闭</el-button>
            </div>
        </template>
    </el-dialog>
</template>

<script setup>
import StatTable from '../panels/StatTable.vue'

const visible = defineModel({ type: Boolean, default: false })
</script>

<style scoped>
.stat-dialog-body {
    display: flex;
    height: 440px;
    min-height: 0;
}

.stat-dialog-body :deep(.stat-panel) {
    min-height: 0;
}

/* 弹框已提供标题，内部仅保留统计周期控制，避免标题重复 */
.stat-dialog-body :deep(.custom-stat-header) {
    justify-content: flex-end;
}

.stat-dialog-body :deep(.title-block) {
    display: none;
}

.stat-dialog-footer {
    display: flex;
    justify-content: flex-end;
}
</style>
