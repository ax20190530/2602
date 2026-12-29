<template>
    <div class="map-wrapper" ref="mapWrapperRef" :style="{ 'height': props.height }">

        <div class="open-layers" id="map" ref="mapRef" role="application"
            aria-label="网络拓扑地图，可点击电台标记查看详情" tabindex="0"></div>

        <!-- 地图工具：测距 / 坐标拾取 -->
        <MapTools v-if="olMapRef" ref="mapToolsRef" :map="olMapRef" @mode-change="handleMapToolModeChange" />

        <div class="radio-legend">
            <span><i class="online"></i>在线 {{ onlineRadioCount }}</span>
            <span><i class="offline"></i>离线 {{ offlineRadioCount }}</span>
        </div>

        <transition name="radio-card">
            <section class="radio-detail-card" v-if="selectedRadio">
                <header>
                    <div class="radio-detail-identity">
                        <span class="radio-detail-icon" :class="selectedRadio.status">
                            <el-icon><Connection /></el-icon>
                        </span>
                        <div><strong>{{ selectedRadio.name }}</strong><small>{{ selectedRadio.model }}</small></div>
                    </div>
                    <button type="button" aria-label="关闭电台详情" @click="selectedRadio = null">
                        <el-icon><Close /></el-icon>
                    </button>
                </header>
                <div class="radio-detail-status" :class="selectedRadio.status">
                    <span><i></i>{{ selectedRadio.status === 'online' ? '在线运行' : '离线' }}</span>
                    <time>最后在线 {{ selectedRadio.lastOnline }}</time>
                </div>
                <dl>
                    <div><dt>IP 地址</dt><dd>{{ selectedRadio.ip }}</dd></div>
                    <div><dt>网络 ID</dt><dd>{{ selectedRadio.networkId }}</dd></div>
                    <div><dt>节点 ID</dt><dd>{{ selectedRadio.nodeId }}</dd></div>
                    <div><dt>GPS 位置</dt><dd>{{ selectedRadio.longitude.toFixed(4) }}°E, {{ selectedRadio.latitude.toFixed(4) }}°N</dd></div>
                    <div class="radio-content-row"><dt>电台信息</dt><dd>{{ selectedRadio.content }}</dd></div>
                </dl>
            </section>
        </transition>
        <!-- 鼠标右键详情 -->
        <div class="ol-popup" id="popup">
            <div class="drop-ev"></div>
            <el-descriptions :title="formPopup.title || '--'" border :column="1">
                <template #extra>
                    <div class="popup-extra">
                        <el-icon class="popup-close" @click="closePopup">
                            <svg-icon name="close" />
                        </el-icon>
                    </div>
                </template>
                <el-descriptions-item v-if="formPopup.type === 1" label="卫星：">{{
                    `${formPopup.satelliteName}${formPopup.satelliteId}` ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 1" label="位置：">{{
                    formPopup.location ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 1" label="主用频率：">{{
                    formPopup.primaryFreq ||
                    formPopup.receiveFreq
                    || '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 1" label="备用频率：">{{
                    formPopup.alternateFreq ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 3" label="波束号：">{{
                    formPopup.spotBeamId ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 3" label="波束类型：">{{
                    formPopup.spotBeamLabel ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 3" label="前向频率：" min-width="95">{{
                    formPopup.lBandFreq ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 3" label="返向频率：">{{
                    formPopup.registerFreq ||
                    '--'
                }}
                </el-descriptions-item>
                <el-descriptions-item v-if="formPopup.type === 3" label="用户数量：">{{
                    formPopup.userNumber ||
                    0
                }}
                </el-descriptions-item>
            </el-descriptions>
        </div>

        <!-- 工具栏（地图右下角） -->
        <div class="map-toolbar" v-if="props.needToolbar">
            <div class="map-view-actions">
                <button type="button" class="map-tool-btn" title="缩放到中国全图" @click="showChinaView">
                    <el-icon><MapLocation /></el-icon><span>全图</span>
                </button>
                <button type="button" class="map-tool-btn" v-if="!hideFullscreen" title="切换全屏" @click="toggleMapFullscreen">
                    <el-icon><FullScreen /></el-icon><span>{{ isMapFullscreen ? '退出' : '全屏' }}</span>
                </button>
            </div>
            <el-button-group class="map-tool-actions">
                <el-button size="small" class="map-tool-btn" :class="{ active: mapToolMode === 'measure' }" title="单击添加测距点，双击结束测距"
                    @click="toggleMeasureTool">
                    <el-icon><Aim /></el-icon><span>测距</span>
                </el-button>
                <el-button size="small" class="map-tool-btn" :class="{ active: mapToolMode === 'pick' }" title="点击地图拾取经纬度"
                    @click="togglePickTool">
                    <el-icon><Location /></el-icon><span>坐标拾取</span>
                </el-button>
            </el-button-group>
            <span class="selected-count" v-if="props.selectedIds.length > 0">
                已选中 <strong>{{ props.selectedIds.length }}</strong> 个目标
            </span>
        </div>

        <!-- 点详情弹窗 -->
        <div class="point-detail-popup" v-if="pointDetailVisible && pointDetailData"
            :style="{ left: pointDetailX + 'px', top: pointDetailY + 'px' }">
            <div class="popup-header">
                <span class="popup-title">📍 轨迹点详情</span>
                <el-button size="small" type="danger" plain @click="closePointDetail">✕</el-button>
            </div>
            <div class="popup-body">
                <div class="popup-row">
                    <span class="label">IMSI</span><span class="value">{{ pointDetailData.imsi }}</span>
                </div>
                <div class="popup-row">
                    <span class="label">目标</span><span class="value">{{ pointDetailData.imsiLabel }}</span>
                </div>
                <div class="popup-row">
                    <span class="label">序号</span><span class="value">{{ pointDetailData.index }} / {{
                        pointDetailData.total
                    }}</span>
                </div>
                <div class="popup-row">
                    <span class="label">经度</span><span class="value">{{ pointDetailData.lng }}</span>
                </div>
                <div class="popup-row">
                    <span class="label">纬度</span><span class="value">{{ pointDetailData.lat }}</span>
                </div>
                <div class="popup-row">
                    <span class="label">时间</span><span class="value time">{{ pointDetailData.time }}</span>
                </div>
                <div class="popup-tags">
                    <el-tag v-if="pointDetailData.isFirst" type="success" size="small">🟢 起点</el-tag>
                    <el-tag v-if="pointDetailData.isLast" type="danger" size="small">🔴 终点</el-tag>
                </div>
            </div>
        </div>
    </div>
</template>
<script setup>
import { ref, shallowRef, onMounted, onBeforeUnmount, watch, reactive, nextTick, computed } from 'vue'
import { ElMessage } from 'element-plus'
import { Aim, Location, MapLocation, Close, FullScreen, Connection } from '@element-plus/icons-vue'
import MapTools from '@/components/MapTools/index.vue'

// ---------- OpenLayers 导入 ----------
import 'ol/ol.css'
import Map from 'ol/Map'
import View from 'ol/View'
import TileLayer from 'ol/layer/Tile'
import { XYZ } from "ol/source";
import VectorLayer from 'ol/layer/Vector'
import VectorSource from 'ol/source/Vector'
import Feature from 'ol/Feature'
import { Overlay } from 'ol'
import Point from 'ol/geom/Point'
import Polygon from 'ol/geom/Polygon'
import { Icon, Style, Fill, Stroke, Circle as CircleStyle, Text } from 'ol/style'
import { fromLonLat, toLonLat } from 'ol/proj'
import { boundingExtent } from 'ol/extent'
import { Draw } from 'ol/interaction'
import { Vector } from "ol/layer";
import { getDistance } from "ol/sphere"; //重点：根据自身位置 生成附近随机
import { getLength } from 'ol/sphere'
import LayerSwitcher from "ol-layerswitcher";
import { stringToJson } from "@/utils/commonUtil";
import { getPolygonStyle } from "@/utils/mapUtil";
import { useRoute } from 'vue-router'
import { isNull } from "@/utils/checksUtils";
import { useCallStatus } from '@/composables/useCallStatus.js'
import { useComposerBridge } from '@/composables/useComposerBridge.js'
import { useMapFocus } from '@/composables/useMapFocus.js'
import { useRadioHighlight } from '@/composables/useRadioHighlight.js'

const { callStatus } = useCallStatus()
const { mentionRadio } = useComposerBridge()
const { focusRequest } = useMapFocus()
const { highlightRequest } = useRadioHighlight()

// Props
const props = defineProps({
    table1Data: {
        type: Array,
        default: () => [],
    },
    table2Data: {
        type: Array,
        default: () => [],
    },
    spotBeamDataG: {
        type: Array,
        default: () => [],
    },
    spotBeamDataB: {
        type: Array,
        default: () => [],
    },
    selectedIds: {
        type: Array,
        default: () => [],
    },
    selectedRowId: {
        type: [Number, String],
        default: null,
    },
    selectedRowTable: {
        type: String,
        default: 'table1',
    },
    activeTab: {
        type: String,
        default: 'table1',
    },
    height: {
        type: String,
        default: '60%'
    },
    needToolbar: {
        type: Boolean,
        default: false
    },
    location: {
        type: Object,
        default: () => { },
    },
    controlBeam: {
        type: Object,
        default: () => { },
    },
    configInfo: {
        type: Object,
        default: () => { },
    },
    hideFullscreen: Boolean,
    fullscreenCard: {
        type: String,
        default: ''
    },
    radioStations: {
        type: Array,
        default: () => []
    }
})

// Emits
const emit = defineEmits([
    'update:selectedIds',
    'update:selectedRowId',
    'update:selectedRowTable',
    'update:activeTab',
    'selection-change',
    'row-select',
    "select-imsi",
    "clear-imsi",
])

// 响应式数据
const mapRef = ref(null)
const mapWrapperRef = ref(null)
const mapToolsRef = ref(null)
const olMapRef = shallowRef(null)
const mapToolMode = ref('none')
const selectedRadio = ref(null)
const isMapFullscreen = ref(false)
const onlineRadioCount = computed(() => props.radioStations.filter(radio => radio.status === 'online').length)
const offlineRadioCount = computed(() => props.radioStations.filter(radio => radio.status !== 'online').length)
// ===== 底图来源（代码层面切换）=====
// 'online'：使用线上公共瓦片；'local'：使用内网瓦片服务
// HTTPS 控制台由 A 机代理内网瓦片，HTTP 保留原来的图源选择。
const useMapProxy = window.location.protocol === 'https:'
const MAP_SOURCE = useMapProxy ? 'local' : 'online'
const DEFAULT_ONLINE_MAP_URL = 'https://tile.openstreetmap.org/{z}/{x}/{y}.png'
// 内网瓦片地址兜底：优先读取 public/config/web.json 的 mapUrlV
const DEFAULT_INTRANET_MAP_URL = `http://${window.location.hostname}:7050/v10`
const mapMode = ref(MAP_SOURCE)
const onlineMapUrl = ref(localStorage.getItem('network-online-map-url') || DEFAULT_ONLINE_MAP_URL)
const onlineMapUrlDraft = ref(onlineMapUrl.value)
const showSourceSettings = ref(false)
const isDrawing = ref(false)
const vectorSource = ref(null)
const vectorLayer = ref(null)
const olPopup = ref(null)
const randomBeamG = ref([])
const polygonList = ref([])
const featureCache = {}; // key: id_table, value: feature
const formPopup = reactive({
    type: '',
    title: '',
    satelliteName: '',
    satelliteId: '',
    location: '',
    primaryFreq: '',
    alternateFreq: '',
    receiveFreq: '',
    userId: '',
    imsi: '',
    signalType: '',
    longitude: '',
    latitude: '',
    spotBeamId: '',
    spotBeamType: '',
    spotBeamLabel: '',
    lBandFreq: '',
    registerFreq: '',
    userNumber: '',
    trajectoryData: [],
    isShow: false,
    model: false
})
// --- 生成缓存key ---
const getCacheKey = (id, table) => {
    return `${id}_${table}`;
};
const formMap = reactive({
    disabled: false,
    id: '',
    satelliteId: '',
    systemType: '',
    longitude: '',
    latitude: '',
    altitude: '',
    sourceType: '',
    satelliteList: [],
    satelliteLocation: [],
    wideDots: [],//宽点波束
    narrowDots: [],//窄点波束
    narrowDotsG: [],//G窄点波束
    cWideDots: [],//控制宽点波束
    cNarrowDots: [],//控制窄点波束
    targetLocation: [],//目标位置
    channelData: [] //控守数据
})




