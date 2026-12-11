<template>
    <div class="panel network-panel" data-fullscreen-panel>
        <div class="panel-header"><span>📶 网络拓扑</span><span class="badge-blue">● {{ onlineRadioCount }} / {{ radioStations.length }} 在线</span><PanelFullscreen /></div>
        <div class="map-container">
            <MapComponent height="100%" needToolbar hide-fullscreen :location="location"
                :table1Data="table1Data" :radioStations="radioStations" ref="mapRef" />
        </div>
    </div>
</template>
<script setup>
import PanelFullscreen from './PanelFullscreen.vue'
import MapComponent from './MapComponent.vue'
import { ref, computed, onMounted } from 'vue'
import { listRadios } from '@/api/radioComm'
import { mapRadio } from '@/composables/useRadioChat'

const mapRef = ref(null)
const location = ref({
    "longitude": 121.666,
    "latitude": 39.33,
    "altitude": 0.6,
    "satelliteId": 5,
    "id": 67
})

// 电台列表：来自后端 GET /radios/list，坐标直接使用后端下发的经纬度
const radioStations = ref([])

async function loadRadios() {
    try {
        const data = await listRadios()
        radioStations.value = Array.isArray(data) ? data.map(mapRadio) : []
    } catch (error) {
        // 接口失败展示空态，不使用伪造数据
        radioStations.value = []
        console.warn('[networkMap] 电台列表加载失败', error)
    }
}

onMounted(loadRadios)

const onlineRadioCount = computed(() => radioStations.value.filter(radio => radio.status === 'online').length)

const table1Data = ref([])
const handleMarkFn = () => {
    table1Data.value = [{
        "id": 411440,
        "satelliteId": "5",
        "systemType": 0,
        "startTime": "2026-08-22 10:20:37",
        "utcTime": "2026-08-22T02:20:37",
        "endTime": "2026-08-22T02:20:37",
        "fwdFreq": "1549625000",
        "retFreq": "0",
        "spotBeamId": 241,
        "direction": 0,
        "ueClass": 0,
        "cipheringFlag": 0,
        "imsi": "901112112678161",
        "tmsi": "",
        "imei": "",
        "lac": "20F1",
        "rac": "01",
        "callingNumber": "870776952987",
        "calledNumber": "",
        "longitude": "\r\n121.58341884613037",
        "latitude": "31.349723339080811",
        "strictLevel": 0,
        "commId": "B0512022026082202203700276",
        "userId": "B052026082202203200199",
        "commType": 12,
        "messageType": 2,
        "createTime": "2026-09-11T15:28:53",
        "isRead": 1,
        "flag": null,
        "readUserId": null,
        "parentCommId": null,
        "strictSource": null,
        "contactDuration": null,
        "terminalPhone": "",
        "voice": null,
        "sms": {
            "id": 24651,
            "commId": "B0512022026082202203700276",
            "content": "阿,A",
            "centerNumber": "870772001799",
            "sendTime": "24030208450500",
            "createTime": "2026-09-11T15:28:53"
        },
        "position": null,
        "remark": {
            "id": 2099322580493877200,
            "commId": "B0512022026082202203700276",
            "createTime": null,
            "updateTime": null,
            "userId": 11,
            "isSend": 0
        },
        "ip": null,
        "processDuration": null,
        "whitelistAndBlacklist": null,
        "alias": null,
        "icon": "📍",
        "color": "#67C23A",
        "table": "table1"
    }]
    setTimeout(() => {
        mapRef.value.highlightMapMarker(411440, 'table1')
        mapRef.value.zoomToLocation('\r\n121.58341884613037', '31.349723339080811', 10, 800)
    }, 500)
}
defineExpose({
    handleMarkFn
})
</script>
<style scoped>
.badge-blue {
    background: var(--panel-bg);
    color: var(--brand-color);
    padding: 2px 8px;
    border: 1px solid var(--border-color);
    border-radius: var(--radius);
    font-family: var(--font-mono);
    font-size: 12px;
    font-weight: normal;
}

.network-panel:fullscreen { height: 100vh !important; width: 100vw; }
.network-panel .badge-blue { margin-left: auto; }
.network-panel {
    height: 310px;
    min-height: 310px;
    flex: none;
    display: flex;
    flex-direction: column;
}

.map-container {
    position: relative;
    flex: 1;
    min-height: 0;
    overflow: hidden;
    background: var(--bg-color);
}

.pulse {
    position: absolute;
    width: 40px;
    height: 40px;
    border-radius: 50%;
    background: rgba(245, 108, 108, 0.4);
    animation: pulse 1.5s infinite;
    z-index: 1;
}

@keyframes pulse {
    0% {
        transform: scale(0.5);
        opacity: 1;
    }

    100% {
        transform: scale(1.5);
        opacity: 0;
    }
}
</style>