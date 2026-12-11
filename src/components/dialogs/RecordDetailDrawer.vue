<template>
    <el-drawer v-model="visible" :title="drawerTitle" size="500px">
        <div class="drawer-content" v-if="record">

            <!-- ================= 1. 媒体预览区 (动态渲染) ================= -->
            <div class="media-section">

                <!-- 🎵 语音 -->
                <div v-if="record.type === '语音'" class="voice-preview">
                    <div class="waveform-container" :class="{ playing: isPlaying }">
                        <div v-for="i in 60" :key="i" class="wave-bar"
                            :style="{ height: (isPlaying ? Math.random() * 80 + 20 : 30) + '%' }"></div>
                    </div>
                    <div class="audio-controls">
                        <el-button :icon="isPlaying ? 'VideoPause' : 'VideoPlay'" circle type="primary" size="large"
                            @click="togglePlay" />
                        <div class="progress-area">
                            <el-progress :percentage="playProgress" :show-text="false" />
                            <span class="time-text">{{ formatTime(currentSeconds) }} / 00:12</span>
                        </div>
                    </div>
                </div>

                <!-- 🖼️ 图片 (恢复走马灯效果) -->
                <div v-if="record.type === '图片'" class="image-preview">
                    <!-- 如果有图片，使用 el-carousel 走马灯 -->
                    <el-carousel v-if="record.images && record.images.length > 0" height="260px"
                        indicator-position="outside">
                        <el-carousel-item v-for="(img, index) in record.images" :key="index">
                            <!-- 点击图片可看大图 -->
                            <el-image style="width: 100%; height: 100%; border-radius: 6px;" :src="img"
                                :preview-src-list="record.images" :initial-index="index" fit="cover"
                                preview-teleported />
                        </el-carousel-item>
                    </el-carousel>
                    <!-- 无图片占位 -->
                    <div v-else class="empty-image">该记录无图片附件</div>
                </div>

                <!-- 🎬 视频 -->
                <div v-if="record.type === '视频'" class="video-preview">
                    <video controls style="width: 100%; border-radius: 6px; background: #000;">
                        <source src="/Big_Buck_Bunny_720_10s_1MB.mp4" type="video/mp4">
                        您的浏览器不支持 HTML5 视频标签。
                    </video>
                </div>

                <!-- 📄 报文 -->
                <div v-if="record.type === '报文'" class="message-preview">
                    <div class="message-header">
                        <span class="tag">长度 24 字节</span>
                    </div>
                    <div class="message-content">
                        01 02 0A FF 1A 2B 3C 4D 5E 6F 7A 8B 9C 0D 1E 2F 3A 4B 5C 6D E4 D3 C2 B1 A0
                    </div>
                </div>
                <div v-if="record.type === '位置'" class="message-preview">
                    <div class="message-content">
                        31°20′59″N/121°35′0″E
                    </div>
                </div>
            </div>

            <!-- ================= 2. 详情字段区 ================= -->
            <el-divider content-position="left">详细参数</el-divider>

            <div class="form-scroll-container">
                <el-form label-position="left" label-width="120px" size="small" class="detail-form">
                    <el-form-item label="通信类型">
                        <el-tag :type="getTagType(record.type)" effect="dark">{{ record.type }}</el-tag>
                    </el-form-item>
                    <el-form-item label="记录时间"><el-input :model-value="record.time" readonly /></el-form-item>
                    <el-form-item label="对端电台"><el-input :model-value="record.target" readonly /></el-form-item>
                    <el-form-item label="工作波形"><el-input model-value="数据模式-定频-密文" readonly /></el-form-item>
                    <el-form-item label="数据速率"><el-input model-value="2400bps" readonly /></el-form-item>
                    <el-form-item label="信道"><el-input model-value="信道3" readonly /></el-form-item>
                </el-form>
            </div>

        </div>
    </el-drawer>
</template>

<script setup>
import { ref, computed, onUnmounted } from 'vue'
const visible = defineModel({ type: Boolean, default: false })
const props = defineProps({ record: Object })

