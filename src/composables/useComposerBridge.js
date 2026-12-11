import { ref } from 'vue'

// 跨组件指令：地图点击电台后，把呼号 @ 到对话框输入区
const pendingMention = ref(null)
let sequence = 0

export function useComposerBridge() {
    function mentionRadio(name) {
        if (!name) return
        pendingMention.value = { name, seq: ++sequence }
    }

    function consumeMention() {
        pendingMention.value = null
    }

    return { pendingMention, mentionRadio, consumeMention }
}