// 中国区域范围（经纬度），用于限制地图缩放与平移范围
const CHINA_EXTENT = [...fromLonLat([73, 17]), ...fromLonLat([135, 54])]

let map = null
let mapResizeObserver = null
let fitAllTimer = null
let mapInteracted = false
let hasInitialFit = false
let baseTileLayer = null
const radioSource = new VectorSource()
const currentPositionSource = new VectorSource()
// 通讯记录中的位置报文定位标记
const messageLocationSource = new VectorSource()
let sourMain = null
// let vectorSource = new VectorSource()
let drawInteraction = null
let selectionLayer = null
let selectionSource = new VectorSource()
let highlightTimer = null
let currentHighlightFeature = null
let isAnimating = false
let featureAll = []
let isUpdating = false;
let updateTimer = null;
let checkFeature = {};

const closePopup = () => {
    if (olPopup.value) olPopup.value.setPosition(undefined)
    formPopup.isShow = false
}


//将所选图标重置为初始颜色
function restartIconColor() {
    if (!checkFeature.ol_uid) {
        return;
    }
    let iconUrl = checkFeature.getStyle().getImage().getSrc();
    checkFeature.setStyle(new Style({
        image: new Icon({
            color: checkFeature.values_.data.unitColor,
            crossOrigin: 'anonymous',
            src: iconUrl,
            scale: 0.1
        })
    }))
    checkFeature = {};
}

// ---------- 创建图标样式 ----------
function createIconStyle(
    iconText,
    color,
    scale = 1,
    opacity = 1,
    isHighlight = false,
    isSelected = false,
) {
    if (!iconText && !color) return
    const canvas = document.createElement('canvas')
    const size = isHighlight ? 72 : isSelected ? 64 : 48
    canvas.width = size
    canvas.height = size
    const ctx = canvas.getContext('2d')

    ctx.clearRect(0, 0, size, size)

    const center = size / 2
    const radius = isHighlight ? 30 : isSelected ? 26 : 20

    if (isSelected && !isHighlight) {
        const gradient = ctx.createRadialGradient(
            center,
            center,
            radius * 0.3,
            center,
            center,
            radius * 2,
        )
        gradient.addColorStop(0, 'rgba(0, 230, 118, 0.3)')
        gradient.addColorStop(0.5, 'rgba(0, 230, 118, 0.1)')
        gradient.addColorStop(1, 'rgba(0, 230, 118, 0)')
        ctx.beginPath()
        ctx.arc(center, center, radius * 2, 0, Math.PI * 2)
        ctx.fillStyle = gradient
        ctx.fill()
    }

    if (isHighlight) {
        const gradient = ctx.createRadialGradient(
            center,
            center,
            radius * 0.5,
            center,
            center,
            radius * 1.8,
        )
        gradient.addColorStop(0, 'rgba(255, 215, 0, 0.4)')
        gradient.addColorStop(0.5, 'rgba(255, 215, 0, 0.2)')
        gradient.addColorStop(1, 'rgba(255, 215, 0, 0)')
        ctx.beginPath()
        ctx.arc(center, center, radius * 1.8, 0, Math.PI * 2)
        ctx.fillStyle = gradient
        ctx.fill()
    }

    const gradient = ctx.createRadialGradient(center - 4, center - 4, 0, center, center, radius)
    gradient.addColorStop(0, color + 'ee')
    gradient.addColorStop(1, color + '88')
    ctx.beginPath()
    ctx.arc(center, center, radius, 0, Math.PI * 2)
    ctx.fillStyle = gradient
    ctx.fill()

    if (isHighlight) {
        ctx.strokeStyle = '#FFD700'
        ctx.lineWidth = 4
    } else if (isSelected) {
        ctx.strokeStyle = '#00E676'
        ctx.lineWidth = 3
        ctx.shadowBlur = 0
        ctx.beginPath()
        ctx.arc(center, center, radius + 4, 0, Math.PI * 2)
        ctx.strokeStyle = 'rgba(0, 230, 118, 0.5)'
        ctx.lineWidth = 2
        ctx.setLineDash([4, 4])
        ctx.stroke()
        ctx.setLineDash([])
    } else {
        ctx.strokeStyle = '#ffffff'
        ctx.lineWidth = 2.5
    }
    ctx.shadowBlur = 0
    ctx.stroke()

    if (isHighlight) {
        ctx.beginPath()
        ctx.arc(center, center, radius + 6, 0, Math.PI * 2)
        ctx.strokeStyle = 'rgba(255, 215, 0, 0.6)'
        ctx.lineWidth = 3
        ctx.setLineDash([8, 8])
        ctx.stroke()
        ctx.setLineDash([])
    }

    ctx.font = `${isHighlight ? 34 : isSelected ? 30 : 24}px "Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji", sans-serif`
    ctx.textAlign = 'center'
    ctx.textBaseline = 'middle'
    ctx.shadowColor = 'rgba(0,0,0,0.3)'
    ctx.shadowBlur = 6
    ctx.fillStyle = '#ffffff'
    ctx.fillText(iconText, center, center + 2)

    const image = canvas.toDataURL()

    return new Style({
        image: new Icon({
            img: canvas,
            imgSize: [size, size],
            scale: scale,
            opacity: opacity,
            anchor: [0.5, 1],
            anchorXUnits: 'fraction',
            anchorYUnits: 'fraction',
        }),
    })
}

const handleNarrowFreq = (spotBeamId) => {
    let obj = {
        lBandFreq: '',
        registerFreq: '',
    }
    if (!spotBeamId) return obj;
    const data = formMap.channelData || []
    data.forEach(item => {
        const bearType = item.bearType || ''
        if (bearType === 15 && item.spotBeamId === spotBeamId) obj.lBandFreq = obj.lBandFreq ? `${obj.lBandFreq},${item.frequency}` : `${item.frequency}`
        if (bearType > 0 && bearType < 12 && item.spotBeamId === spotBeamId) obj.registerFreq = obj.registerFreq ? `${obj.registerFreq},${item.frequency}` : `${item.frequency}`
    })
    return obj;
}

//创建标记
const createMarker = (source, markerStyle, data) => {
    if (!source || !markerStyle || !data) return;
    const marker = new Feature({
        geometry: new Point(fromLonLat([data.longitude, data.latitude])),
        data: data
    })
    marker.setStyle(markerStyle)
    source.addFeature(marker)
    return marker;
}
//处理设备位置：本机电台按软件上报的 GPS 显示
const handleDeviceLocation = (longitude, latitude) => {
    if (isNull(longitude) || isNull(latitude) || !map) return;
    let layer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'deviceLocation') layer = la
    })
    const source = layer?.getSource?.()
    if (!source) return;
    source.clear()
    localRadioFeature = createMarker(source, createLocalRadioStyle(), { longitude, latitude })
}

// ---------- 更新所有标记 ----------
function updateAllMarkers() {
    const allData = [...props.table1Data, ...props.table2Data]
    const features = vectorSource.value.getFeatures()
    features.forEach((f) => {
        const item = f.get('item')
        if (!item) return

        if ((item.latitude && item.longitude && item.latitude >= -90 && item.latitude <= 90 && item.longitude >= -180 && item.longitude <= 180)) {
            const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table
            const isSelected = item.isSelected || false
            f.setStyle(createIconStyle(item.icon, item.color, 1, 1, isHighlight, isSelected))
        }

    })
}

const updateAllMarkers2 = () => {
    if (!vectorSource.value || isUpdating) return;

    // 使用防抖
    if (updateTimer) {
        clearTimeout(updateTimer);
    }

    updateTimer = setTimeout(() => {
        isUpdating = true;

        requestAnimationFrame(() => {
            try {
                const allData = [...props.table1Data, ...props.table2Data];

                // 1. 构建新的数据ID集合
                const newDataIds = {};
                const dataMap = {};

                allData.forEach(item => {
                    const key = getCacheKey(item.id, item.table);
                    newDataIds[key] = true;
                    dataMap[key] = item;
                });

                // 2. 移除已删除的数据（使用对象遍历）
                const featuresToRemove = [];
                Object.keys(featureCache).forEach(key => {
                    if (!newDataIds[key]) {
                        const feature = featureCache[key];
                        if (feature) {
                            featuresToRemove.push(feature);
                        }
                        delete featureCache[key];
                    }
                });

                featuresToRemove.forEach(feature => {
                    vectorSource.value.removeFeature(feature);
                });
                // 3. 更新或添加新数据
                allData.forEach(item => {
                    const key = getCacheKey(item.id, item.table);
                    const existingFeature = featureCache[key];
                    if (!(item.longitude && item.latitude)) return
                    if (existingFeature) {
                        // 更新现有Feature
                        const coords = fromLonLat([item.longitude, item.latitude]);
                        existingFeature.getGeometry().setCoordinates(coords);
                        existingFeature.set('item', item);
                        existingFeature.set('dataId', item.id);
                        existingFeature.set('table', item.table);
                        if ((item.latitude && item.longitude && item.latitude >= -90 && item.latitude <= 90 && item.longitude >= -180 && item.longitude <= 180)) {
                            // 更新样式（如果高亮状态变化）
                            const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table;
                            existingFeature.setStyle(createIconStyle(item.icon, item.color, 1, 1, isHighlight, item.isSelected));
                        }

                    } else {
                        // 创建新Feature（带渐入动画）
                        const feature = createFeatureWithAnimation(item);
                        vectorSource.value.addFeature(feature);
                        featureCache[key] = feature;
                    }
                });

                // 4. 触发重新渲染
                if (map) {
                    map.render();
                }

                // 5. 处理高亮
                if (props.selectedRowId && props.selectedRowTable) {
                    highlightMapMarker(props.selectedRowId, props.selectedRowTable);
                }

            } finally {
                isUpdating = false;
            }
        });
    }, 50); // 50ms防抖
};
// --- 创建带渐入动画的Feature ---
const createFeatureWithAnimation = (item) => {
    const coords = fromLonLat([item.longitude, item.latitude]);
    const feature = new Feature({
        geometry: new Point(coords),
        dataId: item.id,
        table: item.table,
        item: item,
    });

    // 设置初始样式（透明度0，缩放0.1）
    if ((item.latitude && item.longitude && item.latitude >= -90 && item.latitude <= 90 && item.longitude >= -180 && item.longitude <= 180)) {
        const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table;
        feature.setStyle(createIconStyle(item.icon, item.color, 0.1, 0, false, item.isSelected));

        // 启动渐入动画
        animateFeatureAppear(feature, item);

    }


    return feature;
};
// --- Feature渐入动画 ---
const animateFeatureAppear = (feature, item) => {

    const startTime = Date.now();
    const duration = 400;

    const animate = () => {
        const elapsed = Date.now() - startTime;
        const progress = Math.min(elapsed / duration, 1);

        // 缓动函数
        const easeOut = 1 - Math.pow(1 - progress, 3);
        const scale = 0.1 + 0.9 * easeOut;
        const opacity = easeOut;

        const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table;
        feature.setStyle(createIconStyle(item.icon, item.color, scale, opacity, isHighlight, item.isSelected));

        if (progress < 1) {
            requestAnimationFrame(animate);
        } else {
            // 动画完成，使用正常样式
            const finalHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table;
            feature.setStyle(createIconStyle(item.icon, item.color, 1, 1, finalHighlight, item.isSelected));
            map?.render();
        }
    };

    animate();
};

