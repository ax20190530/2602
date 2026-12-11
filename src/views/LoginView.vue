<template>
    <div class="login-page" :class="{ 'is-dark': isDark, 'is-loading': loading }">
        <!-- 电台作战场景：网格、雷达、频谱、扫描线 -->
        <div class="radio-scene" aria-hidden="true">
            <div class="scene-grid"></div>
            <div class="scene-glow"></div>

            <div class="scene-radar">
                <span v-for="n in 4" :key="n" class="radar-ring"
                    :style="{ width: `${n * 24}%`, height: `${n * 24}%` }"></span>
                <span class="radar-sweep"></span>
                <i class="radar-contact c1"></i>
                <i class="radar-contact c2"></i>
                <i class="radar-contact c3"></i>
            </div>

            <div class="scene-spectrum">
                <i v-for="(bar, index) in SPECTRUM" :key="index"
                    :style="{ '--h': `${bar.height}%`, animationDelay: `${bar.delay}s` }"></i>
            </div>

            <span class="scene-scan"></span>
            <div class="scene-noise"></div>
            <div class="scene-vignette"></div>
        </div>

        <main class="console">
            <!-- 左侧：电台工作状态 -->
            <aside class="brand-panel">
                <div class="brand-head">
                    <span class="brand-chip">
                        <i class="chip-dot"></i>
                        SINCGARS · TACTICAL RADIO
                    </span>
                    <span class="brand-secure">SECURE / FH</span>
                </div>

                <h1 class="brand-title">
                    <span>SINCGARS</span>
                    <small>电台软件系统</small>
                </h1>
                <p class="brand-desc">单信道地面与机载电台 · 跳频 · 保密话音 · 战术数据链路</p>

                <div class="clock-panel">
                    <span class="clock-label">本地时间 / LOCAL TIME</span>
                    <strong class="clock-value">{{ clockTime }}<em>{{ periodLabel }}</em></strong>
                    <span class="clock-meta">
                        <b>{{ clockDate }}</b>
                        <i></i>
                        {{ weekLabel }}
                        <i></i>
                        {{ timezoneLabel }}
                    </span>
                    <span class="clock-progress" aria-hidden="true">
                        <i :style="{ width: `${secondPercent}%` }"></i>
                    </span>
                </div>

                <div class="status-panel">
                    <span class="status-label">接入状态 / LINK STATUS</span>
                    <span class="status-pill">
                        <i></i>
                        等待身份核验
                    </span>
                    <span class="status-note">SECURE ACCESS READY</span>
                </div>
            </aside>

            <!-- 右侧：身份核验面板 -->
            <section class="login-card" :class="{ 'is-shaking': shaking }" aria-label="SINCGARS 登录">
                <i class="corner tl"></i>
                <i class="corner tr"></i>
                <i class="corner bl"></i>
                <i class="corner br"></i>
                <i class="card-topline"></i>

                <header class="card-status">
                    <span class="status-leds" aria-hidden="true">
                        <i class="led pwr"></i>
                        <i class="led link"></i>
                        <i class="led crypt"></i>
                    </span>
                    <span class="status-text">RADIO TERMINAL · SECURE ACCESS</span>
                    <span class="status-code">SYSTEM READY</span>
                </header>

                <div class="card-head">
                    <p class="eyebrow">IDENTITY VERIFICATION</p>
                    <h2>接入指挥网</h2>
                    <p class="subtitle">选择通联席位并完成身份核验</p>
                </div>

                <div class="channel-switch" role="tablist" aria-label="登录席位">
                    <button v-for="item in roles" :key="item.key" type="button" class="channel-btn"
                        :class="{ active: role === item.key }" role="tab" :aria-selected="role === item.key"
                        @click="selectRole(item.key)">
                        <span class="ch-top">
                            <span class="ch-no">{{ item.channel }}</span>
                            <span class="ch-en">{{ item.en }}</span>
                        </span>
                        <span class="ch-name">{{ item.label }}</span>
                    </button>
                </div>

                <form class="login-form" novalidate @submit.prevent="submit">
                    <label class="field">
                        <span class="field-label">账号 <em>ACCOUNT</em></span>
                        <span class="input-wrap" :class="{ 'has-error': errors.account }">
                            <el-icon class="input-icon"><User /></el-icon>
                            <input ref="accountRef" v-model="account" type="text" autocomplete="username"
                                spellcheck="false" placeholder="请输入账号" :disabled="loading"
                                @input="clearFieldError('account')" />
                        </span>
                        <span v-if="errors.account" class="field-error">{{ errors.account }}</span>
                    </label>

                    <label class="field">
                        <span class="field-label">密码 <em>PASSWORD</em></span>
                        <span class="input-wrap" :class="{ 'has-error': errors.password }">
                            <el-icon class="input-icon"><Lock /></el-icon>
                            <input ref="passwordRef" v-model="password" :type="showPassword ? 'text' : 'password'"
                                autocomplete="current-password" placeholder="请输入密码" :disabled="loading"
                                @input="clearFieldError('password')" />
                            <button type="button" class="pwd-toggle"
                                :title="showPassword ? '隐藏密码' : '显示密码'"
                                :aria-label="showPassword ? '隐藏密码' : '显示密码'"
                                :aria-pressed="showPassword" @click.stop.prevent="showPassword = !showPassword">
                                <el-icon>
                                    <Hide v-if="showPassword" />
                                    <View v-else />
                                </el-icon>
                            </button>
                        </span>
                        <span v-if="errors.password" class="field-error">{{ errors.password }}</span>
                    </label>

                    <p class="role-tip">{{ activeRole.hint }}</p>

                    <p v-if="formError" class="form-error" role="alert">{{ formError }}</p>

                    <button type="submit" class="submit-btn" :disabled="loading">
                        <span v-if="loading" class="spinner" aria-hidden="true"></span>
                        <el-icon v-else class="submit-icon"><Connection /></el-icon>
                        <span class="submit-text">{{ loading ? '链路建立中' : '接入指挥网' }}</span>
                        <span v-if="loading" class="dot-wave" aria-hidden="true">
                            <i></i><i></i><i></i>
                        </span>
                    </button>
                </form>

                <footer class="login-foot">
                    <span>© 2026 SINCGARS</span>
                    <span class="foot-link"><i></i> LINK · SECURE</span>
                </footer>
            </section>
        </main>

        <button type="button" class="theme-float" :aria-label="themeLabel" @click="toggleTheme">
            <el-icon>
                <Sunny v-if="isDark" />
                <Moon v-else />
            </el-icon>
            <span>{{ themeLabel }}</span>
        </button>
    </div>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, reactive, ref } from 'vue'