const drawerTitle = computed(() => `${props.record?.type || ''}记录详情`)

// 动态标签颜色
const getTagType = (type) => {
    const map = { '语音': 'success', '图片': 'warning', '视频': 'danger', '报文': 'info' }
    return map[type] || 'info'
}

// 播放器逻辑 (语音专用)
const isPlaying = ref(false); const currentSeconds = ref(0); let audioTimer = null; const TOTAL_SECONDS = 12
const playProgress = computed(() => (currentSeconds.value / TOTAL_SECONDS) * 100)
const formatTime = (s) => `00:${Math.floor(s).toString().padStart(2, '0')}`
const togglePlay = () => {
    isPlaying.value = !isPlaying.value
    if (isPlaying.value) {
        audioTimer = setInterval(() => {
            if (currentSeconds.value < TOTAL_SECONDS) currentSeconds.value += 0.1
            else { clearInterval(audioTimer); isPlaying.value = false; currentSeconds.value = 0 }
        }, 100)
    } else { clearInterval(audioTimer) }
}
onUnmounted(() => clearInterval(audioTimer))
</script>

<style scoped>
/* 原有基础样式 */
.drawer-content {
    display: flex;
    flex-direction: column;
    height: 100%;
    padding: 0 5px;
    overflow: hidden;
}

.media-section {
    flex-shrink: 0;
    background: var(--input-bg);
    padding: 15px;
    border-radius: 8px;
    border: 1px solid var(--border-color);
    margin-bottom: 20px;
}

.form-scroll-container {
    flex: 1;
    overflow-y: auto;
    padding-right: 10px;
}

.detail-form :deep(.el-form-item) {
    margin-bottom: 16px;
}

.detail-form :deep(.el-form-item__label) {
    color: var(--text-sub);
    justify-content: flex-end;
    font-size: 13px;
}

/* 语音波形 */
.waveform-container {
    height: 100px;
    background: #1e293b;
    border-radius: 8px;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 10px 15px;
    margin-bottom: 15px;
    overflow: hidden;
}

.wave-bar {
    width: 3px;
    background: var(--brand-color);
    border-radius: 2px;
    transition: height 0.1s ease;
}

.waveform-container.playing .wave-bar {
    animation: waveAnimation 0.5s ease-in-out infinite alternate;
}

@keyframes waveAnimation {
    0% {
        transform: scaleY(0.5);
    }

    100% {
        transform: scaleY(1.5);
    }
}

.audio-controls {
    display: flex;
    align-items: center;
    gap: 15px;
}

.progress-area {
    flex: 1;
    display: flex;
    align-items: center;
    gap: 10px;
}

.progress-area :deep(.el-progress) {
    flex: 1;
}

.time-text {
    font-size: 12px;
    color: var(--text-sub);
    font-family: monospace;
}

/* 报文 */
.message-preview {
    background: #1e293b;
    border-radius: 6px;
    padding: 15px;
    color: #e2e8f0;
}

.message-header {
    display: flex;
    gap: 10px;
    margin-bottom: 10px;
}

.message-header .tag {
    background: rgba(255, 255, 255, 0.1);
    font-size: 12px;
    padding: 2px 8px;
    border-radius: 4px;
}

.message-content {
    font-family: monospace;
    font-size: 14px;
    line-height: 1.8;
    word-break: break-all;
    color: #a9d3ee;
}

/* 图片与空状态 */
.empty-image {
    height: 200px;
    display: flex;
    justify-content: center;
    align-items: center;
    color: var(--text-sub);
    background: var(--panel-bg);
    border-radius: 6px;
    border: 1px dashed var(--border-color);
}

/* 走马灯微调，确保在暗色下更优雅 */
:deep(.el-carousel__arrow) {
    background-color: rgba(0, 0, 0, 0.4);
}

:deep(.el-carousel__arrow:hover) {
    background-color: rgba(0, 0, 0, 0.7);
}
</style>