// ---------- 添加标记 ----------
function addMarkerToMap(item) {

    const { longitude, latitude, id, color, icon } = item
    const coords = fromLonLat([longitude, latitude])
    const feature = new Feature({
        geometry: new Point(coords),
        id: id,
        dataId: id,
    })
    feature.set('dataId', id)
    feature.set('item', item)
    feature.set('table', item.table)

    const isHighlight = props.selectedRowId === id && props.selectedRowTable === item.table
    feature.setStyle(createIconStyle(icon, color, 0.1, 0, isHighlight, item.isSelected))
    vectorSource.addFeature(feature)

    let startTime = Date.now()
    const duration = 400
    function animateAppear() {
        const elapsed = Date.now() - startTime
        const progress = Math.min(elapsed / duration, 1)
        const scale = 0.1 + 0.9 * progress
        const opacity = progress

        const isHighlightNow = props.selectedRowId === id && props.selectedRowTable === item.table
        feature.setStyle(createIconStyle(icon, color, scale, opacity, isHighlightNow, item.isSelected))

        if (progress < 1) {
            requestAnimationFrame(animateAppear)
        } else {
            const isHighlightFinal = props.selectedRowId === id && props.selectedRowTable === item.table
            feature.setStyle(createIconStyle(icon, color, 1, 1, isHighlightFinal, item.isSelected))
        }
    }
    animateAppear()
}

// ---------- 高亮标记 ----------
function highlightMapMarker(dataId, tableName) {

    if (currentHighlightFeature) {
        const oldItem = currentHighlightFeature.get('item')

        if (oldItem) {
            currentHighlightFeature.setStyle(
                createIconStyle(oldItem.icon, oldItem.color, 1, 1, false, oldItem.isSelected),
            )
        }
        currentHighlightFeature = null
    }

    if (highlightTimer) {
        clearInterval(highlightTimer)
        highlightTimer = null
    }

    if (!dataId) return

    const features = vectorSource.value.getFeatures()
    let targetFeature = null

    for (const f of features) {
        const fDataId = f.get('dataId')
        const fTable = f.get('table')
        if (fDataId === dataId && fTable === tableName) {
            targetFeature = f
            break
        }
    }

    if (!targetFeature) return

    const item = targetFeature.get('item')
    if (!item) return
    targetFeature.setStyle(createIconStyle(item.icon, item.color, 1.2, 1, true, item.isSelected))
    currentHighlightFeature = targetFeature
    startBlinkAnimation(targetFeature)
}

// ---------- 闪烁 ----------
function startBlinkAnimation(feature) {
    if (!feature) return

    if (highlightTimer) {
        clearInterval(highlightTimer)
        highlightTimer = null
    }

    const item = feature.get('item')
    if (!item) return

    let count = 0
    const maxBlinks = 10

    highlightTimer = setInterval(() => {
        count++
        if (count > maxBlinks) {
            clearInterval(highlightTimer)
            highlightTimer = null

            const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table
            feature.setStyle(
                createIconStyle(
                    item.icon,
                    item.color,
                    isHighlight ? 1.2 : 1,
                    1,
                    isHighlight,
                    item.isSelected,
                ),
            )
            return
        }

        const isEven = count % 2 === 0
        const scale = isEven ? 1.4 : 1.0
        const opacity = isEven ? 1 : 0.6
        feature.setStyle(createIconStyle(item.icon, item.color, scale, opacity, true, item.isSelected))
    }, 150)
}

// ---------- 地图定位 ----------
function zoomToLocation(lng, lat, zoom = 10, duration = 800) {
    if (!map) return

    if (isAnimating) {
        map.getView().cancelAnimations()
    }

    isAnimating = true
    const view = map.getView()
    const targetCenter = fromLonLat([lng, lat])

    view.animate(
        {
            center: targetCenter,
            zoom: zoom,
            duration: duration,
            easing: function (t) {
                return 1 - Math.pow(1 - t, 3)
            },
        },
        function () {
            isAnimating = false
        },
    )
}

// ---------- 定位到框选区域中心 ----------
function zoomToBounds(bounds, duration = 800) {
    if (!map || !bounds) return

    const { minLng, minLat, maxLng, maxLat } = bounds
    const centerLng = (minLng + maxLng) / 2
    const centerLat = (minLat + maxLat) / 2
    const maxDiff = Math.max(maxLng - minLng, maxLat - minLat)

    // 🔥 框选后放大定位 - 整体提高 3 级，让框选区域显示更大
    let zoom = 10 // 基础放大级别提高
    if (maxDiff < 0.005)
        zoom = 17 // 非常小的范围 -> 放很大
    else if (maxDiff < 0.01) zoom = 11
    else if (maxDiff < 0.03) zoom = 10
    else if (maxDiff < 0.06) zoom = 9
    else if (maxDiff < 0.12) zoom = 8
    else if (maxDiff < 0.25) zoom = 7
    else if (maxDiff < 0.5) zoom = 6
    else if (maxDiff < 1.0) zoom = 5
    else zoom = 4

    if (isAnimating) {
        map.getView().cancelAnimations()
    }

    isAnimating = true
    const view = map.getView()
    const targetCenter = fromLonLat([centerLng, centerLat])

    view.animate(
        {
            center: targetCenter,
            zoom: zoom,
            duration: duration,
            easing: function (t) {
                return 1 - Math.pow(1 - t, 3)
            },
        },
        function () {
            isAnimating = false
        },
    )
}

// ========== 框选功能 ==========
function toggleDraw() {
    isDrawing.value = !isDrawing.value
    if (isDrawing.value) {
        startDraw()
    } else {
        stopDraw()
    }
}

function startDraw() {
    if (!map) return

    selectionSource.clear()

    drawInteraction = new Draw({
        source: selectionSource,
        type: 'Circle',
        geometryFunction: function (coordinates, geometry) {
            if (!geometry) {
                geometry = new Polygon([])
            }
            const start = coordinates[0]
            const end = coordinates[1]
            if (start && end) {
                const minX = Math.min(start[0], end[0])
                const maxX = Math.max(start[0], end[0])
                const minY = Math.min(start[1], end[1])
                const maxY = Math.max(start[1], end[1])
                const rectangle = [
                    [minX, minY],
                    [maxX, minY],
                    [maxX, maxY],
                    [minX, maxY],
                    [minX, minY],
                ]
                geometry.setCoordinates([rectangle])
                polygonList.value = [
                    [minX, minY],
                    [maxX, minY],
                    [maxX, maxY],
                    [minX, maxY]]
            }
            return geometry
        },
    })

    map.addInteraction(drawInteraction)

    drawInteraction.on('drawend', function (event) {
        const feature = event.feature
        const geometry = feature.getGeometry()
        if (geometry) {
            const extent = geometry.getExtent()
            const minLonLat = toLonLat([extent[0], extent[1]])
            const maxLonLat = toLonLat([extent[2], extent[3]])

            const bounds = {
                minLng: minLonLat[0],
                minLat: minLonLat[1],
                maxLng: maxLonLat[0],
                maxLat: maxLonLat[1],
            }

            // 执行框选并通知父组件
            emit('selection-change', bounds)

            // 定位到框选区域
            zoomToBounds(bounds, 800)
        }
        // ✅ 清除框选矩形
        selectionSource.clear()
        stopDraw()
        isDrawing.value = false
    })

    ElMessage.info('在地图上拖拽绘制矩形框选区域')
}

function stopDraw() {
    if (drawInteraction) {
        map.removeInteraction(drawInteraction)
        drawInteraction = null
    }
}

function handleClearSelection() {
    // ✅ 清除框选矩形
    selectionSource.clear()
    polygonList.value = []
    emit('selection-change', null)
}

const popupOverlay = () => {
    const container = document.getElementById('popup');
    const overlay = new Overlay({
        element: container,
        autoPan: {
            animation: {
                duration: 250,
            }
        }
    })
    olPopup.value = overlay
    return overlay
}


// ========== 暴露方法 ==========
defineExpose({
    addMarkerToMap,
    updateAllMarkers,
    highlightMapMarker,
    zoomToLocation,
    zoomToBounds,
    zoomToLocationImsi,
    toggleDraw,
    handleClearSelection,
    polygonList
})
// ========== 电台标记与地图视图 ==========
function createRadioStyle(status, label = '') {
    const online = status === 'online'
    const canvas = document.createElement('canvas')
    canvas.width = 64
    canvas.height = 76
    const ctx = canvas.getContext('2d')
    const color = online ? '#11878b' : '#7d8991'
    const halo = online ? 'rgba(17,135,139,.18)' : 'rgba(125,137,145,.16)'

    ctx.beginPath()
    ctx.arc(32, 28, 25, 0, Math.PI * 2)
    ctx.fillStyle = halo
    ctx.fill()
    ctx.beginPath()
    ctx.moveTo(23, 44)
    ctx.lineTo(32, 63)
    ctx.lineTo(41, 44)
    ctx.closePath()
    ctx.fillStyle = color
    ctx.fill()
    ctx.beginPath()
    ctx.arc(32, 28, 21, 0, Math.PI * 2)
    ctx.fillStyle = color
    ctx.fill()
    ctx.lineWidth = 3
    ctx.strokeStyle = '#ffffff'
    ctx.stroke()

    drawRadioGlyph(ctx)

    if (!online) {
        ctx.lineWidth = 2.5
        ctx.strokeStyle = '#f3f5f6'
        ctx.beginPath()
        ctx.moveTo(18, 14)
        ctx.lineTo(46, 42)
        ctx.stroke()
    }

    return new Style({
        image: new Icon({ img: canvas, imgSize: [64, 76], scale: 0.86, anchor: [0.5, 0.94] }),
        // 电台编号常驻显示，地图初始状态即可分辨是几号电台
        text: label
            ? new Text({
                text: label,
                font: '600 11px "PingFang SC", "Microsoft YaHei", sans-serif',
                offsetY: 4,
                textAlign: 'center',
                textBaseline: 'top',
                padding: [2, 6, 2, 6],
                fill: new Fill({ color: online ? '#0b4a52' : '#4a555c' }),
                backgroundFill: new Fill({ color: 'rgba(255, 255, 255, 0.92)' }),
                backgroundStroke: new Stroke({ color: online ? '#11878b' : '#7d8991', width: 1 }),
            })
            : undefined,
    })
}


// 电台发射提示：红色电台图标 + 扩散波纹 + “▲ 发射中”标签，与本机发射样式保持一致
// 注意：本文件从 ol/Map 引入了 Map，这里必须用 globalThis.Map 才是原生 Map
const radioHighlightStates = new globalThis.Map() // code → { until, pulseTimer, feature, baseStyle, radio }

function createRadioHighlightStyle(radio, pulsePhase = 0, label = '▲ 发射中') {
    const canvas = document.createElement('canvas')
    canvas.width = 64
    canvas.height = 76
    const ctx = canvas.getContext('2d')
    const ring = '#c14a3d'

    // 外层光晕
    ctx.beginPath()
    ctx.arc(32, 28, 25, 0, Math.PI * 2)
    ctx.fillStyle = 'rgba(193, 74, 61, .3)'
    ctx.fill()

    // 发射波纹：随相位向外扩散
    ctx.globalAlpha = 0.55 * (1 - pulsePhase) + 0.15
    ctx.strokeStyle = ring
    ctx.lineWidth = 2
    ctx.beginPath()
    ctx.arc(32, 28, 26 + pulsePhase * 12, 0, Math.PI * 2)
    ctx.stroke()
    ctx.globalAlpha = 1

    // 电台图标：红色填充，与本机发射态同色
    ctx.beginPath()
    ctx.moveTo(23, 44)
    ctx.lineTo(32, 63)
    ctx.lineTo(41, 44)
    ctx.closePath()
    ctx.fillStyle = ring
    ctx.fill()

    ctx.beginPath()
    ctx.arc(32, 28, 21, 0, Math.PI * 2)
    ctx.fillStyle = ring
    ctx.fill()
    ctx.lineWidth = 3
    ctx.strokeStyle = '#ffffff'
    ctx.stroke()

    drawRadioGlyph(ctx)

    return new Style({
        image: new Icon({ img: canvas, imgSize: [64, 76], scale: 0.86, anchor: [0.5, 0.94] }),
        // 该电台正在发射时，在图标右侧标注发射状态
        text: label
            ? new Text({
                text: label,
                font: '700 11px "PingFang SC", "Microsoft YaHei", sans-serif',
                offsetX: 34,
                offsetY: -43,
                textAlign: 'left',
                textBaseline: 'middle',
                padding: [2, 6, 2, 6],
                fill: new Fill({ color: '#a3342a' }),
                backgroundFill: new Fill({ color: 'rgba(255, 255, 255, 0.95)' }),
                backgroundStroke: new Stroke({ color: ring, width: 1 }),
            })
            : undefined,
        zIndex: 1500,
    })
}

