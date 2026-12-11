// 网络拓扑上的电台交互指令 —— 某电台发来消息/呼叫时闪烁高亮
import { ref } from 'vue'

// { code, type: 'message' | 'call', timestamp }
const highlightRequest = ref(null)
let seq = 0

export function useRadioHighlight() {
    function highlightRadio(payload) {
        if (!payload?.code) return
        highlightRequest.value = { ...payload, seq: ++seq }
    }
    return { highlightRequest, highlightRadio }
}