import { useRouter } from 'vue-router'
import { Connection, Hide, Lock, Moon, Sunny, User, View } from '@element-plus/icons-vue'
import { useAuthStore } from '@/store/auth'
import { useTheme } from '@/composables/useTheme'

const router = useRouter()
const auth = useAuthStore()
const { isDark, themeLabel, toggleTheme } = useTheme()

const roles = [
    { key: 'admin', channel: 'CH-01', en: 'ADMIN', label: '管理员', hint: '管理员登录后进入「跳频集与密钥管理」' },
    { key: 'operator', channel: 'CH-02', en: 'OPERATOR', label: '操作员', hint: '操作员登录后进入「通信指挥终端」' },
]

const DEMO = {
    admin: { account: 'admin', password: '123456' },
    operator: { account: 'operator', password: '123456' },
}

const role = ref('operator')
const account = ref('')
const password = ref('')
const loading = ref(false)
const showPassword = ref(false)
const shaking = ref(false)
const formError = ref('')
const errors = reactive({ account: '', password: '' })
const accountRef = ref(null)
const passwordRef = ref(null)

// 实时时钟：只展示可确认的本地时间信息
const now = ref(new Date())
let clockTimer = null
const pad = (value) => String(value).padStart(2, '0')
const clockTime = computed(() => `${pad(now.value.getHours())}:${pad(now.value.getMinutes())}:${pad(now.value.getSeconds())}`)
const clockDate = computed(() => `${now.value.getFullYear()}-${pad(now.value.getMonth() + 1)}-${pad(now.value.getDate())}`)
const weekLabel = computed(() => `星期${'日一二三四五六'[now.value.getDay()]}`)
const periodLabel = computed(() => (now.value.getHours() < 12 ? 'AM' : 'PM'))
const timezoneLabel = computed(() => {
    const offset = -now.value.getTimezoneOffset()
    const sign = offset >= 0 ? '+' : '-'
    const absolute = Math.abs(offset)
    return `UTC${sign}${pad(Math.floor(absolute / 60))}:${pad(absolute % 60)}`
})
const secondPercent = computed(() => ((now.value.getSeconds() + now.value.getMilliseconds() / 1000) / 60) * 100)