function highlightRadioByCode(code, durationMs = 2200, options = {}) {
    if (!radioSource) return
    const { label = '', focus = true } = options
    const prev = radioHighlightStates.get(code)
    if (prev) { clearInterval(prev.pulseTimer); prev.feature?.setStyle(prev.baseStyle); radioHighlightStates.delete(code) }
    const feature = radioSource.getFeatures().find(f => f.get('type') === 'radio-station' && (f.get('radioStation')?.code === code || f.get('radioStation')?.name === code))
    if (!feature) return
    const radio = feature.get('radioStation')

    // 视角飞行到该电台（后台推送的发送提示不改变用户视野）
    const lng = Number(radio?.longitude)
    const lat = Number(radio?.latitude)
    if (focus && Number.isFinite(lng) && Number.isFinite(lat) && map) {
        const target = fromLonLat([lng, lat])
        const view = map.getView()
        const currentZoom = view.getZoom()
        const targetZoom = Math.max(currentZoom ?? 10, 13)
        view.animate({ center: target, zoom: targetZoom, duration: 700 })
    }
    const baseStyle = feature.getStyle()
    const state = { until: Date.now() + durationMs, pulseTimer: null, feature, baseStyle, radio }
    radioHighlightStates.set(code, state)
    let phase = 0, dir = 1
    state.pulseTimer = setInterval(() => {
        phase += dir * 0.12
        if (phase >= 1) { phase = 1; dir = -1 }
        if (phase <= 0) { phase = 0; dir = 1 }
        state.feature?.setStyle([state.baseStyle, createRadioHighlightStyle(state.radio, phase, label)])
        if (Date.now() >= state.until) {
            clearInterval(state.pulseTimer)
            state.feature?.setStyle(state.baseStyle)
            radioHighlightStates.delete(code)
        }
    }, 90)
}

// 本台电台已由 deviceLocation 图层按软件 GPS 绘制（金色“本机”标记），
// 电台图层跳过它，避免同一位置出现“本机 / 本台”两个标注
function isLocalRadio(radio) {
    if (String(radio?.name || '').trim() === '本台') return true
    const longitude = Number(props.location?.longitude)
    const latitude = Number(props.location?.latitude)
    return Number.isFinite(longitude) && Number.isFinite(latitude)
        && Math.abs(Number(radio?.longitude) - longitude) < 1e-6
        && Math.abs(Number(radio?.latitude) - latitude) < 1e-6
}

// 电台名称 → 编号标签（如“电台3” → “3号”）
function radioLabel(radio) {
    const text = String(radio.name || radio.code || '')
    const number = text.match(/\d+/)
    return number ? `${number[0]}号` : text
}

// 圆形电台图标内部的白色电台图案
function drawRadioGlyph(ctx) {
    ctx.strokeStyle = '#ffffff'
    ctx.fillStyle = '#ffffff'
    ctx.lineWidth = 2
    ctx.lineCap = 'round'
    ctx.beginPath()
    ctx.moveTo(27, 21)
    ctx.lineTo(35, 13)
    ctx.stroke()
    ctx.beginPath()
    ctx.arc(36, 12, 2, 0, Math.PI * 2)
    ctx.fill()
    ctx.beginPath()
    ctx.roundRect(23, 20, 18, 21, 4)
    ctx.stroke()
    ctx.beginPath()
    ctx.arc(29, 27, 3, 0, Math.PI * 2)
    ctx.stroke()
    ctx.beginPath()
    ctx.moveTo(35, 25)
    ctx.lineTo(38, 25)
    ctx.moveTo(35, 29)
    ctx.lineTo(38, 29)
    ctx.moveTo(27, 36)
    ctx.lineTo(37, 36)
    ctx.stroke()
}

// 本机电台样式：常态金色，按住讲话红色并显示向上发射标志，实时模式绿色守听
const LOCAL_RADIO_STYLE = {
    idle: { ring: '#c47b12', halo: 'rgba(196, 123, 18, .22)', label: '本机', text: '#8a5a00' },
    tx: { ring: '#c14a3d', halo: 'rgba(193, 74, 61, .3)', label: '▲ 发射中', text: '#a3342a' },
    rx: { ring: '#2f8f63', halo: 'rgba(47, 143, 99, .26)', label: '守听中', text: '#1f6a48' },
}

function localRadioMode() {
    if (callStatus.transmitting) return 'tx'
    if (callStatus.liveMode) return 'rx'
    return 'idle'
}

function createLocalRadioStyle() {
    const mode = localRadioMode()
    const palette = LOCAL_RADIO_STYLE[mode]
    const canvas = document.createElement('canvas')
    canvas.width = 64
    canvas.height = 76
    const ctx = canvas.getContext('2d')

    ctx.beginPath()
    ctx.arc(32, 28, 25, 0, Math.PI * 2)
    ctx.fillStyle = palette.halo
    ctx.fill()

    ctx.beginPath()
    ctx.moveTo(23, 44)
    ctx.lineTo(32, 63)
    ctx.lineTo(41, 44)
    ctx.closePath()
    ctx.fillStyle = palette.ring
    ctx.fill()

    ctx.beginPath()
    ctx.arc(32, 28, 21, 0, Math.PI * 2)
    ctx.fillStyle = palette.ring
    ctx.fill()
    ctx.lineWidth = 3
    ctx.strokeStyle = '#ffffff'
    ctx.stroke()

    drawRadioGlyph(ctx)

    // 发射 / 守听时外圈波纹，和普通电台明显区分
    if (mode !== 'idle') {
        ctx.globalAlpha = 0.55
        ctx.strokeStyle = palette.ring
        ctx.lineWidth = 2
        ctx.beginPath()
        ctx.arc(32, 28, 29, 0, Math.PI * 2)
        ctx.stroke()
        ctx.globalAlpha = 1
    }

    // 标签放在图标右侧：本机位于电台集群中心，上方容易被邻近电台图标压住
    return new Style({
        image: new Icon({ img: canvas, imgSize: [64, 76], scale: 0.9, anchor: [0.5, 0.94] }),
        text: new Text({
            text: palette.label,
            font: `${mode === 'tx' ? 700 : 600} ${mode === 'tx' ? 12 : 11}px "PingFang SC", "Microsoft YaHei", sans-serif`,
            offsetX: 34,
            offsetY: -43,
            textAlign: 'left',
            textBaseline: 'middle',
            padding: [2, 6, 2, 6],
            fill: new Fill({ color: palette.text }),
            backgroundFill: new Fill({ color: 'rgba(255, 255, 255, 0.95)' }),
            backgroundStroke: new Stroke({ color: palette.ring, width: 1 }),
        }),
    })
}

let localRadioFeature = null

watch(() => [callStatus.transmitting, callStatus.liveMode], () => {
    localRadioFeature?.setStyle(createLocalRadioStyle())
})

function renderRadioStations() {
    radioSource.clear()
    props.radioStations.forEach(radio => {
        if (isLocalRadio(radio)) return
        const feature = new Feature({
            geometry: new Point(fromLonLat([Number(radio.longitude), Number(radio.latitude)])),
        })
        feature.set('type', 'radio-station')
        feature.set('radioStation', radio)
        feature.setStyle(createRadioStyle(radio.status, radioLabel(radio)))
        radioSource.addFeature(feature)
    })
    // render 后：如果某电台还在高亮期，立即恢复 style
    radioHighlightStates.forEach((state, code) => {
        const f2 = radioSource.getFeatures().find(ff => ff.get('type') === 'radio-station' && ff.get('radioStation')?.code === code)
        if (f2) {
            state.feature = f2
            state.baseStyle = createRadioStyle(state.radio.status, radioLabel(state.radio))
        }
    })
}

function showChinaView() {
    if (!map) return
    // 面板布局完成后尺寸可能变化，先同步地图尺寸再适配，避免初次加载被裁切
    map.updateSize()
    map.getView().fit(CHINA_EXTENT, {
        padding: [55, 45, 50, 45],
        duration: 550,
        maxZoom: 5,
    })
}

function markMapInteracted() {
    mapInteracted = true
}

// 默认全览：布局未完成时可能拿不到正确尺寸，延迟重试直到地图可见
function scheduleFitAll(delay = 0, force = false) {
    if (fitAllTimer) clearTimeout(fitAllTimer)
    fitAllTimer = setTimeout(() => {
        fitAllTimer = null
        if (force || !mapInteracted) {
            hasInitialFit = fitRadioView()
        }
    }, delay)
}

// 默认视野：缩放到所有电台（含本机）都清晰可见的范围
function fitRadioView(duration = 0) {
    if (!map) return false
    const coordinates = props.radioStations
        .map(radio => fromLonLat([Number(radio.longitude), Number(radio.latitude)]))
        .filter(coordinate => coordinate.every(Number.isFinite))
    const localLongitude = Number(props.location?.longitude)
    const localLatitude = Number(props.location?.latitude)
    if (Number.isFinite(localLongitude) && Number.isFinite(localLatitude)) {
        coordinates.push(fromLonLat([localLongitude, localLatitude]))
    }
    // 没有电台坐标时退回中国全图
    if (coordinates.length < 2) {
        showChinaView()
        return false
    }
    map.updateSize()
    // 按面板尺寸计算留白：小面板不会因固定像素留白超过高度而被迫缩到很远
    const [mapWidth, mapHeight] = map.getSize()
    const padX = Math.max(24, Math.min(80, Math.round(mapWidth * 0.08)))
    const padTop = Math.max(24, Math.min(90, Math.round(mapHeight * 0.14)))
    const padBottom = Math.max(32, Math.min(160, Math.round(mapHeight * 0.29)))
    map.getView().fit(boundingExtent(coordinates), {
        padding: [padTop, padX, padBottom, padX],
        duration,
        maxZoom: 12,
    })
    return true
}

function locateCurrentPosition() {
    const longitude = Number(props.location?.longitude)
    const latitude = Number(props.location?.latitude)
    if (!Number.isFinite(longitude) || !Number.isFinite(latitude)) {
        ElMessage.warning('后台暂未下发当前软件 GPS 位置')
        return
    }
    const coordinate = fromLonLat([longitude, latitude])
    currentPositionSource.clear()
    const marker = new Feature({ geometry: new Point(coordinate) })
    marker.setStyle(new Style({
        image: new CircleStyle({
            radius: 8,
            fill: new Fill({ color: '#2387e8' }),
            stroke: new Stroke({ color: '#ffffff', width: 3 }),
        }),
    }))
    currentPositionSource.addFeature(marker)
    map?.getView().animate({ center: coordinate, zoom: 12, duration: 600 })
    ElMessage.success(`已定位到当前软件 GPS：${longitude.toFixed(4)}°E, ${latitude.toFixed(4)}°N`)
}

// ========== 通讯记录中的位置报文 → 地图定位 ==========
function createMessageLocationStyle(name) {
    const canvas = document.createElement('canvas')
    canvas.width = 64
    canvas.height = 80
    const ctx = canvas.getContext('2d')
    const color = '#2387e8'

    // 落点光晕
    ctx.beginPath()
    ctx.arc(32, 30, 26, 0, Math.PI * 2)
    ctx.fillStyle = 'rgba(35, 135, 232, .18)'
    ctx.fill()

    // 定位针外形
    ctx.beginPath()
    ctx.moveTo(32, 76)
    ctx.lineTo(19, 46)
    ctx.quadraticCurveTo(11, 32, 18, 22)
    ctx.quadraticCurveTo(26, 6, 38, 6)
    ctx.quadraticCurveTo(50, 6, 46, 22)
    ctx.quadraticCurveTo(50, 34, 45, 46)
    ctx.closePath()
    ctx.fillStyle = color
    ctx.fill()
    ctx.lineWidth = 3
    ctx.strokeStyle = '#ffffff'
    ctx.stroke()

    // 针心白色定位十字
    ctx.beginPath()
    ctx.arc(32, 27, 9, 0, Math.PI * 2)
    ctx.lineWidth = 2.5
    ctx.strokeStyle = '#ffffff'
    ctx.stroke()
    ctx.beginPath()
    ctx.arc(32, 27, 2.6, 0, Math.PI * 2)
    ctx.fillStyle = '#ffffff'
    ctx.fill()

    return new Style({
        image: new Icon({ img: canvas, imgSize: [64, 80], scale: 0.86, anchor: [0.5, 0.95] }),
        text: name
            ? new Text({
                text: name,
                font: '600 11px "PingFang SC", "Microsoft YaHei", sans-serif',
                offsetY: -72,
                textAlign: 'center',
                textBaseline: 'bottom',
                padding: [2, 6, 2, 6],
                fill: new Fill({ color: '#0f5ea8' }),
                backgroundFill: new Fill({ color: 'rgba(255, 255, 255, 0.95)' }),
                backgroundStroke: new Stroke({ color, width: 1 }),
            })
            : undefined,
    })
}

