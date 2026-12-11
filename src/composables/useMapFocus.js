import { ref } from 'vue'

// 跨组件指令：通讯记录中的位置消息 → 网络拓扑地图定位
const focusRequest = ref(null)
let sequence = 0

export function useMapFocus() {
    function focusMessageLocation(payload) {
        if (!payload) return
        focusRequest.value = { ...payload, seq: ++sequence }
    }

    /** 清除地图上的位置上报定位与高亮 */
    function clearMessageLocation() {
        focusRequest.value = { clear: true, seq: ++sequence }
    }

    return { focusRequest, focusMessageLocation, clearMessageLocation }
}