// 底部频谱条：固定随机种子，避免每次渲染抖动
const SPECTRUM = Array.from({ length: 32 }, (_, index) => {
    const wave = Math.abs(Math.sin(index * 0.55) * Math.cos(index * 0.21))
    return { height: Math.round(16 + wave * 74), delay: -((index % 14) * 0.09) }
})

const activeRole = computed(() => roles.find(item => item.key === role.value) || roles[1])

function prefill(key) {
    const demo = DEMO[key]
    account.value = demo.account
    password.value = demo.password
}

function clearErrors() {
    errors.account = ''
    errors.password = ''
    formError.value = ''
}

function selectRole(key) {
    if (loading.value) return
    role.value = key
    prefill(key)
    clearErrors()
    showPassword.value = false
}

function clearFieldError(field) {
    errors[field] = ''
    formError.value = ''
}

function validate() {
    if (!account.value.trim()) {
        errors.account = '请输入账号'
        accountRef.value?.focus()
        return false
    }
    if (!password.value) {
        errors.password = '请输入密码'
        passwordRef.value?.focus()
        return false
    }
    return true
}

function triggerShake() {
    shaking.value = true
    setTimeout(() => { shaking.value = false }, 420)
}

async function submit() {
    if (loading.value) return
    formError.value = ''
    if (!validate()) return

    loading.value = true
    try {
        await auth.login(role.value, account.value.trim(), password.value)
        await router.replace(auth.landingPath)
    } catch (error) {
        formError.value = error?.message || '账号或密码不正确'
        triggerShake()
        accountRef.value?.focus()
    } finally {
        loading.value = false
    }
}

onMounted(() => {
    prefill(role.value)
    accountRef.value?.focus()
    clockTimer = setInterval(() => {
        now.value = new Date()
    }, 1000)
})

onBeforeUnmount(() => {
    clearInterval(clockTimer)
    clockTimer = null
})
</script>

<style scoped>
/* ==================== 主题令牌 ==================== */
.login-page {
    --scene-1: #e9f0f6;
    --scene-2: #cfdde8;
    --grid: rgba(13, 74, 100, 0.09);
    --glow: rgba(24, 118, 158, 0.17);
    --card: rgba(248, 252, 253, 0.92);
    --card-edge: rgba(13, 77, 105, 0.27);
    --ink: #0d2733;
    --muted: #47656f;
    --field: rgba(255, 255, 255, 0.7);
    --line: rgba(13, 77, 105, 0.22);
    --brand: #0d6f96;
    --brand-strong: #08536f;
    --brand-soft: rgba(13, 111, 150, 0.12);
    --glow-brand: rgba(13, 111, 150, 0.35);
    --amber: #c47a1c;
    --danger: #b8443a;
    --on-brand: #f4ffff;
    --shadow: 0 32px 70px rgba(8, 30, 40, 0.28);

    position: relative;
    display: flex;
    min-height: 100vh;
    align-items: center;
    overflow: hidden;
    background:
        radial-gradient(80% 60% at 18% 12%, var(--glow), transparent 62%),
        radial-gradient(70% 60% at 82% 18%, var(--glow), transparent 60%),
        linear-gradient(160deg, var(--scene-1) 0%, var(--scene-2) 100%);
    color: var(--ink);
    font-family: 'Segoe UI', 'PingFang SC', 'Microsoft YaHei', sans-serif;
}

.login-page.is-dark {
    --scene-1: #04101a;
    --scene-2: #071c2a;
    --grid: rgba(70, 190, 235, 0.07);
    --glow: rgba(53, 163, 204, 0.13);
    --card: rgba(5, 20, 30, 0.9);
    --card-edge: rgba(53, 163, 204, 0.24);
    --ink: #d6f2fb;
    --muted: #7ea3b2;
    --field: rgba(3, 16, 24, 0.62);
    --line: rgba(70, 190, 235, 0.18);
    --brand: #35a3cc;
    --brand-strong: #4db8dd;
    --brand-soft: rgba(53, 163, 204, 0.12);
    --glow-brand: rgba(53, 163, 204, 0.42);
    --amber: #ffb454;
    --danger: #ff7a6e;
    --on-brand: #032030;
    --shadow: 0 34px 80px rgba(0, 0, 0, 0.62);
}