function showMessageLocation({ longitude, latitude, name }) {
    const lon = Number(longitude)
    const lat = Number(latitude)
    if (!map || !Number.isFinite(lon) || !Number.isFinite(lat)) return
    const coordinate = fromLonLat([lon, lat])
    messageLocationSource.clear()
    const marker = new Feature({ geometry: new Point(coordinate) })
    marker.setStyle(createMessageLocationStyle(name || '位置上报'))
    messageLocationSource.addFeature(marker)
    map.getView().animate({ center: coordinate, zoom: 9, duration: 600 })
    ElMessage.success(`已定位：${name || '位置上报'}`)
}

watch(focusRequest, request => {
    if (!request) return
    if (request.clear) {
        messageLocationSource.clear()
        return
    }
    showMessageLocation(request)
})

async function toggleMapFullscreen() {
    try {
        if (document.fullscreenElement) {
            await document.exitFullscreen()
        } else {
            await mapWrapperRef.value.requestFullscreen()
        }
    } catch {
        ElMessage.warning('当前浏览器无法进入全屏模式')
    }
}

function handleFullscreenChange() {
    isMapFullscreen.value = document.fullscreenElement === mapWrapperRef.value
    nextTick(() => map?.updateSize())
}

// ========== 地图服务切换 ==========
function createTileSource(mode = mapMode.value) {
    const isOnline = mode === 'online'
    const localBase = useMapProxy ? '/map/v10' : (window.apiConfig?.mapUrlV || DEFAULT_INTRANET_MAP_URL)
    return new XYZ({
        url: isOnline
            ? onlineMapUrl.value
            : `${localBase}/{z}/{x}/{y}.png`,
        // attributions: isOnline ? '© OpenStreetMap contributors' : '',
        maxZoom: 19,
        // crossOrigin: 'anonymous',
    })
}

function setMapMode(mode) {
    if (!['online', 'local'].includes(mode)) return
    if (mode === 'local' && !useMapProxy && !window.apiConfig?.mapUrlV) {
        ElMessage.warning('本机地图服务尚未就绪，请稍后重试')
        return
    }
    mapMode.value = mode
    localStorage.setItem('network-map-mode', mode)
    if (baseTileLayer) baseTileLayer.setSource(createTileSource(mode))
    showSourceSettings.value = false
}

function isValidOnlineMapUrl(value) {
    if (!/\{z\}.*\{x\}.*\{y\}/.test(value)) return false
    try {
        const url = new URL(value)
        return ['http:', 'https:'].includes(url.protocol)
    } catch {
        return false
    }
}

function saveOnlineMapUrl() {
    const value = onlineMapUrlDraft.value.trim()
    if (!isValidOnlineMapUrl(value)) {
        ElMessage.error('请输入包含 {z}、{x}、{y} 的有效 HTTP(S) 瓦片地址')
        return
    }
    onlineMapUrl.value = value
    localStorage.setItem('network-online-map-url', value)
    setMapMode('online')
    ElMessage.success('在线地图地址已更新')
}

function resetOnlineMapUrl() {
    onlineMapUrlDraft.value = DEFAULT_ONLINE_MAP_URL
}

// ========== 初始化地图 ==========
function initMap() {
    if (map) return
    baseTileLayer = new TileLayer({ source: createTileSource(), zIndex: 0 })
    vectorSource.value = new VectorSource({
        useSpatialIndex: true,
    })
    vectorLayer.value = new VectorLayer({
        source: vectorSource.value,
        zIndex: 1000,
        style: (feature) => {
            const item = feature.get('item')
            if (!item) return null;
            if ((item.latitude && item.longitude && item.latitude >= -90 && item.latitude <= 90 && item.longitude >= -180 && item.longitude <= 180)) {
                const isHighlight = props.selectedRowId === item.id && props.selectedRowTable === item.table
                feature.setStyle(createIconStyle(item.icon, item.color, 1, 1, isHighlight, item.isSelected))
            }

        },
        renderOrder: null,
        renderBuffer: 100
    })

    selectionLayer = new VectorLayer({
        source: selectionSource,
        style: new Style({
            fill: new Fill({
                color: 'rgba(0, 150, 255, 0.15)',
            }),
            stroke: new Stroke({
                color: 'rgba(0, 150, 255, 0.8)',
                width: 2,
                lineDash: [6, 4],
            }),
            renderOrder: null
        }),
    })

    map = new Map({
        target: mapRef.value,
        layers: [
            baseTileLayer,
            selectionLayer,
            vectorLayer.value,
            // 图层面板：勾选控制其他电台 / 本机标记的显示与隐藏
            new VectorLayer({ id: 'radioStations', title: '其他电台', source: radioSource, zIndex: 1200 }),
            new VectorLayer({ source: currentPositionSource, zIndex: 1300 }),
            new VectorLayer({ source: messageLocationSource, zIndex: 1350 }),
            // new Vector({
            //     id: 'wideDots',
            //     title: 'BGAN区域波束覆盖图',
            //     source: new VectorSource(),
            //     visible: true
            // }),
            // new Vector({
            //     id: 'narrowDots',
            //     title: 'BGAN窄点波束覆盖图',
            //     source: new VectorSource(),
            //     visible: true
            // }),
            // new Vector({
            //     id: 'narrowDotsG',
            //     title: 'GSPS点波束覆盖图',
            //     source: new VectorSource(),
            //     visible: true
            // }),
            new Vector({
                id: 'targetLocation',
                title: '目标位置',
                source: new VectorSource(),
                visible: true,
                opacity: 0.9
            }),
            new Vector({
                id: 'deviceLocation',
                title: '本机',
                source: new VectorSource(),
                visible: true
            }),
        ],
        overlays: [popupOverlay()],
        view: new View({
            center: fromLonLat([104.2, 35.8]),
            zoom: 4,
            extent: CHINA_EXTENT,
            // 视野严格限制在中国范围内：nothing outside extent 可见，平移与缩放都不会超出
            constrainOnlyCenter: false,
            smoothExtentConstraint: true,
            minZoom: 2,
            maxZoom: 18,
        }),
    })

    olMapRef.value = map

    // 面板尺寸变化（窗口缩放 / 面板全屏）时同步地图尺寸，避免视图被裁切
    if (typeof ResizeObserver !== 'undefined' && mapRef.value) {
        mapResizeObserver = new ResizeObserver(() => {
            map?.updateSize()
            // 布局完成或面板重新显示后，用户未操作过地图则自动全览所有电台
            if (!mapInteracted) scheduleFitAll(60)
        })
        mapResizeObserver.observe(mapRef.value)
    }

    // 用户一旦拖动、滚轮缩放或点选地图，就不再自动改变视野
    map.getViewport().addEventListener('pointerdown', markMapInteracted, { passive: true })
    map.getViewport().addEventListener('wheel', markMapInteracted, { passive: true })

    renderRadioStations()
    // 地图初始化时若已下发 GPS，直接显示本机电台
    handleDeviceLocation(props.location?.longitude, props.location?.latitude)
    nextTick(() => {
        scheduleFitAll(0, true)
        // 面板布局可能晚于地图初始化，补一次全览
        setTimeout(() => {
            if (!hasInitialFit) scheduleFitAll(0, true)
        }, 320)
    })

    map.addControl(new LayerSwitcher({
        activationMode: "click",
        reverse: false
    }))
    map.getViewport().addEventListener('contextmenu', function (e) {
        e.preventDefault();
    })
    map.on('click', function (evt) {
        closePopup()
        if (isAnimating) return
        if (isDrawing.value) return
        if (mapToolMode.value !== 'none') return

        const feature = map.forEachFeatureAtPixel(evt.pixel, function (f) {
            return f
        })


        if (feature?.get('type') === 'radio-station') {
            const radio = feature.get('radioStation')
            selectedRadio.value = radio
            // 点击电台直接把呼号 @ 到输入框
            if (radio?.name) mentionRadio(radio.name)
            return
        }
        selectedRadio.value = null

        if (feature) {
            const dataId = feature.get('dataId')
            const tableName = feature.get('table')
            const item = feature.get('item')

            if (dataId && tableName && item) {
                emit('row-select', { id: dataId, table: tableName, item: item })
            }
        }

        const features = feature || []
        return
        // 优先查找 IMSI 点
        for (const feature of features) {
            const type = feature.get("type");

            if (type === "imsi-point") {
                const pointInfo = feature.get("pointInfo");
                const trackData = feature.get("trackData");

                if (pointInfo) {
                    // 1. 高亮该点
                    highlightPoint(feature);

                    // 2. ✅ 使用 pointInfo 中的经纬度精确定位
                    // 注意：这里使用的是点击的 feature 本身的坐标，非常精确
                    const lng = pointInfo.lng;
                    const lat = pointInfo.lat;

                    // 飞到这个点，zoom 10 适中，不会太近也不会太远
                    // zoomToLocationImsi(lng, lat, 10, 600);

                    // 3. 显示点详情
                    showPointDetail(evt, pointInfo, trackData);

                    // 4. 选中该 IMSI
                    if (trackData && trackData.imsi) {
                        emit("select-imsi", trackData.imsi, 'map');
                    }

                    return;
                }
            }
        }

        // 查找普通目标
        for (const feature of features) {
            const dataId = feature.get("dataId");
            const tableName = feature.get("table");
            const item = feature.get("item");
            if (dataId && tableName && item) {
                emit("row-select", { id: dataId, table: tableName, item });
                return;
            }
        }
    })

    map.on('pointermove', function (evt) {
        // 测距 / 坐标拾取由 MapTools 接管光标，避免被这里覆盖
        if (mapToolMode.value !== 'none') return
        const pixel = evt.pixel
        const feature = map.forEachFeatureAtPixel(pixel, function (f) {
            return f
        })
        const target = map.getTargetElement()
        if (target) {
            target.style.cursor = feature ? 'pointer' : 'default'
        }
    })

    map.on('pointerdown', (e) => {
        //鼠标右击事件
        if (e.originalEvent.button != 2) {
            return;
        }
        const feature = map.forEachFeatureAtPixel(e.pixel, (f) => {
            return f
        })

        checkFeature = feature;
        if (!feature) {
            closePopup()
            checkFeature.ol_uid && restartIconColor();
            return;
        }
        const data = feature?.values_.data
        const geometry = feature.getGeometry()
        const type = geometry.getType()
        const spotBeamId = data?.spotBeamId
        const satelliteId = data?.satelliteId
        const userId = data?.userId
        if (satelliteId) {
            formPopup.type = 1
            formPopup.title = '卫星'
            formPopup.satelliteId = data?.satelliteId
            formPopup.satelliteName = data?.name
            formPopup.location = data?.location
            formPopup.primaryFreq = data?.frequency
            formPopup.receiveFreq = data?.receiveFreq
            formPopup.alternateFreq = data?.alternateFreq
        }


        if (spotBeamId && !userId) {
            formPopup.type = 3
            formPopup.title = '波束信息'
            const beamType = data?.type
            let cDots = []
            formPopup.spotBeamType = beamType
            if (beamType === 1) {
                formPopup.spotBeamLabel = '宽点波束'
                cDots = formMap.cWideDots
                formPopup.lBandFreq = data?.fwdFreq
                formPopup.registerFreq = data?.retFreq
            } else {
                formPopup.spotBeamLabel = '窄点波束'
                cDots = formMap.cNarrowDots
                const freqs = handleNarrowFreq(spotBeamId)
                formPopup.lBandFreq = freqs?.lBandFreq
                formPopup.registerFreq = freqs?.registerFreq
            }
            formPopup.spotBeamId = spotBeamId;
            // let tData = targetList.value || []
            // tData = tData.filter(target => target?.spotBeamId === spotBeamId)
            // formPopup.userNumber = tData.length
            formPopup.model = cDots.includes(spotBeamId);
        }
        if (!formPopup.type) return;
        if (formPopup.type !== 2) {
            let coordinate = null
            if (type === 'Polygon') coordinate = geometry.getInteriorPoint().getCoordinates();
            if (type === 'Point') coordinate = geometry.getCoordinates();
            olPopup.value.setPosition(coordinate);
        }
        formPopup.isShow = true
    })

    // setTimeout(() => {
    //     map.updateSize()
    // }, 300)
}


