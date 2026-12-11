<template>
    <div class="forbidden-page">
        <div class="forbidden-card">
            <i class="corner tl"></i>
            <i class="corner tr"></i>
            <i class="corner bl"></i>
            <i class="corner br"></i>

            <p class="code">403</p>
            <h1>无访问权限</h1>
            <p class="desc">
                当前身份为「{{ roleLabel }}」，无权访问该页面。<br />
                请切换到对应身份后重试。
            </p>

            <div class="actions">
                <button type="button" class="ghost-btn" @click="goLanding">返回我的工作台</button>
                <button type="button" class="solid-btn" @click="relogin">切换身份登录</button>
            </div>

            <p class="sys-sign">SINCGARS 电台软件系统 · 安全策略拦截</p>
        </div>
    </div>
</template>

<script setup>
import { computed } from 'vue'
import { useRouter } from 'vue-router'
import { useAuthStore } from '@/store/auth'

const router = useRouter()
const auth = useAuthStore()

const roleLabel = computed(() => {
    if (auth.role === 'admin') return '管理员'
    if (auth.role === 'operator') return '操作员'
    return '未登录'
})

function goLanding() {
    router.replace(auth.landingPath)
}

function relogin() {
    auth.logout()
    router.replace('/login')
}
</script>

<style scoped>
.forbidden-page {
    display: flex;
    min-height: 100vh;
    align-items: center;
    justify-content: center;
    padding: 24px;
    background:
        radial-gradient(80% 60% at 50% 0%, rgba(90, 140, 170, 0.16), transparent 60%),
        var(--bg-main, #eaf2fa);
    color: var(--text-main, #1d2a33);
}

.forbidden-card {
    position: relative;
    width: min(440px, 100%);
    padding: 44px 38px 38px;
    border: 1px solid var(--border-color, #c8d8e6);
    background: var(--card-bg-color, #f6fbff);
    box-shadow: 0 24px 60px rgba(18, 42, 62, 0.14);
    text-align: center;
}

.corner {
    position: absolute;
    width: 12px;
    height: 12px;
    border: 0 solid var(--primary-color, var(--brand-color));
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

.code {
    margin: 0;
    color: var(--primary-color, var(--brand-color));
    font-family: Consolas, 'JetBrains Mono', monospace;
    font-size: 44px;
    letter-spacing: 0.12em;
    opacity: 0.85;
}

h1 {
    margin: 6px 0 12px;
    font-size: 19px;
    letter-spacing: 0.1em;
}

.desc {
    margin: 0 0 24px;
    color: var(--text-sub, #5f7488);
    font-size: 12px;
    line-height: 1.9;
}

.actions {
    display: flex;
    gap: 10px;
}

.actions button {
    flex: 1;
    height: 36px;
    border-radius: 2px;
    cursor: pointer;
    font-size: 12px;
    letter-spacing: 0.08em;
    transition: background 0.16s ease, color 0.16s ease;
}

.ghost-btn {
    border: 1px solid var(--border-color, #c8d8e6);
    background: transparent;
    color: var(--text-main, #1d2a33);
}

.ghost-btn:hover {
    border-color: var(--primary-color, var(--brand-color));
    color: var(--primary-color, var(--brand-color));
}

.solid-btn {
    border: 1px solid var(--primary-color, var(--brand-color));
    background: var(--primary-color, var(--brand-color));
    color: var(--text-on-brand);
}

.solid-btn:hover {
    filter: brightness(1.06);
}

.sys-sign {
    margin: 26px 0 0;
    padding-top: 14px;
    border-top: 1px solid var(--border-soft);
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 10px;
    letter-spacing: 0.1em;
}
</style>