/* ==================== 背景场景 ==================== */
.radio-scene {
    position: absolute;
    inset: 0;
    overflow: hidden;
    pointer-events: none;
}

.scene-grid {
    position: absolute;
    inset: -12%;
    background-image:
        linear-gradient(var(--grid) 1px, transparent 1px),
        linear-gradient(90deg, var(--grid) 1px, transparent 1px);
    background-size: 56px 56px;
    mask-image: radial-gradient(62% 62% at 50% 46%, #000 18%, transparent 80%);
}

@keyframes grid-drift {
    to {
        background-position: 56px 56px, 56px 56px;
    }
}

.scene-glow {
    position: absolute;
    inset: 0;
    background:
        radial-gradient(38% 46% at 50% 52%, var(--glow), transparent 70%),
        radial-gradient(24% 30% at 76% 78%, var(--glow), transparent 72%);
}

.scene-radar {
    position: absolute;
    top: 7vh;
    right: 5vw;
    width: min(44vw, 560px);
    height: min(44vw, 560px);
    border-radius: 50%;
    opacity: 0.62;
}

.radar-ring {
    position: absolute;
    top: 50%;
    left: 50%;
    border: 1px solid var(--line);
    border-radius: 50%;
    transform: translate(-50%, -50%);
}

.radar-sweep {
    position: absolute;
    inset: 0;
    border-radius: 50%;
    background: conic-gradient(from 0deg, var(--glow-brand), transparent 28%, transparent 100%);
    animation: radar-spin 7.5s linear infinite;
}

@keyframes radar-spin {
    to {
        transform: rotate(360deg);
    }
}

.radar-contact {
    position: absolute;
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--brand);
    box-shadow: 0 0 10px var(--brand);
    animation: contact-ping 2.6s ease-out infinite;
}

.radar-contact.c1 {
    top: 28%;
    left: 62%;
}

.radar-contact.c2 {
    top: 64%;
    left: 34%;
    animation-delay: 0.9s;
}

.radar-contact.c3 {
    top: 48%;
    left: 76%;
    animation-delay: 1.7s;
}

@keyframes contact-ping {
    0% {
        box-shadow: 0 0 0 0 var(--glow-brand);
        opacity: 0.9;
    }

    70% {
        box-shadow: 0 0 0 14px transparent;
        opacity: 0.55;
    }

    100% {
        box-shadow: 0 0 0 0 transparent;
        opacity: 0.35;
    }
}

.scene-spectrum {
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    height: 15vh;
    min-height: 100px;
    align-items: flex-end;
    gap: 6px;
    padding: 0 2vw;
    opacity: 0.5;
    mask-image: linear-gradient(180deg, transparent, #000 35%);
}

.scene-spectrum i {
    flex: 1;
    height: var(--h);
    border-radius: 1px 1px 0 0;
    background: linear-gradient(180deg, var(--brand), transparent 92%);
    transform-origin: bottom;
    animation: spectrum-breathe 1.7s ease-in-out infinite alternate;
}

@keyframes spectrum-breathe {
    0% {
        opacity: 0.35;
        transform: scaleY(0.55);
    }

    100% {
        opacity: 0.9;
        transform: scaleY(1);
    }
}

.login-page.is-loading .scene-spectrum i {
    animation-duration: 0.45s;
}

.login-page.is-loading .radar-sweep {
    animation-duration: 2.2s;
}

.scene-scan {
    position: absolute;
    right: 0;
    left: 0;
    top: -24vh;
    height: 22vh;
    background: linear-gradient(180deg, transparent, var(--glow), transparent);
    opacity: 0.55;
    animation: scan-down 9s linear infinite;
}

@keyframes scan-down {
    to {
        transform: translateY(150vh);
    }
}

.scene-noise {
    position: absolute;
    inset: 0;
    background-image: radial-gradient(rgba(255, 255, 255, 0.05) 1px, transparent 1px);
    background-size: 4px 4px;
    opacity: 0.35;
}
.login-page:not(.is-dark) .scene-noise {
    background-image: radial-gradient(rgba(10, 40, 60, 0.05) 1px, transparent 1px);
}

.scene-vignette {
    position: absolute;
    inset: 0;
    background: radial-gradient(78% 72% at 50% 48%, transparent 52%, rgba(2, 8, 12, 0.34) 100%);
}
.login-page:not(.is-dark) .scene-vignette {
    background: radial-gradient(80% 74% at 50% 48%, transparent 56%, rgba(18, 44, 54, 0.16) 100%);
}

/* ==================== 主布局 ==================== */
.console {
    position: relative;
    z-index: 2;
    display: grid;
    width: 100%;
    max-width: 1180px;
    align-items: center;
    gap: clamp(32px, 5vw, 76px);
    grid-template-columns: minmax(0, 1fr) minmax(360px, 430px);
    margin: 0 auto;
    padding: 48px 5vw;
}

/* ==================== 左侧状态区 ==================== */
.brand-panel {
    min-width: 0;
    animation: rise 0.85s 0.05s cubic-bezier(0.2, 0.7, 0.2, 1) both;
}

.brand-head {
    display: flex;
    align-items: center;
    gap: 12px;
    margin-bottom: 22px;
}

.brand-chip {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    padding: 5px 10px;
    border: 1px solid var(--line);
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 10px;
    letter-spacing: 0.14em;
}

.chip-dot {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--brand);
    box-shadow: 0 0 8px var(--brand);
    animation: led-blink 2.2s ease-in-out infinite;
}