const handleFwdFreq = (data) => {
    let freqs = ''
    data.forEach((freq) => {
        if (!freqs) freqs = `${freqs}${freq}`
        else freqs = `${freqs},${freq}`
    })
    return freqs;
}

const handleRetFreq = (fwdData, str) => {
    const retData = stringToJson(str) || [];
    let freqs = ''
    fwdData.forEach((fwdFreq) => {
        retData.forEach((retMap) => {
            const retFreqs = retMap[fwdFreq] || []
            retFreqs.forEach((freq) => {
                if (!freqs) freqs = `${freqs}${freq}`
                else freqs = `${freqs},${freq}`
            })
        })
    })
    return freqs;
}

const handleLat = (lat) => {
    if (lat < 0) return lat + 360
    return lat;
}

// 处理波束数据B
const handleSpotBeamDataB = (data) => {
    let wideDots = []
    let narrowDots = []
    let point = null
    if (formMap.longitude && formMap.latitude) point = fromLonLat([formMap.longitude, formMap.latitude])
    data.forEach((item) => {
        let list = []
        let lonLats = stringToJson(item?.position) || []
        lonLats.forEach((lonLat) => {
            list.push(fromLonLat([handleLat(lonLat[1]), lonLat[0]]))
        })
        const beamType = item?.beamType
        const fwdData = stringToJson(item.fwdFreq) || [];
        let obj = {
            type: item?.beamType,
            spotBeamId: item.spotBeamId,
            fwdFreq: handleFwdFreq(fwdData),
            retFreq: handleRetFreq(fwdData, item.retFreq),
            list: list
        }
        if (beamType === 1) wideDots.push(obj)
        else narrowDots.push(obj)
    })
    formMap.wideDots = wideDots
    formMap.narrowDots = narrowDots
    return { point, wideDots, narrowDots };
}

// 处理波束数据G
const handleSpotBeamDataG = (data) => {
    let narrowDots = []
    data.forEach((item) => {
        let list = []
        let lonLats = stringToJson(item?.position) || []
        lonLats.forEach((lonLat) => {
            let arr = fromLonLat([handleLat(lonLat[1]), lonLat[0]])
            if (arr[0] && arr[1]) {
                list.push(fromLonLat([handleLat(lonLat[1]), lonLat[0]]))
            }
        })
        const fwdData = stringToJson(item.fwdFreq) || [];
        let obj = {
            type: item?.beamType,
            spotBeamId: item.spotBeamId,
            fwdFreq: handleFwdFreq(fwdData),
            retFreq: handleRetFreq(fwdData, item.retFreq),
            list: list
        }

        narrowDots.push(obj)
    })
    formMap.narrowDotsG = narrowDots
    return { narrowDots };
}
const handleCNarrowDots = (data) => {
    if (!map) return;
    let wideDotsLayer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'narrowDots') wideDotsLayer = la
    })
    if (!wideDotsLayer) return;
    const wideDotsSource = wideDotsLayer.getSource()
    const wideDotsFeatures = wideDotsSource.getFeatures()
    if (wideDotsFeatures.length === 0) return;
    const polygons = wideDotsFeatures.filter(function (feature) {
        return feature.getGeometry().getType() === 'Polygon'
    })
    polygons.forEach((polygonFeature) => {
        const fd = polygonFeature.values_.data
        let polygonStyle = getPolygonStyle(fd?.type)
        if (data.includes(fd?.spotBeamId)) polygonStyle = getPolygonStyle(4);
        polygonFeature.setStyle(polygonStyle)
    })
}
const handleCNarrowDotsG = (data) => {
    if (!map) return;
    let wideDotsLayer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'narrowDotsG') wideDotsLayer = la
    })
    if (!wideDotsLayer) return;
    const wideDotsSource = wideDotsLayer.getSource()
    const wideDotsFeatures = wideDotsSource.getFeatures()
    if (wideDotsFeatures.length === 0) return;
    const polygons = wideDotsFeatures.filter(function (feature) {
        return feature.getGeometry().getType() === 'Polygon'
    })
    polygons.forEach((polygonFeature) => {
        const fd = polygonFeature.values_.data
        let polygonStyle = getPolygonStyle('G')
        if (data.includes(fd?.spotBeamId)) polygonStyle = getPolygonStyle('G4');
        polygonFeature.setStyle(polygonStyle)
    })
}
const handleCWideDots = (data) => {
    if (!map) return;
    let wideDotsLayer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'wideDots') wideDotsLayer = la
    })
    if (!wideDotsLayer) return;
    const wideDotsSource = wideDotsLayer.getSource()
    const wideDotsFeatures = wideDotsSource.getFeatures()
    if (wideDotsFeatures.length === 0) return;
    const polygons = wideDotsFeatures.filter(function (feature) {
        return feature.getGeometry().getType() === 'Polygon'
    })
    polygons.forEach((polygonFeature) => {
        const fd = polygonFeature.values_.data
        let polygonStyle = getPolygonStyle(fd?.type)

        if (data.includes(fd?.spotBeamId)) polygonStyle = getPolygonStyle(3)
        polygonFeature.setStyle(polygonStyle)
    })
}
const getCWideDots = (data, number, satelliteId) => {
    data = data || []
    if (data.length === 0) {
        props.controlBeam?.setCWideDots([])
        return;
    }
    let list = []
    //如果从上层传入波束集合 && 并且所选星和切换星是一个（切换星也执行这个方法），则用上层传入的波束集合，否则自己计算临近的波束位置
    if (props.configInfo && props.configInfo.regionalSpotBeamId && props.configInfo.regionalSpotBeamId.length && satelliteId === props.configInfo.satelliteId) {
        list = JSON.parse(props.configInfo.regionalSpotBeamId);
    } else {
        data.sort((a, b) => a.distance - b.distance)
        for (let i = 0; i < number; i++) {
            list.push(data[i].spotBeamId)
        }
    }
    handleCWideDots(list)
    props.controlBeam?.setCWideDots(list)
}

const getCNarrowDots = (data, number, satelliteId) => {
    data = data || []
    if (data.length === 0) {
        props.controlBeam?.setCNarrowDots([])
        return;
    }
    let list = []
    //如果从上层传入波束集合 && 并且所选星和切换星是一个（切换星也执行这个方法），则用上层传入的波束集合，否则自己计算临近的波束位置
    if (props.configInfo && props.configInfo.narrowSpotBeamId && props.configInfo.narrowSpotBeamId.length && satelliteId === props.configInfo.satelliteId) {
        list = JSON.parse(props.configInfo.narrowSpotBeamId);
    } else {
        data.sort((a, b) => a.distance - b.distance)
        for (let i = 0; i < number; i++) {
            list.push(data[i].spotBeamId)
        }
    }

    handleCNarrowDots(list)
    props.controlBeam?.setCNarrowDots(list)
}
const getCNarrowDotsG = (data, number, satelliteId) => {
    data = data || []
    if (data.length === 0) {
        // formSatellite.cNarrowDots = []
        return;
    }
    let list = []
    //如果从上层传入波束集合 && 并且所选星和切换星是一个（切换星也执行这个方法），则用上层传入的波束集合，否则自己计算临近的波束位置
    if (formMap && formMap.cWideDots && formMap.cNarrowDots.length && satelliteId === formMap.satelliteId) {
        list = formMap.cNarrowDots;
    } else {
        data.sort((a, b) => a.distance - b.distance)
        for (let i = 0; i < number; i++) {
            list.push(data[i].spotBeamId)
        }
    }
    randomBeamG.value = list
    handleCNarrowDotsG(list)
    // formSatellite.cNarrowDots = list;
}

const handleDots = (wideDots, narrowDots) => {
    let point = null
    if (formMap.longitude && formMap.latitude) point = fromLonLat([formMap.longitude, formMap.latitude])
    handleWideDots(point, wideDots)//获取随机位置
    handleNarrowDots(point, narrowDots) //获取随机位置
    const satelliteId = props.location.satelliteId
    getCWideDots(wideDots, 2, satelliteId)
    getCNarrowDots(narrowDots, 3, satelliteId)
}

const handleDotsG = (narrowDots) => {
    let point = null
    if (formMap.longitude && formMap.latitude) point = fromLonLat([formMap.longitude, formMap.latitude])
    handleNarrowDotsG(point, narrowDots)
    const satelliteId = props.location.satelliteId
    getCNarrowDotsG(narrowDots, 3, satelliteId)
}

const handleWideDots = (point, wideDots) => {
    props.controlBeam?.setWideDots(wideDots || [])
    const cWideDots = formMap.cWideDots || []
    if (!map) return;
    let layer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'wideDots') layer = la
    })
    if (!layer) return;
    const source = layer.getSource()
    if (source) source.clear()
    wideDots.forEach(wideDot => {
        let polygonStyle = getPolygonStyle(wideDot?.type)
        if (cWideDots.includes(wideDot?.spotBeamId)) polygonStyle = getPolygonStyle(3)
        createPolygon(source, polygonStyle, point, wideDot)
    })
    sortDots(wideDots)
}

const handleNarrowDots = (point, narrowDots) => {
    props.controlBeam?.setNarrowDots(narrowDots || [])
    const cNarrowDots = formMap.cNarrowDots || []
    if (!map) return;
    let layer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'narrowDots') layer = la
    })
    if (!layer) return;
    const source = layer.getSource()
    if (source) source.clear()
    narrowDots.forEach(narrowDot => {
        let polygonStyle = getPolygonStyle(narrowDot?.type)
        if (cNarrowDots.includes(narrowDot?.spotBeamId)) polygonStyle = getPolygonStyle(4)
        const isSelected = [65, 51, 64, 79].includes(narrowDot.spotBeamId)
        polygonStyle.fill_.color_ = isSelected ? 'rgba(84, 112, 198,.4)' : polygonStyle.fill_.color_
        createPolygon(source, polygonStyle, point, narrowDot)
    })
    sortDots(narrowDots)
}
const handleNarrowDotsG = (point, narrowDots) => {
    const cNarrowDots = formMap.cNarrowDots || []
    if (!map) return;
    let layer = null
    map.getLayers().forEach((la) => {
        if (la.values_.id === 'narrowDotsG') layer = la
    })
    if (!layer) return;
    const source = layer.getSource()
    if (source) source.clear()
    narrowDots.forEach(narrowDot => {
        let polygonStyle = getPolygonStyle('G')
        if (cNarrowDots.includes(narrowDot?.spotBeamId)) polygonStyle = getPolygonStyle(4)
        const isSelected = [83, 78, 68].includes(narrowDot.spotBeamId)
        polygonStyle.fill_.color_ = isSelected ? 'rgba(252, 196, 36,0.4)' : polygonStyle.fill_.color_
        createPolygon(source, polygonStyle, point, narrowDot)
    })
    sortDots(narrowDots)
}

//波束排序
const sortDots = (data) => {
    data = data || []
    data.sort((a, b) => a.distance - b.distance)
}

//创建波束多边形
const createPolygon = (source, polygonStyle, point, data) => {
    if (!source || !polygonStyle || !data) return;
    const polygon = new Polygon([data.list])
    if (point) {
        const closestPoint = polygon.getClosestPoint(point);
        const isCovered = polygon.intersectsCoordinate(point)
        if (isCovered) data.distance = 0
        else data.distance = getDistance(toLonLat(point), toLonLat(closestPoint))
    }
    const polygonFeature = new Feature({
        geometry: polygon,
        data: data
    })
    polygonFeature.setStyle(polygonStyle)
    sourMain = source
    source.addFeature(polygonFeature)
    const interiorPoint = polygonFeature.getGeometry().getInteriorPoint().getCoordinates()
    const labelFeature = new Feature({
        geometry: new Point(interiorPoint),
        data: data
    })
    labelFeature.setStyle(
        new Style({
            text: new Text({
                font: '24px Calibri,sans-serif',
                text: data?.spotBeamId.toString(),
                stroke: new Stroke({
                    color: 'black',
                    width: 3
                }),
                fill: new Fill({
                    color: data?.type === 1 ? 'deepskyblue' : 'greenyellow'
                })
            })
        })
    )
    source.addFeature(labelFeature)
}

