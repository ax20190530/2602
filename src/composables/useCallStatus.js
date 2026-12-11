import { reactive } from 'vue'

// 全局通联状态：输入区按住讲话 / 实时接收对讲 / 实时模式，供顶栏状态徽标与地图跨组件读取
const callStatus = reactive({ transmitting: false, receiving: false, liveMode: false })

export function useCallStatus() {
    function setTransmitting(value) {
        callStatus.transmitting = Boolean(value)
    }

    function setReceiving(value) {
        callStatus.receiving = Boolean(value)
    }

    function setLiveMode(value) {
        callStatus.liveMode = Boolean(value)
    }

    function resetCallStatus() {
        callStatus.transmitting = false
        callStatus.receiving = false
        callStatus.liveMode = false
    }

    return { callStatus, setTransmitting, setReceiving, setLiveMode, resetCallStatus }
}