.brand-secure {
    color: var(--brand);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 10px;
    letter-spacing: 0.18em;
}

.brand-title {
    margin: 0;
    line-height: 0.92;
}

.brand-title span {
    display: block;
    color: var(--ink);
    font-size: clamp(40px, 6vw, 76px);
    font-weight: 800;
    letter-spacing: 0.05em;
    text-shadow: 0 0 34px var(--glow-brand);
}

.brand-title small {
    display: block;
    margin-top: 10px;
    color: var(--brand);
    font-size: clamp(13px, 1.4vw, 17px);
    font-weight: 600;
    letter-spacing: 0.42em;
}

.brand-desc {
    max-width: 460px;
    margin: 18px 0 30px;
    color: var(--muted);
    font-size: 12px;
    line-height: 1.8;
    letter-spacing: 0.04em;
}

.clock-panel {
    position: relative;
    max-width: 430px;
    padding: 14px 0 18px 18px;
    border-left: 2px solid var(--brand);
    background: linear-gradient(90deg, var(--brand-soft), transparent 78%);
}

.clock-label {
    display: block;
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.18em;
}

.clock-value {
    display: flex;
    align-items: baseline;
    gap: 9px;
    margin: 4px 0 6px;
    color: var(--ink);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: clamp(34px, 3.8vw, 50px);
    font-weight: 700;
    letter-spacing: 0.04em;
    line-height: 1;
    text-shadow: 0 0 22px var(--glow-brand);
    font-variant-numeric: tabular-nums;
}

.clock-value em {
    color: var(--brand);
    font-size: 10px;
    font-style: normal;
    letter-spacing: 0.2em;
}

.clock-meta {
    display: flex;
    align-items: center;
    gap: 10px;
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.16em;
}

.clock-meta b {
    color: var(--ink);
    font-weight: 600;
}

.clock-meta i {
    width: 3px;
    height: 3px;
    border-radius: 50%;
    background: var(--muted);
    opacity: 0.6;
}

.clock-progress {
    position: absolute;
    right: 0;
    bottom: 8px;
    left: 18px;
    height: 1px;
    background: var(--line);
}

.clock-progress i {
    display: block;
    height: 100%;
    background: linear-gradient(90deg, var(--brand), transparent);
    box-shadow: 0 0 8px var(--brand);
    transition: width 1s linear;
}

.status-panel {
    display: flex;
    max-width: 430px;
    flex-wrap: wrap;
    align-items: center;
    gap: 10px;
    margin-top: 18px;
    padding-left: 18px;
}

.status-label {
    color: var(--muted);
    font-size: 10px;
    letter-spacing: 0.14em;
}

.status-pill {
    display: inline-flex;
    align-items: center;
    gap: 7px;
    padding: 4px 10px;
    border: 1px solid var(--brand);
    background: var(--brand-soft);
    color: var(--brand);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.12em;
}

.status-pill i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--brand);
    box-shadow: 0 0 7px var(--brand);
    animation: led-blink 1.8s ease-in-out infinite;
}

.status-note {
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.14em;
    opacity: 0.75;
}

