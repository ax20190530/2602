<template>
    <teleport to="body">
        <transition name="gl-fade">
            <div v-if="visible" class="global-loading" role="status" aria-live="polite">
                <div class="gl-grid" aria-hidden="true"></div>

                <div class="gl-box">
                    <span class="gl-mark" aria-hidden="true"></span>
                    <p class="gl-title">{{ title }}</p>
                    <p class="gl-sub">ESTABLISHING LINK</p>

                    <div class="gl-bar" aria-hidden="true">
                        <i></i>
                    </div>

                    <p class="gl-text">
                        {{ loadingText }}
                        <span class="gl-dots" aria-hidden="true"><i></i><i></i><i></i></span>
                    </p>
                </div>
            </div>
        </transition>
    </teleport>
</template>

<script setup>
import { useGlobalLoading } from '@/composables/useGlobalLoading'

defineProps({
    /** 遮罩上方的系统名称 */
    title: { type: String, default: 'SINCGARS 电台软件系统' },
})

const { visible, loadingText } = useGlobalLoading()
</script>

<style scoped>
.global-loading {
    position: fixed;
    inset: 0;
    z-index: 3000;
    display: flex;
    align-items: center;
    justify-content: center;
    /* 跟随主题底色，暗色自动变深，无需额外覆盖规则 */
    background: color-mix(in srgb, var(--bg-color) 93%, transparent);
}

/* 背景网格：径向遮罩渐隐，避免整屏噪点 */
.gl-grid {
    position: absolute;
    inset: 0;
    background-image:
        linear-gradient(var(--bg-grid) 1px, transparent 1px),
        linear-gradient(90deg, var(--bg-grid) 1px, transparent 1px);
    background-size: 56px 56px;
    -webkit-mask-image: radial-gradient(58% 58% at 50% 50%, #000 10%, transparent 78%);
    mask-image: radial-gradient(58% 58% at 50% 50%, #000 10%, transparent 78%);
}

.gl-box {
    position: relative;
    display: flex;
    width: 320px;
    flex-direction: column;
    align-items: center;
    padding: 26px 30px 22px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    background: var(--panel-bg);
    box-shadow: var(--shadow-panel);
}

/* 品牌竖条 */
.gl-mark {
    width: 4px;
    height: 26px;
    border-radius: 1px;
    background: var(--brand-color);
    box-shadow: 0 0 12px var(--brand-glow);
    animation: gl-mark-pulse 1.4s ease-in-out infinite;
}

.gl-title {
    margin: 12px 0 0;
    color: var(--text-main);
    font-size: 14px;
    font-weight: 700;
    letter-spacing: 0.16em;
    text-shadow: var(--title-glow);
    white-space: nowrap;
}

.gl-sub {
    margin: 6px 0 0;
    color: var(--text-muted);
    font-family: var(--font-mono);
    font-size: 9px;
    letter-spacing: 0.28em;
}

/* 不定长进度条 */
.gl-bar {
    position: relative;
    width: 100%;
    height: 2px;
    margin-top: 18px;
    overflow: hidden;
    background: var(--border-soft);
}

.gl-bar i {
    position: absolute;
    top: 0;
    bottom: 0;
    left: -40%;
    width: 40%;
    background: linear-gradient(90deg, transparent, var(--brand-color), transparent);
    animation: gl-sweep 1.15s ease-in-out infinite;
}

.gl-text {
    display: flex;
    align-items: center;
    gap: 8px;
    margin: 14px 0 0;
    color: var(--text-sub);
    font-size: 11px;
    letter-spacing: 0.1em;
}

.gl-dots {
    display: inline-flex;
    gap: 4px;
}

.gl-dots i {
    width: 3px;
    height: 3px;
    border-radius: 50%;
    background: var(--brand-color);
    animation: gl-dot 1s ease-in-out infinite;
}

.gl-dots i:nth-child(2) { animation-delay: 0.15s; }
.gl-dots i:nth-child(3) { animation-delay: 0.3s; }

@keyframes gl-mark-pulse {
    0%, 100% { opacity: 1; }
    50% { opacity: 0.35; }
}

@keyframes gl-sweep {
    0% { left: -40%; }
    100% { left: 100%; }
}

@keyframes gl-dot {
    0%, 100% { opacity: 0.2; transform: translateY(0); }
    50% { opacity: 1; transform: translateY(-2px); }
}

/* 进出场 */
.gl-fade-enter-active,
.gl-fade-leave-active {
    transition: opacity 0.18s ease;
}

.gl-fade-enter-from,
.gl-fade-leave-to {
    opacity: 0;
}

.gl-fade-enter-active .gl-box,
.gl-fade-leave-active .gl-box {
    transition: transform 0.18s ease;
}

.gl-fade-enter-from .gl-box {
    transform: translateY(6px);
}

/* 尊重系统“减少动态效果” */
@media (prefers-reduced-motion: reduce) {
    .gl-mark,
    .gl-bar i,
    .gl-dots i {
        animation: none;
    }

    .gl-bar i {
        left: 0;
        width: 100%;
        opacity: 0.5;
    }
}
</style>
