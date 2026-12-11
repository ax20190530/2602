<template>
    <div class="panel record-panel">
        <div class="panel-header">
            <span>📝 通信记录</span>
            <span class="record-total">共 {{ filteredData.length }} 条</span>
        </div>

        <!-- 工具栏 -->
        <div class="record-toolbar">
            <el-input v-model="searchKeyword" placeholder="搜索对端电台..." size="small" clearable class="search-input">
                <template #prefix>
                    <el-icon>
                        <Search />
                    </el-icon>
                </template>
            </el-input>
            <el-select v-model="filterType" placeholder="全部类型" size="small" clearable class="filter-select">
                <el-option label="语音" value="语音" />
                <el-option label="图片" value="图片" />
                <el-option label="视频" value="视频" />
                <el-option label="报文" value="报文" />
                <el-option label="位置" value="位置" />
            </el-select>
        </div>

        <!-- 记录列表 -->
        <div class="record-list">
            <button v-for="item in paginatedData" :key="item.id" type="button" class="record-item"
                :class="{ unread: !item.isRead }" @click="openRow(item)">
                <span class="record-icon" :class="typeClass(item.type)">
                    <el-icon>
                        <component :is="typeIcon(item.type)" />
                    </el-icon>
                </span>
                <span class="record-main">
                    <span class="record-top">
                        <strong>{{ item.target }}</strong>
                        <span v-if="!item.isRead" class="record-new">new</span>
                        <em>{{ item.type }}</em>
                    </span>
                    <span class="record-time">{{ formatTime(item.time) }}</span>
                </span>
                <el-icon class="record-arrow">
                    <ArrowRight />
                </el-icon>
            </button>
            <div class="record-empty" v-if="paginatedData.length === 0">暂无通信记录</div>
        </div>

        <!-- 分页：记录数超过 pageSize 才显示 -->
        <div class="record-footer" v-if="filteredData.length > pageSize">
            <el-pagination v-model:current-page="currentPage" :page-size="pageSize" :total="filteredData.length"
                layout="prev, pager, next" size="small" background />
        </div>
    </div>
</template>

<script setup>
import { ref, computed, onMounted } from 'vue'
import dayjs from 'dayjs'
import {
    ArrowRight, Search, Microphone, Picture, VideoCamera, Document, Location, ChatDotRound
} from '@element-plus/icons-vue'
import { markMessageRead, pageMessages } from '@/api/radioComm'

const emit = defineEmits(['view-detail'])

// 后端消息类型 → 界面中文类型
const TYPE_LABELS = { text: '报文', image: '图片', video: '视频', audio: '语音', location: '位置' }

// 通信记录：来自后端 GET /messages
const commData = ref([])

async function loadRecords() {
    try {
        const data = await pageMessages({ pageNum: 1, pageSize: 50 })
        const records = Array.isArray(data?.records) ? data.records : []
        commData.value = records.map(item => ({
            id: item.id,
            time: item.sentAt,
            type: TYPE_LABELS[item.msgType] || '报文',
            target: item.direction === 'send'
                ? (item.mentions || '所有电台')
                : (item.radioName || '对端电台'),
            isRead: item.isRead === 1,
            images: item.msgType === 'image' && item.mediaUrl ? [item.mediaUrl] : [],
        }))
    } catch (error) {
        // 接口失败展示空态，不使用伪造数据
        commData.value = []
        console.warn('[commRecord] 通信记录加载失败', error)
    }
}

onMounted(loadRecords)

// 搜索与分页
const searchKeyword = ref('')
const filterType = ref('')
const currentPage = ref(1)
const pageSize = ref(15)

// 数据过滤
const filteredData = computed(() => {
    return commData.value.filter(item => {
        const matchKeyword = item.target.includes(searchKeyword.value)
        const matchType = filterType.value ? item.type === filterType.value : true
        return matchKeyword && matchType
    })
})

// 分页裁剪
const paginatedData = computed(() => {
    const start = (currentPage.value - 1) * pageSize.value
    return filteredData.value.slice(start, start + pageSize.value)
})