/* ==================== 登录面板 ==================== */
.login-card {
    position: relative;
    padding: 0 30px;
    border: 1px solid var(--card-edge);
    background: var(--card);
    box-shadow:
        var(--shadow),
        inset 0 1px 0 rgba(255, 255, 255, 0.1);
    animation: rise 0.85s 0.16s cubic-bezier(0.2, 0.7, 0.2, 1) both;
}

.login-card.is-shaking {
    animation: card-shake 0.4s ease;
}

@keyframes card-shake {

    0%,
    100% {
        transform: translateX(0);
    }

    20% {
        transform: translateX(-7px);
    }

    40% {
        transform: translateX(6px);
    }

    60% {
        transform: translateX(-4px);
    }

    80% {
        transform: translateX(3px);
    }
}

.card-topline {
    position: absolute;
    top: -1px;
    left: 50%;
    width: 56%;
    height: 1px;
    background: linear-gradient(90deg, transparent, var(--brand), transparent);
    transform: translateX(-50%);
    box-shadow: 0 0 12px var(--brand);
}

.corner {
    position: absolute;
    width: 14px;
    height: 14px;
    border: 0 solid var(--brand);
    opacity: 0.85;
}

.corner.tl {
    top: -1px;
    left: -1px;
    border-width: 2px 0 0 2px;
}

.corner.tr {
    top: -1px;
    right: -1px;
    border-width: 2px 2px 0 0;
}

.corner.bl {
    bottom: -1px;
    left: -1px;
    border-width: 0 0 2px 2px;
}

.corner.br {
    right: -1px;
    bottom: -1px;
    border-width: 0 2px 2px 0;
}

.card-status {
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 11px 0;
    border-bottom: 1px dashed var(--line);
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.12em;
}

.status-leds {
    display: inline-flex;
    gap: 5px;
}

.led {
    width: 5px;
    height: 5px;
    border-radius: 50%;
}

.led.pwr {
    background: #3fd18a;
    box-shadow: 0 0 7px #3fd18a;
}

.led.link {
    background: var(--amber);
    box-shadow: 0 0 7px var(--amber);
    animation: led-blink 1.5s ease-in-out infinite;
}

.led.crypt {
    background: var(--brand);
    box-shadow: 0 0 7px var(--brand);
    animation: led-blink 2.4s 0.4s ease-in-out infinite;
}

@keyframes led-blink {
    0%,
    100% {
        opacity: 1;
    }

    50% {
        opacity: 0.25;
    }
}

.status-text {
    overflow: hidden;
    flex: 1;
    white-space: nowrap;
    text-overflow: ellipsis;
}

.status-code {
    color: var(--brand);
    white-space: nowrap;
}

.card-head {
    padding: 24px 0 0;
    animation: rise 0.7s 0.26s both;
}

.eyebrow {
    margin: 0 0 6px;
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.2em;
}

.card-head h2 {
    margin: 0;
    font-size: 26px;
    font-weight: 700;
    letter-spacing: 0.1em;
}

.subtitle {
    margin: 8px 0 0;
    color: var(--muted);
    font-size: 11px;
    letter-spacing: 0.06em;
}

/* 席位切换 = 信道选择 */
.channel-switch {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 10px;
    margin: 20px 0 18px;
    animation: rise 0.7s 0.32s both;
}

.channel-btn {
    position: relative;
    display: flex;
    flex-direction: column;
    gap: 6px;
    padding: 10px 12px;
    border: 1px solid var(--line);
    background: transparent;
    color: var(--muted);
    cursor: pointer;
    text-align: left;
    transition: border-color 0.18s ease, background 0.18s ease, color 0.18s ease;
}

.channel-btn::after {
    position: absolute;
    top: -1px;
    left: 12px;
    width: 0;
    height: 2px;
    background: var(--brand);
    content: '';
    transition: width 0.2s ease;
}

.channel-btn:hover {
    border-color: var(--brand);
    color: var(--ink);
}

.channel-btn.active {
    border-color: var(--brand);
    background: var(--brand-soft);
    color: var(--ink);
    box-shadow: inset 0 0 20px var(--brand-soft);
}

.channel-btn.active::after {
    width: calc(100% - 24px);
    box-shadow: 0 0 8px var(--brand);
}

.ch-top {
    display: flex;
    align-items: center;
    justify-content: space-between;
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.14em;
}

.ch-no {
    color: var(--brand);
}

.ch-en {
    opacity: 0.7;
}

.ch-name {
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.12em;
}

