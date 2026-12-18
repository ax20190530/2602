<template>
  <main class="manual-page">
    <header class="manual-header">
      <div>
        <div class="eyebrow">SINCGARS · ASSISTANT</div>
        <h1>AI 手册问答</h1>
        <p>上传设备手册，针对手册内容提问并查看出处。</p>
      </div>
      <el-button plain @click="goBack">返回系统</el-button>
    </header>

    <section class="manual-grid">
      <el-card class="upload-card" shadow="never">
        <template #header><div class="card-title">添加设备手册</div></template>
        <input ref="fileInput" class="file-input" type="file" accept="application/pdf,.pdf" @change="chooseFile">
        <div class="upload-row">
          <div class="file-name" :title="selectedFile?.name">{{ selectedFile?.name || '选择文字型 PDF 文件' }}</div>
          <el-button @click="fileInput?.click()">浏览</el-button>
        </div>
        <el-button type="primary" :loading="uploading" :disabled="!selectedFile" @click="uploadSelected">
          上传并保存
        </el-button>
        <p class="hint">手册会保存在后端，服务重启后仍可继续提问。单个文件不超过 20 MB。</p>

        <el-divider />
        <div class="card-title list-title">已保存手册</div>
        <el-skeleton v-if="loadingList" :rows="3" animated />
        <el-empty v-else-if="manuals.length === 0" description="还没有手册" :image-size="64" />
        <button
          v-for="manual in manuals"
          :key="manual.id"
          class="manual-item"
          :class="{ selected: selectedManual?.id === manual.id }"
          @click="selectedManual = manual"
        >
          <span class="manual-item-name">{{ manual.fileName }}</span>
          <span class="manual-item-meta">{{ manual.pageCount }} 页 · {{ manual.uploadedBy }}</span>
        </button>
      </el-card>

      <el-card class="chat-card" shadow="never">
        <template #header>
          <div class="card-heading">
            <div>
              <div class="card-title">提问</div>
              <div class="selected-name">{{ selectedManual?.fileName || '请先选择一份手册' }}</div>
            </div>
            <el-tag v-if="selectedManual" effect="plain">{{ selectedManual.pageCount }} 页</el-tag>
          </div>
        </template>

        <div class="question-box">
          <el-input
            v-model="question"
            type="textarea"
            :rows="4"
            maxlength="1000"
            show-word-limit
            placeholder="例如：充电盒未连接充电线，前两盏灯常亮、后两盏熄灭时，电量是多少？"
            @keydown.ctrl.enter="submitQuestion"
          />
          <div class="question-actions">
            <span>Ctrl + Enter 发送</span>
            <el-button type="primary" :loading="asking" :disabled="!selectedManual || !question.trim()" @click="submitQuestion">
              提问
            </el-button>
          </div>
        </div>

        <el-alert
          v-if="answer"
          class="answer-card"
          :type="answer.sufficient ? 'success' : 'warning'"
          :closable="false"
          show-icon
        >
          <template #title>{{ answer.sufficient ? '手册回答' : '资料不足' }}</template>
          <p class="answer-text">{{ answer.answer }}</p>
          <div v-if="answer.pageNumber > 0" class="citation">出处：{{ selectedManual?.fileName }} · 第 {{ answer.pageNumber }} 页</div>
        </el-alert>

        <div v-else class="empty-answer">
          <span class="empty-mark">?</span>
          <span>回答会显示在这里，并标出参考页码。</span>
        </div>
      </el-card>
    </section>
  </main>
</template>

<script setup>
import { onMounted, ref } from 'vue'
import { useRouter } from 'vue-router'
import { ElMessage } from 'element-plus'
import { askManual, listManuals, uploadManual } from '@/api/manuals'
import { useAuthStore } from '@/store/auth'
import { toErrorMessage } from '@/api/http'

const router = useRouter()
const auth = useAuthStore()
const fileInput = ref(null)
const selectedFile = ref(null)
const manuals = ref([])
const selectedManual = ref(null)
const question = ref('')
const answer = ref(null)
const loadingList = ref(false)
const uploading = ref(false)
const asking = ref(false)

onMounted(loadManuals)

function goBack() {
  router.push(auth.landingPath)
}

function chooseFile(event) {
  selectedFile.value = event.target.files?.[0] || null
}

