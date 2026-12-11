<template>
    <teleport to="body">
        <div class="station-mask" @click.self="close">
            <div class="station-card">
                <header class="station-head">
                    <div class="station-ident">
                        <strong>{{ radio.name }}</strong>
                        <small>编号 {{ radio.code }} · {{ radio.model }}</small>
                    </div>
                    <span class="station-state" :class="radio.status">
                        <i></i>{{ radio.status === 'online' ? '在线' : '离线' }}
                    </span>
                </header>

                <div class="station-params">
                    <div v-for="item in params" :key="item.label" class="station-param">
                        <em>{{ item.label }}</em>
                        <span>{{ item.value }}</span>
                    </div>
                </div>

                <div class="station-link" :class="radio.status">
                    <i></i>{{ radio.link }}
                </div>

                <footer class="station-foot">
                    <button type="button" class="station-btn" @click="close">关闭</button>
                    <button type="button" class="station-btn is-primary" @click="call">
                        <el-icon><Phone /></el-icon>发起呼叫
                    </button>
                </footer>
            </div>
        </div>
    </teleport>
</template>

<script setup>
import { computed } from 'vue'
import { Phone } from '@element-plus/icons-vue'

const props = defineProps({
    radio: { type: Object, required: true },
})
const emit = defineEmits(['close', 'call'])

function close() {
    emit('close')
}

function call() {
    emit('call', props.radio)
}

// 信息卡 8 项参数
const params = computed(() => [
    { label: '频段', value: props.radio.band },
    { label: '频率', value: props.radio.freq },
    { label: '速率', value: props.radio.rate },
    { label: '调制', value: props.radio.modulation },
    { label: '跳频集', value: props.radio.hopset },
    { label: '误码率', value: props.radio.ber },
    { label: '最后通联时间', value: props.radio.lastComm },
    { label: '密钥模式', value: props.radio.keyMode },
])
</script>

<style scoped>
.station-mask {
    position: fixed;
    inset: 0;
    z-index: 3500;
    display: grid;
    background: rgba(8, 26, 44, 0.42);
    place-items: center;
}

.station-card {
    width: 392px;
    max-width: 92vw;
    overflow: hidden;
    border: 1px solid var(--border-color);
    border-radius: 4px;
    background: #f4f9ff;
    box-shadow: 0 18px 48px rgba(16, 42, 68, 0.28);
}

.station-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    padding: 11px 14px;
    border-bottom: 1px solid var(--border-color);
    background: var(--panel-header-bg);
    color: var(--panel-header-text);
}

.station-ident {
    display: flex;
    min-width: 0;
    flex-direction: column;
    gap: 2px;
}

.station-ident strong {
    font-size: 14px;
    font-weight: 700;
    letter-spacing: 0.03em;
}

.station-ident small {
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 11px;
    opacity: 0.86;
}

.station-state {
    display: inline-flex;
    flex: none;
    align-items: center;
    gap: 5px;
    padding: 2px 8px;
    border: 1px solid var(--panel-header-line);
    border-radius: var(--radius-sm);
    background: transparent;
    font-size: 11px;
}

.station-state i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: #2fd36a;
}

.station-state.offline i {
    background: #ff6b6b;
}

.station-params {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 1px;
    padding: 12px 14px;
    background: var(--border-soft);
}

.station-param {
    display: flex;
    flex-direction: column;
    gap: 3px;
    padding: 7px 9px;
    background: var(--panel-bg);
}

.station-param em {
    color: var(--text-muted);
    font-size: 11px;
    font-style: normal;
    letter-spacing: 0.03em;
}

.station-param span {
    color: #1f3b52;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace;
    font-size: 12px;
    font-weight: 600;
}

.station-link {
    display: flex;
    align-items: center;
    gap: 6px;
    margin: 0 14px;
    padding: 7px 10px;
    border-left: 3px solid var(--brand-color);
    background: var(--brand-soft);
    color: var(--brand-strong);
    font-size: 11px;
}

.station-link i {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--brand-color);
}

.station-link.offline {
    border-left-color: #e04b4b;
    background: rgba(224, 75, 75, 0.1);
    color: #a62f2f;
}

.station-link.offline i {
    background: #e04b4b;
}

.station-foot {
    display: flex;
    align-items: center;
    justify-content: flex-end;
    gap: 8px;
    padding: 12px 14px;
}

.station-btn {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    height: 28px;
    padding: 0 14px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius-sm);
    background: var(--input-bg);
    color: var(--text-main);
    cursor: pointer;
    font-size: 12px;
    transition: border-color 0.16s ease, color 0.16s ease, background 0.16s ease;
}

.station-btn:hover {
    border-color: var(--brand-color);
    color: var(--brand-color);
}

.station-btn.is-primary {
    border-color: var(--brand-color);
    background: var(--brand-color);
    color: var(--text-on-brand);
}

.station-btn.is-primary:hover {
    background: #1f6ad0;
    color: #fff;
}
</style>