/* 表单 */
.login-form {
    display: flex;
    flex-direction: column;
    gap: 12px;
    animation: rise 0.7s 0.4s both;
}

.field {
    display: flex;
    flex-direction: column;
    gap: 6px;
}

.field-label {
    color: var(--muted);
    font-size: 11px;
    letter-spacing: 0.1em;
}

.field-label em {
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    font-style: normal;
    letter-spacing: 0.16em;
    opacity: 0.75;
}

.input-wrap {
    display: flex;
    height: 42px;
    align-items: center;
    gap: 8px;
    padding: 0 8px 0 11px;
    border: 1px solid var(--line);
    background: var(--field);
    transition: border-color 0.18s ease, box-shadow 0.18s ease;
}

.input-wrap:focus-within {
    border-color: var(--brand);
    box-shadow: 0 0 0 3px var(--brand-soft), 0 0 18px var(--brand-soft);
}

.input-wrap.has-error {
    border-color: var(--danger);
    box-shadow: 0 0 0 3px rgba(184, 68, 58, 0.12);
}

.input-icon {
    flex: none;
    color: var(--muted);
    font-size: 15px;
    transition: color 0.18s ease;
}

.input-wrap:focus-within .input-icon {
    color: var(--brand);
}

.input-wrap input {
    min-width: 0;
    flex: 1;
    height: 100%;
    padding: 0;
    border: 0;
    background: transparent;
    color: var(--ink);
    font-size: 13px;
    letter-spacing: 0.04em;
    outline: none;
}

.input-wrap input::placeholder {
    color: var(--muted);
    opacity: 0.55;
}

.input-wrap input:disabled {
    cursor: not-allowed;
    opacity: 0.6;
}

.pwd-toggle {
    display: inline-flex;
    width: 30px;
    height: 30px;
    flex: none;
    align-items: center;
    justify-content: center;
    border: 0;
    border-radius: 2px;
    background: transparent;
    color: var(--muted);
    cursor: pointer;
    font-size: 15px;
    transition: color 0.16s ease, background 0.16s ease;
}

.pwd-toggle:hover {
    background: var(--brand-soft);
    color: var(--brand);
}

.pwd-toggle:focus-visible {
    outline: 1px solid var(--brand);
    outline-offset: 1px;
}

.field-error {
    color: var(--danger);
    font-size: 11px;
}

.role-tip {
    margin: 2px 0 0;
    color: var(--muted);
    font-size: 11px;
    line-height: 1.6;
}

.role-tip::before {
    margin-right: 6px;
    color: var(--brand);
    content: '//';
    font-family: var(--font-mono, 'Consolas', monospace);
}

.form-error {
    margin: 0;
    padding: 7px 10px;
    border-left: 2px solid var(--danger);
    background: rgba(184, 68, 58, 0.1);
    color: var(--danger);
    font-size: 11px;
}

.submit-btn {
    position: relative;
    display: flex;
    height: 44px;
    align-items: center;
    justify-content: center;
    gap: 8px;
    margin-top: 2px;
    overflow: hidden;
    border: 1px solid var(--brand-strong);
    background: var(--brand);
    color: var(--on-brand);
    cursor: pointer;
    font-size: 13px;
    letter-spacing: 0.26em;
    clip-path: polygon(0 0, calc(100% - 13px) 0, 100% 13px, 100% 100%, 13px 100%, 0 calc(100% - 13px));
    box-shadow: 0 8px 22px var(--glow-brand);
    transition: background 0.18s ease, transform 0.12s ease, box-shadow 0.18s ease;
}

.submit-btn::after {
    position: absolute;
    top: 0;
    bottom: 0;
    left: -42%;
    width: 34%;
    background: linear-gradient(90deg, transparent, rgba(255, 255, 255, 0.4), transparent);
    content: '';
    transform: skewX(-18deg);
    transition: left 0.55s ease;
}

.submit-btn:hover:not(:disabled) {
    background: var(--brand-strong);
    box-shadow: 0 10px 28px var(--glow-brand);
}

.submit-btn:hover:not(:disabled)::after {
    left: 118%;
}

.submit-btn:active:not(:disabled) {
    transform: translateY(1px);
}

.submit-btn:disabled {
    cursor: progress;
    opacity: 0.82;
}

.submit-icon {
    font-size: 16px;
}

.submit-text {
    padding-left: 0.26em;
}