// ========== 监听数据变化 ==========
watch(
    () => [props.table1Data, props.table2Data],
    () => {
        setTimeout(() => {
            updateAllMarkers2()
        }, 1000)
    },
    { deep: true, immediate: true },
)

watch(
    () => [props.selectedRowId, props.selectedRowTable],
    (value) => {
        updateAllMarkers(props.selectedRowId)
        if (props.selectedRowId) {

            highlightMapMarker(props.selectedRowId, props.selectedRowTable)
        }
    },
)

watch(() => props.spotBeamDataB, value => {
    if (value.length) {
        handleSpotBeamDataB(value)
    }
})
watch(() => props.spotBeamDataG, value => {
    if (value.length) {
        handleSpotBeamDataG(value)
    }
})
watch([() => formMap.wideDots, () => formMap.narrowDots], (value) => {
    const wideDots = value[0] || []
    const narrowDots = value[1] || []
    handleDots(wideDots, narrowDots)
})

watch(() => formMap.narrowDotsG, value => {
    if (value.length) {
        let data = value.filter(t => t.list.length)
        handleDotsG(data)
    }
})

watch(() => props.location, value => {
    if (!value) return
    nextTick(() => {
        setTimeout(() => {
            handleDeviceLocation(value.longitude, value.latitude)
            formMap.longitude = value.longitude
            formMap.latitude = value.latitude
        }, 600)
    })
}, {
    immediate: true,
    deep: true
})


watch([() => props.controlBeam?.cWideDots, () => props.controlBeam?.cNarrowDots], (value) => {
    const cWideDots = value[0] || []
    const cNarrowDots = value[1] || []
    handleCWideDots(cWideDots)
    handleCNarrowDots(cNarrowDots)
    // satelliteData()
}, { deep: true })

// 某电台发来消息/呼叫：地图上该电台按“▲ 发射中”样式提示，不改变当前视野
watch(highlightRequest, (req) => {
    if (!req?.code) return
    highlightRadioByCode(req.code, req.type === 'call' ? 3600 : 3000, {
        label: req.label || '▲ 发射中',
        focus: false,
    })
})

// 电台数组或本机 GPS 变化：重新缩放到所有电台都清晰可见的范围
watch(
    () => [props.radioStations, props.location?.longitude, props.location?.latitude],
    () => {
        // 用户手动操作过地图后，不再因数据刷新强制改变视野
        if (!mapInteracted) nextTick(() => fitRadioView(380))
    },
    { deep: true },
)

watch(() => props.radioStations, () => renderRadioStations(), { deep: true })

// ========== 生命周期 ==========
function handleMapToolModeChange(nextMode) {
    mapToolMode.value = nextMode
}

function toggleMeasureTool() {
    mapToolsRef.value?.toggleMeasure()
}

function togglePickTool() {
    mapToolsRef.value?.togglePick()
}

// 内网底图地址依赖 /config/web.json 加载完成，避免初始化时拿到空地址
function waitForApiConfig(timeout = 5000) {
    if (window.apiConfig?.mapUrlV) return Promise.resolve()
    return new Promise((resolve) => {
        const start = Date.now()
        const timer = setInterval(() => {
            if (window.apiConfig?.mapUrlV || Date.now() - start >= timeout) {
                clearInterval(timer)
                resolve()
            }
        }, 100)
    })
}

onMounted(() => {
    document.addEventListener('fullscreenchange', handleFullscreenChange)
    nextTick(async () => {
        // 内网底图依赖 /config/web.json 下发地址；线上模式无需等待
        if (MAP_SOURCE === 'local' && !useMapProxy) await waitForApiConfig()
        initMap()
    })
})

onBeforeUnmount(() => {
    radioHighlightStates.forEach(s => clearInterval(s.pulseTimer)); radioHighlightStates.clear(); 
    document.removeEventListener('fullscreenchange', handleFullscreenChange)
    mapResizeObserver?.disconnect()
    mapResizeObserver = null
    if (fitAllTimer) {
        clearTimeout(fitAllTimer)
        fitAllTimer = null
    }
    if (updateTimer) clearTimeout(updateTimer);
    if (highlightTimer) {
        clearInterval(highlightTimer)
        highlightTimer = null
    }
    if (map) {
        map.getViewport().removeEventListener('pointerdown', markMapInteracted)
        map.getViewport().removeEventListener('wheel', markMapInteracted)
        map.getView().cancelAnimations()
        map.setTarget(null)
        map = null
    }
})


//--------------------------------------------足迹相关-----------------------------------
let trackSource = new VectorSource();
let allPointFeatures = []; // 存储所有点feature用于高亮

// 点详情
const pointDetailVisible = ref(false);
const pointDetailData = ref(null);
const pointDetailX = ref(0);
const pointDetailY = ref(0);
let pointDetailTimer = null;

// 高亮相关
const selectedPointIndex = ref(null);
const selectedPointImsi = ref(null);
const highlightFeatureRef = ref(null);
let highlightFlashTimer = null;


// ========== 颜色工具 ==========
function getTrackColor(index) {
    const colors = [
        "#FF6B6B",
        "#4ECDC4",
        "#45B7D1",
        "#96CEB4",
        "#FFEAA7",
        "#DDA0DD",
        "#FF9FF3",
        "#54A0FF",
        "#5F27CD",
        "#FF6348",
        "#2ED573",
        "#FF6B81",
        "#3742FA",
        "#FF4757",
        "#2BCBBA",
    ];
    return colors[index % colors.length];
}

// ========== 创建高亮样式（点击点放大 + 光晕） ==========
function createHighlightPointStyle(color, isHighlight = false) {
    const canvas = document.createElement("canvas");
    canvas.width = 64;
    canvas.height = 64;
    const ctx = canvas.getContext("2d");
    ctx.clearRect(0, 0, 64, 64);
    const center = 32;

    if (isHighlight) {
        // 外发光光晕
        const gradient = ctx.createRadialGradient(center, center, 8, center, center, 30);
        gradient.addColorStop(0, "rgba(255, 215, 0, 0.8)");
        gradient.addColorStop(0.3, "rgba(255, 215, 0, 0.4)");
        gradient.addColorStop(0.7, "rgba(255, 215, 0, 0.1)");
        gradient.addColorStop(1, "rgba(255, 215, 0, 0)");
        ctx.beginPath();
        ctx.arc(center, center, 30, 0, Math.PI * 2);
        ctx.fillStyle = gradient;
        ctx.fill();

        // 外圈
        ctx.beginPath();
        ctx.arc(center, center, 20, 0, Math.PI * 2);
        ctx.strokeStyle = "rgba(255, 215, 0, 0.6)";
        ctx.lineWidth = 3;
        ctx.setLineDash([6, 6]);
        ctx.stroke();
        ctx.setLineDash([]);

        // 内圈 - 脉冲效果
        ctx.beginPath();
        ctx.arc(center, center, 14, 0, Math.PI * 2);
        ctx.strokeStyle = "rgba(255, 215, 0, 0.8)";
        ctx.lineWidth = 2;
        ctx.stroke();
    }

    // 中心点
    const radius = isHighlight ? 10 : 6;
    const gradient = ctx.createRadialGradient(
        center - 3,
        center - 3,
        0,
        center,
        center,
        radius
    );
    gradient.addColorStop(0, isHighlight ? "#FFD700" : color);
    gradient.addColorStop(1, isHighlight ? "#FF6B00" : color);
    ctx.beginPath();
    ctx.arc(center, center, radius, 0, Math.PI * 2);
    ctx.fillStyle = gradient;
    ctx.fill();
    ctx.strokeStyle = "#FFFFFF";
    ctx.lineWidth = isHighlight ? 3 : 2;
    ctx.stroke();

    // 高亮时添加十字标记
    if (isHighlight) {
        ctx.strokeStyle = "#FFD700";
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.moveTo(center - 18, center);
        ctx.lineTo(center + 18, center);
        ctx.moveTo(center, center - 18);
        ctx.lineTo(center, center + 18);
        ctx.stroke();
    }

    return new Style({
        image: new Icon({
            img: canvas,
            imgSize: [64, 64],
            scale: 1,
            anchor: [0.5, 0.5],
        }),
    });
}


// ========== IMSI 轨迹渲染 ==========
function renderImsiTracks() {
    if (!trackSource) return;
    trackSource.clear();
    allPointFeatures = [];
    if (!props.imsiTracks || props.imsiTracks.length === 0) return;

    props.imsiTracks.forEach((track, index) => {
        if (!track.points || track.points.length < 2) return;

        const coordinates = track.points.map((p) => fromLonLat([p.lng, p.lat]));
        const lineString = new LineString(coordinates);
        const color = track.color || getTrackColor(index);
        const isSelected = props.selectedImsi === track.imsi;

        // 轨迹线
        const lineFeature = new Feature({ geometry: lineString });
        lineFeature.set("imsi", track.imsi);
        lineFeature.set("type", "imsi-line");
        lineFeature.setStyle(
            new Style({
                stroke: new Stroke({
                    color: isSelected ? "#FFD700" : color,
                    width: isSelected ? 5 : 3,
                    opacity: isSelected ? 1 : 0.8,
                    lineDash: isSelected ? [] : [8, 6],
                }),
            })
        );
        trackSource.addFeature(lineFeature);

        // 绘制每个点
        track.points.forEach((point, idx) => {
            const coord = fromLonLat([point.lng, point.lat]);
            const pointFeature = new Feature({ geometry: new Point(coord) });

            const isFirst = idx === 0;
            const isLast = idx === track.points.length - 1;
            const isHighlighted =
                selectedPointImsi.value === track.imsi && selectedPointIndex.value === idx;

            pointFeature.set("imsi", track.imsi);
            pointFeature.set("pointIndex", idx);
            pointFeature.set("pointData", point);
            pointFeature.set("trackData", track);
            pointFeature.set("type", "imsi-point");
            pointFeature.set("isFirst", isFirst);
            pointFeature.set("isLast", isLast);
            pointFeature.set("isHighlighted", isHighlighted);
            // 存储点信息用于点击
            pointFeature.set("pointInfo", {
                imsi: track.imsi,
                imsiLabel: track.label || `IMSI: ${track.imsi.slice(-6)}`,
                index: idx + 1,
                total: track.points.length,
                lng: point.lng, // ✅ 精确的经度
                lat: point.lat, // ✅ 精确的纬度
                time: point.time,
                isFirst: isFirst,
                isLast: isLast,
            });

            // 点样式
            let pointColor = color;
            let radius = 6;

            if (isFirst) {
                pointColor = "#00E676";
                radius = 8;
            } else if (isLast) {
                pointColor = "#FF1744";
                radius = 8;
            }

            // 高亮时使用特殊样式
            if (isHighlighted) {
                pointFeature.setStyle(createHighlightPointStyle(color, true));
                // 存储引用用于闪烁
                highlightFeatureRef.value = pointFeature;
            } else {
                pointFeature.setStyle(
                    new Style({
                        image: new CircleStyle({
                            radius: radius,
                            fill: new Fill({ color: pointColor }),
                            stroke: new Stroke({ color: "#FFFFFF", width: 2 }),
                        }),
                        text:
                            isFirst || isLast
                                ? new Text({
                                    text: isFirst ? "🟢 起点" : "🔴 终点",
                                    font: "11px sans-serif",
                                    fill: new Fill({ color: "#333" }),
                                    stroke: new Stroke({ color: "#FFF", width: 3 }),
                                    offsetY: 20,
                                    textAlign: "center",
                                })
                                : undefined,
                    })
                );
            }

            // 存储点信息用于点击
            pointFeature.set("pointInfo", {
                imsi: track.imsi,
                imsiLabel: track.label || `IMSI: ${track.imsi.slice(-6)}`,
                index: idx + 1,
                total: track.points.length,
                lng: point.lng,
                lat: point.lat,
                time: point.time,
                isFirst: isFirst,
                isLast: isLast,
            });

            trackSource.addFeature(pointFeature);
            allPointFeatures.push(pointFeature);
        });
    });
}