const typeIconMap = {
    '语音': Microphone,
    '图片': Picture,
    '视频': VideoCamera,
    '报文': Document,
    '位置': Location,
}
const typeIcon = (type) => typeIconMap[type] || ChatDotRound
const typeClass = (type) => `is-${type === '位置' ? 'location' : type === '图片' ? 'image' : type === '视频' ? 'video' : type === '报文' ? 'message' : 'voice'}`

const formatTime = (time) => dayjs(time).format('MM-DD HH:mm')

// 点击记录查看详情并标记已读（同步后端）
const openRow = (row) => {
    if (!row.isRead) {
        row.isRead = true
        if (row.id !== undefined && row.id !== null) markMessageRead(row.id).catch(() => {})
    }
    emit('view-detail', row)
}
</script>

<style scoped>
.record-panel {
    flex: 1;
    min-height: 0;
    display: flex;
    flex-direction: column;
}

.record-total {
    font-size: 11px;
    font-weight: normal;
    color: var(--text-sub);
}

.record-toolbar {
    display: flex;
    gap: 8px;
    padding: 8px 10px;
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-bg);
}

.search-input {
    flex: 1;
    min-width: 0;
}

.filter-select {
    width: 96px;
    flex: none;
}

.record-list {
    flex: 1;
    min-height: 0;
    overflow-y: auto;
    padding: 6px 8px;
}

.record-item {
    display: flex;
    align-items: center;
    gap: 9px;
    width: 100%;
    margin-bottom: 6px;
    padding: 8px 9px;
    border: 1px solid var(--border-color);
    border-radius: 6px;
    background: var(--input-bg);
    color: var(--text-main);
    text-align: left;
    cursor: pointer;
    transition: border-color 0.18s ease, box-shadow 0.18s ease, transform 0.18s ease;
}

.record-item:hover {
    border-color: var(--brand-color);
    box-shadow: 0 3px 10px var(--brand-glow);
    transform: translateY(-1px);
}

.record-item.unread {
    border-left: 3px solid var(--status-danger);
    background: rgba(193, 74, 61, 0.07);
}

.record-icon {
    display: grid;
    width: 28px;
    height: 28px;
    flex: none;
    border-radius: var(--radius-sm);
    place-items: center;
}

.record-icon .el-icon {
    font-size: 15px;
}

.record-icon.is-voice { background: rgba(47, 143, 99, 0.14); color: var(--status-success); }
.record-icon.is-image { background: rgba(180, 122, 23, 0.16); color: var(--status-warning); }
.record-icon.is-video { background: rgba(193, 74, 61, 0.14); color: var(--status-danger); }
.record-icon.is-message { background: var(--brand-soft); color: var(--brand-color); }
.record-icon.is-location { background: rgba(111, 132, 150, 0.16); color: var(--text-muted); }

.record-main {
    display: flex;
    flex: 1;
    min-width: 0;
    flex-direction: column;
    gap: 2px;
}

.record-top {
    display: flex;
    align-items: center;
    gap: 6px;
    min-width: 0;
}

.record-top strong {
    overflow: hidden;
    font-size: 12.5px;
    font-weight: 600;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.record-top em {
    flex: none;
    padding: 0 5px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    color: var(--text-sub);
    font-size: 9px;
    font-style: normal;
    line-height: 15px;
}

.record-new {
    flex: none;
    padding: 0 5px;
    border: 1px solid var(--status-danger);
    border-radius: var(--radius-sm);
    background: var(--status-danger);
    color: #ffffff;
    font-family: var(--font-mono);
    font-size: 9px;
    font-weight: 700;
    letter-spacing: 0.08em;
    line-height: 15px;
    text-transform: uppercase;
}

.record-time {
    color: var(--text-sub);
    font-size: 10px;
    letter-spacing: 0.02em;
}

.record-arrow {
    flex: none;
    color: var(--text-sub);
    font-size: 12px;
    opacity: 0.55;
}

.record-empty {
    padding: 24px 0;
    color: var(--text-sub);
    font-size: 12px;
    text-align: center;
}

.record-footer {
    display: flex;
    justify-content: center;
    padding: 7px 10px;
    border-top: 1px solid var(--border-color);
    background: var(--panel-bg);
}
</style>
