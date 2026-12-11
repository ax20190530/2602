<template>
    <el-dialog v-model="visible" title="💾 收端数据存放设置" width="540px" :close-on-click-modal="true" class="rxtx-dialog" draggable>
        <div class="dialog-body">

            <!-- 1. 保存路径 -->
            <div class="path-section">
                <div class="section-label">接收保存路径</div>
                <div class="path-input-group">
                    <el-input v-model="savePath" placeholder="请选择接收数据的保存目录" readonly class="path-input">
                        <template #prefix><el-icon>
                                <FolderOpened />
                            </el-icon></template>
                    </el-input>
                    <el-button type="primary" @click="mockSelectPath">选择路径</el-button>
                </div>
            </div>

            <!-- 2. 文件格式 (重构为精美的卡片选择器) -->
            <div class="format-section">
                <div class="section-label">文件保存格式</div>
                <div class="format-grid">
                    <div v-for="item in formatOptions" :key="item.value" class="format-card"
                        :class="{ 'is-active': fileFormat === item.value }" @click="fileFormat = item.value">
                        <el-icon class="format-icon" :size="24">
                            <component :is="item.icon" />
                        </el-icon>
                        <span class="format-name">{{ item.label }}</span>
                        <el-icon v-if="fileFormat === item.value" class="check-icon" :size="14">
                            <CircleCheckFilled />
                        </el-icon>
                    </div>
                </div>
            </div>
        </div>

        <template #footer>
            <div class="dialog-footer">
                <el-button @click="visible = false">取消</el-button>
                <el-button type="primary" @click="handleStartSave">开始存放</el-button>
            </div>
        </template>
    </el-dialog>
</template>

<script setup>
import { ref, watch } from 'vue'
import { ElMessage } from 'element-plus'
import { FolderOpened, Picture, Document, VideoCamera, DocumentCopy, Grid, CircleCheckFilled } from '@element-plus/icons-vue'

const visible = defineModel({ type: Boolean, default: false })

const savePath = ref('')
const fileFormat = ref('txt')

// 格式选项配置
const formatOptions = [
    { label: 'JPG 图片', value: 'jpg', icon: Picture },
    { label: 'TXT 文本', value: 'txt', icon: Document },
    { label: '视频 (MP4)', value: 'mp4', icon: VideoCamera },
    { label: 'Word 文档', value: 'docx', icon: DocumentCopy },
    { label: 'Excel 表格', value: 'xlsx', icon: Grid },
]

watch(visible, (val) => {
    if (val) {
        savePath.value = ''
        fileFormat.value = 'txt'
    }
})

const mockSelectPath = () => {
    savePath.value = 'C:\\RadioSystem\\ReceivedData\\'
    ElMessage.success('已选择保存路径')
}

const handleStartSave = () => {
    if (!savePath.value) {
        return ElMessage.warning('请选择接收数据的保存路径')
    }
    ElMessage.success(`数据将保存为 ${fileFormat.value.toUpperCase()} 格式`)
    visible.value = false
}
</script>

<style scoped>
/* 自定义弹窗头部样式 */
:deep(.rxtx-dialog .el-dialog__header) {
    border-bottom: 1px solid var(--border-color);
    margin-right: 0;
    padding-bottom: 15px;
}

:deep(.rxtx-dialog .el-dialog__title) {
    font-weight: bold;
    color: var(--text-main);
}

.dialog-body {
    padding: 10px 0;
}

.section-label {
    font-size: 14px;
    color: var(--text-main);
    margin-bottom: 12px;
    font-weight: 500;
}

/* 路径选择区 */
.path-section {
    margin-bottom: 24px;
}

.path-input-group {
    display: flex;
    gap: 12px;
}

.path-input {
    flex: 1;
}

.path-input :deep(.el-input__wrapper) {
    background-color: var(--input-bg) !important;
    box-shadow: 0 0 0 1px var(--border-color) inset !important;
}

/* 🌟 格式选择区：卡片流式布局 */
.format-section {
    margin-bottom: 10px;
}

.format-grid {
    display: flex;
    flex-wrap: wrap;
    gap: 12px;
}

.format-card {
    position: relative;
    flex: 1;
    min-width: 140px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 8px;
    padding: 16px 10px;
    background: var(--input-bg);
    border: 1px solid var(--border-color);
    border-radius: 6px;
    cursor: pointer;
    transition: all 0.2s ease;
    color: var(--text-sub);
}

.format-card:hover {
    border-color: #79bbff;
    background-color: rgba(64, 158, 255, 0.05);
}

/* 选中状态 */
.format-card.is-active {
    border-color: var(--brand-color);
    background-color: rgba(64, 158, 255, 0.1);
    color: var(--brand-color);
    box-shadow: 0 0 8px rgba(64, 158, 255, 0.2);
}

.format-icon {
    transition: transform 0.2s;
}

.format-card:hover .format-icon {
    transform: scale(1.1);
}

.format-name {
    font-size: 13px;
    font-weight: 500;
}

/* 右上角的勾选小图标 */
.check-icon {
    position: absolute;
    top: 6px;
    right: 6px;
    color: var(--brand-color);
}

.dialog-footer {
    display: flex;
    justify-content: flex-end;
    gap: 12px;
}
</style>