.spinner {
    width: 13px;
    height: 13px;
    border: 2px solid rgba(255, 255, 255, 0.35);
    border-top-color: currentColor;
    border-radius: 50%;
    animation: spin 0.8s linear infinite;
}

@keyframes spin {
    to {
        transform: rotate(360deg);
    }
}

.dot-wave {
    display: inline-flex;
    gap: 4px;
}

.dot-wave i {
    width: 3px;
    height: 3px;
    border-radius: 50%;
    background: currentColor;
    animation: dot-wave 1s ease-in-out infinite;
}

.dot-wave i:nth-child(2) {
    animation-delay: 0.15s;
}

.dot-wave i:nth-child(3) {
    animation-delay: 0.3s;
}

@keyframes dot-wave {

    0%,
    100% {
        opacity: 0.2;
        transform: translateY(0);
    }

    50% {
        opacity: 1;
        transform: translateY(-3px);
    }
}

.login-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin: 22px -30px 0;
    padding: 11px 30px;
    border-top: 1px solid var(--line);
    color: var(--muted);
    font-family: var(--font-mono, 'Consolas', monospace);
    font-size: 9px;
    letter-spacing: 0.1em;
    animation: rise 0.7s 0.48s both;
}

.foot-link {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    color: var(--brand);
}

.foot-link i {
    width: 4px;
    height: 4px;
    border-radius: 50%;
    background: var(--brand);
    box-shadow: 0 0 6px var(--brand);
    animation: led-blink 2s ease-in-out infinite;
}

/* 主题浮标 */
.theme-float {
    position: fixed;
    right: 20px;
    bottom: 20px;
    z-index: 3;
    display: flex;
    height: 32px;
    align-items: center;
    gap: 7px;
    padding: 0 12px;
    border: 1px solid var(--line);
    border-radius: 2px;
    background: var(--card);
    color: var(--muted);
    cursor: pointer;
    font-size: 11px;
    letter-spacing: 0.08em;
    transition: color 0.18s ease, border-color 0.18s ease;
}

.theme-float:hover {
    border-color: var(--brand);
    color: var(--brand);
}

.theme-float .el-icon {
    font-size: 14px;
}

@keyframes rise {
    from {
        opacity: 0;
        transform: translateY(26px);
    }

    to {
        opacity: 1;
        transform: translateY(0);
    }
}

/* ==================== 响应式 ==================== */
@media (max-width: 1024px) {
    .console {
        grid-template-columns: minmax(0, 1fr) minmax(340px, 400px);
        gap: 36px;
        padding: 40px 4vw;
    }

    .brand-title span {
        font-size: clamp(36px, 5.6vw, 58px);
    }
}

@media (max-width: 880px) {
    .console {
        max-width: 520px;
        grid-template-columns: minmax(0, 1fr);
        gap: 26px;
        padding: 36px 20px 56px;
    }

    .brand-panel {
        text-align: center;
    }

    .brand-head {
        justify-content: center;
        margin-bottom: 16px;
    }

    .brand-title span {
        font-size: clamp(34px, 10vw, 48px);
    }

    .brand-desc {
        margin: 12px auto 20px;
    }

    .clock-panel,
    .status-panel {
        max-width: 100%;
        padding-left: 14px;
        text-align: left;
    }

    .clock-progress {
        left: 14px;
    }

    .scene-radar {
        top: 4vh;
        right: -12vw;
        width: 70vw;
        height: 70vw;
        opacity: 0.32;
    }

    .login-card {
        margin: 0 auto;
    }
}

@media (max-width: 520px) {
    .login-card {
        padding: 0 20px;
    }

    .login-foot {
        margin-right: -20px;
        margin-left: -20px;
        padding: 10px 20px;
    }

    .card-head h2 {
        font-size: 22px;
    }

    .status-code {
        display: none;
    }

    .theme-float {
        right: 12px;
        bottom: 12px;
    }
}

/* 尊重系统减少动画设置 */
@media (prefers-reduced-motion: reduce) {

    .brand-panel,
    .login-card,
    .card-head,
    .channel-switch,
    .login-form,
    .login-foot {
        animation: none;
    }

    .scene-grid,
    .radar-sweep,
    .scene-spectrum i,
    .scene-scan,
    .radar-contact,
    .led,
    .chip-dot,
    .foot-link i {
        animation: none;
    }

    .clock-progress i {
        transition: none;
    }
}
</style>