async function loadManuals() {
  loadingList.value = true
  try {
    manuals.value = await listManuals()
    if (!selectedManual.value && manuals.value.length) selectedManual.value = manuals.value[0]
  } catch (error) {
    ElMessage.error(toErrorMessage(error, '读取手册列表失败'))
  } finally {
    loadingList.value = false
  }
}

async function uploadSelected() {
  if (!selectedFile.value) return
  uploading.value = true
  try {
    const manual = await uploadManual(selectedFile.value)
    await loadManuals()
    selectedManual.value = manuals.value.find((item) => String(item.id) === String(manual.id)) || manual
    selectedFile.value = null
    if (fileInput.value) fileInput.value.value = ''
    ElMessage.success('手册已保存')
  } catch (error) {
    ElMessage.error(toErrorMessage(error, '上传手册失败'))
  } finally {
    uploading.value = false
  }
}

async function submitQuestion() {
  if (!selectedManual.value || !question.value.trim() || asking.value) return
  asking.value = true
  answer.value = null
  try {
    answer.value = await askManual(selectedManual.value.id, question.value.trim())
  } catch (error) {
    ElMessage.error(toErrorMessage(error, '提问失败'))
  } finally {
    asking.value = false
  }
}
</script>

<style scoped>
.manual-page { min-height: 100vh; padding: 34px clamp(20px, 5vw, 76px) 60px; background: var(--bg-color, #f3f5f8); color: var(--text-color-primary, #25364a); }
.manual-header { display: flex; justify-content: space-between; align-items: center; gap: 24px; max-width: 1440px; margin: 0 auto 28px; }
.eyebrow { color: #65809e; font: 600 11px/1.4 'IBM Plex Mono', monospace; letter-spacing: .13em; }
h1 { margin: 7px 0 4px; font-size: 27px; font-weight: 650; letter-spacing: .01em; }
.manual-header p { margin: 0; color: #748398; font-size: 14px; }
.manual-grid { display: grid; grid-template-columns: minmax(290px, 370px) minmax(0, 1fr); gap: 18px; max-width: 1440px; margin: 0 auto; align-items: start; }
.upload-card, .chat-card { border: 1px solid #e4e9ef; border-radius: 10px; }
.card-title { color: #25364a; font-size: 15px; font-weight: 650; }
.upload-row { display: flex; gap: 8px; margin-bottom: 12px; }
.file-name { flex: 1; align-self: center; overflow: hidden; color: #68788b; font-size: 13px; text-overflow: ellipsis; white-space: nowrap; }
.file-input { display: none; }
.hint { margin: 12px 0 0; color: #8290a0; font-size: 12px; line-height: 1.6; }
.list-title { margin-bottom: 10px; }
.manual-item { display: flex; flex-direction: column; width: 100%; padding: 11px 12px; border: 1px solid transparent; border-radius: 7px; background: transparent; text-align: left; cursor: pointer; }
.manual-item:hover { background: #f3f7fb; }
.manual-item.selected { border-color: #c8d9ea; background: #edf4fa; }
.manual-item-name { overflow: hidden; width: 100%; color: #31445a; font-size: 13px; text-overflow: ellipsis; white-space: nowrap; }
.manual-item-meta { margin-top: 5px; color: #8290a0; font-size: 11px; }
.card-heading { display: flex; justify-content: space-between; align-items: center; gap: 12px; }
.selected-name { max-width: min(700px, 70vw); margin-top: 5px; overflow: hidden; color: #8491a0; font-size: 12px; text-overflow: ellipsis; white-space: nowrap; }
.question-actions { display: flex; justify-content: space-between; align-items: center; margin-top: 12px; color: #8793a1; font-size: 12px; }
.answer-card { margin-top: 22px; align-items: flex-start; }
.answer-text { margin: 10px 0; color: #31445a; font-size: 14px; line-height: 1.8; white-space: pre-wrap; }
.citation { padding-top: 9px; border-top: 1px solid #e4e9ef; color: #667d95; font-size: 12px; }
.empty-answer { display: flex; min-height: 230px; flex-direction: column; justify-content: center; align-items: center; gap: 14px; color: #8a97a6; font-size: 13px; }
.empty-mark { display: grid; width: 38px; height: 38px; place-items: center; border: 1px solid #d7e0e9; border-radius: 50%; color: #66809b; font: 22px/1 Georgia, serif; }
@media (max-width: 760px) { .manual-page { padding: 24px 14px 40px; } .manual-grid { grid-template-columns: 1fr; } .manual-header { align-items: flex-start; } h1 { font-size: 23px; } }
</style>