// ========== 高亮单个点 ==========
function highlightPoint(feature) {
    if (!feature) return;

    const pointInfo = feature.get("pointInfo");
    if (!pointInfo) return;

    // 清除之前的高亮
    clearPointHighlight();

    // 设置新的高亮
    selectedPointIndex.value = feature.get("pointIndex");
    selectedPointImsi.value = feature.get("imsi");
    highlightFeatureRef.value = feature;

    // 重新渲染轨迹（应用高亮）
    renderImsiTracks();

    // 启动闪烁动画
    startFlashAnimation(feature);
}

function clearPointHighlight() {
    selectedPointIndex.value = null;
    selectedPointImsi.value = null;
    highlightFeatureRef.value = null;
    if (highlightFlashTimer) {
        clearInterval(highlightFlashTimer);
        highlightFlashTimer = null;
    }
    renderImsiTracks();
}

function startFlashAnimation(feature) {
    if (highlightFlashTimer) {
        clearInterval(highlightFlashTimer);
        highlightFlashTimer = null;
    }

    let count = 0;
    const maxCount = 8;
    const color = feature.get("trackData")?.color || "#FF6B6B";

    highlightFlashTimer = setInterval(() => {
        count++;
        if (count > maxCount) {
            clearInterval(highlightFlashTimer);
            highlightFlashTimer = null;
            // 恢复高亮样式
            feature.setStyle(createHighlightPointStyle(color, true));
            return;
        }
        const isEven = count % 2 === 0;
        // 切换大小
        const scale = isEven ? 1.4 : 0.8;
        const style = createHighlightPointStyle(color, true);
        style.getImage().setScale(scale);
        feature.setStyle(style);
    }, 150);
}

// ========== 关闭点详情 ==========
function closePointDetail() {
    pointDetailVisible.value = false;
    pointDetailData.value = null;
    if (pointDetailTimer) {
        clearTimeout(pointDetailTimer);
        pointDetailTimer = null;
    }
}

// 清除IMSI足迹
function clearImsiTracks() {
    if (trackSource) {
        trackSource.clear()
    }
    clearPointHighlight()
    closePointDetail()
}

// ========== 精准定位 ==========
function zoomToLocationImsi(lng, lat, zoom = 15, duration = 800) {
    if (!map) return;
    if (isAnimating) map.getView().cancelAnimations();
    isAnimating = true;
    const view = map.getView();

    // 将经纬度转换为地图投影坐标
    const targetCenter = fromLonLat([lng, lat]);

    view.animate(
        {
            center: targetCenter,
            zoom: zoom,
            duration: duration,
            easing: function (t) {
                // 缓动函数：先快后慢，让定位更平滑
                return 1 - Math.pow(1 - t, 3);
            },
        },
        function () {
            isAnimating = false;
        }
    );
}

// ========== 点详情 ==========
function showPointDetail(evt, pointInfo, trackData, pointData) {
    pointDetailData.value = {
        ...pointInfo,
        imsiLabel: trackData?.label || pointInfo.imsiLabel || pointInfo.imsi,
    };

    // 计算位置，防止超出屏幕
    let x = evt.pixel[0] + 20;
    let y = evt.pixel[1] - 10;
    // 如果超出右边界，向左偏移
    if (x + 280 > window.innerWidth) {
        x = evt.pixel[0] - 280;
    }
    // 如果超出下边界，向上偏移
    if (y + 200 > window.innerHeight) {
        y = evt.pixel[1] - 200;
    }
    pointDetailX.value = x;
    pointDetailY.value = y;
    pointDetailVisible.value = true;

    if (pointDetailTimer) clearTimeout(pointDetailTimer);
    pointDetailTimer = setTimeout(() => {
        closePointDetail();
    }, 8000);
}

</script>
<style scoped>
.ol-popup {
    position: absolute;
    box-shadow: 0 1px 4px rgba(0, 0, 0, 0.2);
    padding: 15px;
    border-radius: 10px;
    bottom: -12rem;
    left: 20px;
    min-width: 260px;
    box-sizing: border-box;

    .drop-ev {
        width: 190px;
        height: 55px;
        position: absolute;
        top: 0px;
        left: 0px;
        cursor: grab;
    }

    .popup-extra {
        display: flex;
        align-items: center;
    }

    .popup-close {
        margin-left: 5px;
        cursor: pointer;
    }
}



.map-wrapper {
    flex: 1;
    position: relative;
    background: #e9edf4;
}

#map {
    width: 100%;
    height: 100%;
}

.map-view-actions {
    display: flex;
    gap: 2px;
    padding-right: 8px;
    border-right: 1px solid #dfe7e9;
}

.map-view-actions button {
    display: flex;
    align-items: center;
    gap: 5px;
    height: 30px;
    padding: 0 10px;
    border: 0;
    border-radius: 4px;
    background: transparent;
    color: #344f5b;
    cursor: pointer;
    font-size: 12px;
    font-weight: 600;
    white-space: nowrap;
}

.map-view-actions button:hover { background: #e9f1f1; color: #176f7b; }

.radio-legend {
    position: absolute;
    left: 14px;
    bottom: 12px;
    z-index: 9;
    display: flex;
    gap: 9px;
    padding: 4px 8px;
    border-radius: 4px;
    background: rgba(249, 252, 252, 0.86);
    color: #657780;
    font-size: 9px;
    pointer-events: none;
    backdrop-filter: blur(8px);
}

.radio-legend span { display: flex; align-items: center; gap: 4px; }
.radio-legend i { width: 6px; height: 6px; border-radius: 50%; }
.radio-legend i.online { background: #11878b; box-shadow: 0 0 0 2px rgba(17, 135, 139, 0.13); }
.radio-legend i.offline { background: #7d8991; }

.radio-detail-card {
    position: absolute;
    top: 92px;
    right: 12px;
    z-index: 18;
    width: 286px;
    max-height: calc(100% - 148px);
    overflow: auto;
    border: 1px solid rgba(132, 155, 166, 0.38);
    border-radius: 9px;
    background: rgba(250, 252, 252, 0.97);
    box-shadow: 0 14px 38px rgba(29, 53, 65, 0.2);
    color: #263f4b;
    backdrop-filter: blur(16px);
}

.radio-detail-card header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 13px 14px 10px;
}

.radio-detail-identity { display: flex; align-items: center; gap: 9px; }
.radio-detail-identity > div { display: flex; flex-direction: column; gap: 2px; }
.radio-detail-identity strong { font-size: 13px; letter-spacing: 0.03em; }
.radio-detail-identity small { color: #8a989f; font-size: 9px; }

.radio-detail-icon {
    display: grid;
    width: 32px;
    height: 32px;
    border-radius: 7px;
    place-items: center;
}

.radio-detail-icon.online { background: #e2f1ef; color: #11878b; }
.radio-detail-icon.offline { background: #eceff0; color: #7d8991; }
.radio-detail-card header > button { padding: 3px; border: 0; background: none; color: #82929b; cursor: pointer; }

.radio-detail-status {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin: 0 14px;
    padding: 7px 0;
    border-top: 1px solid #e6ecee;
    border-bottom: 1px solid #e6ecee;
    font-size: 9px;
}

.radio-detail-status span { display: flex; align-items: center; gap: 5px; font-weight: 600; }
.radio-detail-status i { width: 5px; height: 5px; border-radius: 50%; }
.radio-detail-status.online span { color: #11878b; }
.radio-detail-status.online i { background: #24ae96; }
.radio-detail-status.offline span { color: #7d8991; }
.radio-detail-status.offline i { background: #98a2a8; }
.radio-detail-status time { color: #8a989f; }

.radio-detail-card dl { margin: 0; padding: 9px 14px 12px; }
.radio-detail-card dl > div { display: grid; grid-template-columns: 58px 1fr; gap: 8px; padding: 4px 0; font-size: 10px; }
.radio-detail-card dt { color: #89979e; }
.radio-detail-card dd { margin: 0; color: #344f5b; font-family: "DIN Alternate", "PingFang SC", sans-serif; text-align: right; word-break: break-word; }
.radio-detail-card .radio-content-row { grid-template-columns: 1fr; gap: 4px; margin-top: 4px; padding-top: 8px; border-top: 1px dashed #dfe7e9; }
.radio-detail-card .radio-content-row dd { padding: 7px 8px; border-radius: 4px; background: #f0f4f4; color: #58707a; line-height: 1.5; text-align: left; }

.radio-card-enter-active,
.radio-card-leave-active { transition: opacity 0.18s ease, transform 0.18s ease; }
.radio-card-enter-from,
.radio-card-leave-to { opacity: 0; transform: translateX(8px); }

.map-wrapper:fullscreen { width: 100vw; height: 100vh !important; background: #dfe8e6; }
.map-wrapper:fullscreen .radio-detail-card { max-height: calc(100% - 130px); }
.spinning { animation: spin 0.9s linear infinite; }
@keyframes spin { to { transform: rotate(360deg); } }

.map-toolbar {
    position: absolute;
    right: 8px;
    bottom: 8px;
    display: flex;
    align-items: center;
    gap: 8px;
    max-width: calc(100% - 16px);
    padding: 5px;
    border: 1px solid rgba(132, 155, 166, 0.38);
    border-radius: 7px;
    background: rgba(249, 252, 252, 0.94);
    box-shadow: 0 4px 16px rgba(29, 53, 65, 0.12);
    backdrop-filter: blur(12px);
    z-index: 20;
    flex-wrap: wrap;
}

.map-toolbar :deep(.el-button-group) {
    display: flex;
    gap: 3px;
}

.map-toolbar :deep(.map-tool-btn.el-button) {
    height: 30px;
    margin: 0;
    padding: 0 10px;
    border: 0;
    border-radius: 4px;
    background: transparent;
    color: #344f5b;
    font-size: 12px;
    font-weight: 600;
}

.map-toolbar :deep(.map-tool-btn.el-button .el-button__text) {
    display: inline-flex;
    align-items: center;
    gap: 5px;
}

.map-toolbar :deep(.map-tool-btn.el-button .el-icon) {
    font-size: 14px;
}

.map-toolbar :deep(.map-tool-btn.el-button:hover) {
    background: #e9f1f1;
    color: #176f7b;
}

.map-toolbar :deep(.map-tool-btn.el-button.active) {
    background: #176f7b;
    color: #ffffff;
    box-shadow: 0 2px 6px rgba(23, 111, 123, 0.28);
}

.map-toolbar :deep(.map-tool-btn.el-button.active:hover) {
    background: #125e68;
    color: #ffffff;
}

.selected-count {
    color: #67c23a;
    font-size: 13px;
}

.selected-count strong {
    font-size: 16px;
}

/* ========== 点详情弹窗 ========== */
.point-detail-popup {
    position: fixed;
    z-index: 9999;
    background: #01172e;
    backdrop-filter: blur(12px);
    border-radius: 12px;
    box-shadow: 0 8px 32px rgba(0, 0, 0, 0.2);
    border: 1px solid rgba(200, 200, 200, 0.3);
    min-width: 240px;
    max-width: 280px;
    padding: 0;
    animation: popupIn 0.2s ease-out;
}

@keyframes popupIn {
    from {
        opacity: 0;
        transform: translateX(8px) scale(0.95);
    }

    to {
        opacity: 1;
        transform: translateX(8px) scale(1);
    }
}

.point-detail-popup .popup-header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 10px 14px;
    border-bottom: 1px solid #eee;
    border-radius: 12px 12px 0 0;
}

.point-detail-popup .popup-title {
    font-size: 14px;
    font-weight: 600;
    color: #fff;
}

.point-detail-popup .popup-body {
    padding: 10px 14px 14px;
}

.point-detail-popup .popup-row {
    display: flex;
    justify-content: space-between;
    padding: 4px 0;
    font-size: 13px;
    border-bottom: 1px solid #f5f5f5;
}

.point-detail-popup .popup-row:last-of-type {
    border-bottom: none;
}

.point-detail-popup .popup-row .label {
    color: #fff;
    font-weight: 500;
}

.point-detail-popup .popup-row .value {
    color: #FFFFFF;
    font-weight: 500;
}

.point-detail-popup .popup-row .value.time {
    color: #ff6b00;
}

.point-detail-popup .popup-tags {
    display: flex;
    gap: 6px;
    margin-top: 8px;
    flex-wrap: wrap;
}
</style>