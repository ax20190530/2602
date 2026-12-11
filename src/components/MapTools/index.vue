<template>
    <div class="map-tools">
        <!-- 鼠标位置实时经纬度（坐标拾取模式） -->
        <div v-show="hover.visible" class="hover-coord" :class="{ 'flip-x': hover.flipX }"
            :style="{ left: `${hover.x}px`, top: `${hover.y}px` }">
            <span class="hover-value">{{ hoverText }}</span>
            <em>鼠标位置</em>
            <i>点击拾取此点</i>
        </div>

        <!-- 功能切换入口由父级地图工具栏统一提供 -->

        <!-- 测距面板 -->
        <div v-if="measurePanelVisible" class="tool-panel measure-panel">
            <div class="panel-head">
                <span class="panel-title">测距</span>
                <span class="panel-total">{{ totalText }}</span>
            </div>
            <div class="segment-list">
                <p v-if="segments.length === 0" class="panel-empty">单击添加点位，双击结束测距</p>
                <p v-for="(item, index) in segments" :key="index" class="segment-item" :class="{ preview: item.preview }">
                    <span>{{ item.preview ? '当前段' : `第 ${index + 1} 段` }}</span>
                    <span>{{ item.text }}</span>
                </p>
            </div>
            <p v-if="measureActive" class="panel-hint">单击添加点位 · 双击结束测距</p>
            <div class="panel-actions">
                <el-button size="small" @click="toggleMeasure">{{ measureActive ? '结束测距' : '继续测距' }}</el-button>
                <el-button size="small" type="danger" plain @click="clearMeasure">清除测距</el-button>
            </div>
        </div>

        <!-- 坐标拾取面板 -->
        <div v-if="pickActive" class="tool-panel coord-panel">
            <div class="panel-head">
                <span class="panel-title">坐标拾取</span>
                <div class="panel-head-actions">
                    <el-radio-group v-model="coordFormat" size="small">
                        <el-radio-button value="decimal">小数</el-radio-button>
                        <el-radio-button value="dms">度分秒</el-radio-button>
                    </el-radio-group>
                    <span class="panel-close" title="关闭" @click="togglePick">×</span>
                </div>
            </div>
            <div class="coord-input-row">
                <el-input v-model="inputText" size="small" placeholder="经度, 纬度（支持度分秒）" clearable
                    @keyup.enter="locateByInput" />
                <el-button size="small" type="primary" @click="locateByInput">定位</el-button>
            </div>
            <div class="coord-result">
                <span class="coord-label">坐标</span>
                <span class="coord-value">{{ pickedText || '--' }}</span>
                <el-button v-if="pickedText" size="small" text @click="copyCoord">复制</el-button>
            </div>
            <div class="record-actions">
                <el-button size="small" :type="recordMode ? 'success' : 'primary'" @click="toggleRecord">
                    {{ recordMode ? '记录中' : '记录坐标' }}
                </el-button>
                <el-button size="small" text :disabled="records.length === 0" @click="exportRecords">导出</el-button>
                <el-button size="small" text :disabled="records.length === 0" @click="clearRecords">清空</el-button>
            </div>
            <div v-if="records.length" class="record-list">
                <p class="record-title">坐标记录 <span>{{ records.length }} 条</span></p>
                <div v-for="(item, index) in records" :key="item.id" class="record-item">
                    <span class="record-index">{{ index + 1 }}</span>
                    <span class="record-value">{{ formatCoord(item.lon, item.lat) }}</span>
                    <button type="button" class="record-action" title="定位到该坐标" @click="focusRecord(item)">定位</button>
                    <button type="button" class="record-action danger" title="删除该坐标" @click="removeRecord(item)">删除</button>
                </div>
            </div>
            <p v-else-if="recordMode" class="record-empty">点击地图或输入坐标即可自动记录</p>
        </div>
    </div>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, reactive, ref, toRaw, watch } from "vue";
import Feature from "ol/Feature";
import VectorLayer from "ol/layer/Vector";
import VectorSource from "ol/source/Vector";
import { fromLonLat, toLonLat } from "ol/proj";
import LineString from "ol/geom/LineString";
import Point from "ol/geom/Point";
import { Circle as CircleStyle, Fill, Stroke, Style, Text } from "ol/style";
import { getDistance } from "ol/sphere";
import DoubleClickZoom from "ol/interaction/DoubleClickZoom";
import { ElMessage } from "element-plus";
import { formatDistance, formatLonLat, formatLonLatDms, parseCoordinate } from "@/utils/mapToolUtil";

const props = defineProps({
    // OpenLayers 地图实例（父组件初始化完成后传入）
    map: {
        type: Object,
        required: true
    }
});

// 把当前工具模式同步给父组件，便于父组件在地图点击时避让
const emit = defineEmits(["mode-change"]);

const MODE = {
    NONE: "none",
    MEASURE: "measure",
    PICK: "pick"
};

const mode = ref(MODE.NONE);
const measureActive = computed(() => mode.value === MODE.MEASURE);
const pickActive = computed(() => mode.value === MODE.PICK);
const measurePanelVisible = computed(() => measureActive.value || (!pickActive.value && measurePoints.value.length > 0));

const measurePoints = ref([]);
const previewPoint = ref(null);
const inputText = ref("");
const pickedCoord = ref(null);
// 经纬度展示格式：decimal（小数，6 位） | dms（度分秒）
const coordFormat = ref("decimal");
// 坐标记录：{id, lon, lat}，保留原始精度
const records = ref([]);
// 记录模式：开启后，手动输入与地图点击都会自动进入记录列表
const recordMode = ref(false);

const hover = reactive({
    visible: false,
    x: 0,
    y: 0,
    lon: 0,
    lat: 0,
    flipX: false
});

const formatCoord = (lon, lat) =>
    coordFormat.value === "dms" ? formatLonLatDms(lon, lat) : formatLonLat(lon, lat);

const hoverText = computed(() =>
    hover.visible ? formatCoord(hover.lon, hover.lat) : ""
);

const pickedText = computed(() =>
    pickedCoord.value ? formatCoord(pickedCoord.value.lon, pickedCoord.value.lat) : ""
);

// 切换格式时同步输入框内已拾取的坐标
watch(coordFormat, () => {
    if (pickedCoord.value) inputText.value = pickedText.value;
});

/** 坐标间实际地表距离（米） */
const distance = (a, b) => getDistance(toLonLat(a), toLonLat(b));

const segments = computed(() => {
    const points = measurePoints.value;
    const list = [];
    for (let i = 1; i < points.length; i++) {
        list.push({ text: formatDistance(distance(points[i - 1], points[i])), preview: false });
    }
    if (previewPoint.value && points.length) {
        list.push({
            text: formatDistance(distance(points[points.length - 1], previewPoint.value)),
            preview: true
        });
    }
    return list;
});

const totalText = computed(() => {
    const points = measurePoints.value;
    let total = 0;
    for (let i = 1; i < points.length; i++) total += distance(points[i - 1], points[i]);
    if (previewPoint.value && points.length) total += distance(points[points.length - 1], previewPoint.value);
    return formatDistance(total);
});

/* ---------- 图层与样式 ---------- */

const measureSource = new VectorSource();
const pickSource = new VectorSource();

const measureLineStyle = new Style({
    stroke: new Stroke({ color: "#176f7b", width: 2.5 })
});

const previewLineStyle = new Style({
    stroke: new Stroke({ color: "#176f7b", width: 2, lineDash: [6, 4] })
});

const measureVertexStyle = new Style({
    image: new CircleStyle({
        radius: 4,
        fill: new Fill({ color: "#ffd166" }),
        stroke: new Stroke({ color: "#ffffff", width: 2 })
    })
});

const pickMarkerStyle = new Style({
    image: new CircleStyle({
        radius: 7,
        fill: new Fill({ color: "#ff3b30" }),
        stroke: new Stroke({ color: "#ffffff", width: 2 })
    })
});

const createLabelStyle = (color) =>
    new Style({
        text: new Text({
            font: "12px sans-serif",
            fill: new Fill({ color }),
            stroke: new Stroke({ color: "#ffffff", width: 4 }),
            overflow: true
        })
    });

const segmentLabelStyle = createLabelStyle("#263f4b");
const previewLabelStyle = createLabelStyle("#176f7b");

// 测距 / 坐标拾取 / 坐标记录图层不设 title，避免出现在地图图层面板（面板只保留“其他电台 / 本机”）
const measureLayer = new VectorLayer({
    id: "mapToolsMeasure",
    source: measureSource,
    zIndex: 1400
});

const pickLayer = new VectorLayer({
    id: "mapToolsPick",
    source: pickSource,
    zIndex: 1401
});

const recordSource = new VectorSource();

const recordLayer = new VectorLayer({
    id: "mapToolsRecords",
    source: recordSource,
    zIndex: 1402
});

// 记录 id -> 地图要素，避免把 OpenLayers 对象放进 Vue 响应式数据
const recordFeatures = new Map();
let recordSeed = 0;

/** 记录点样式：红色圆点 + 序号，便于与列表对应 */
const recordMarkerStyle = (index) =>
    new Style({
        image: new CircleStyle({
            radius: 8,
            fill: new Fill({ color: "#ff3b30" }),
            stroke: new Stroke({ color: "#ffffff", width: 2 })
        }),
        text: new Text({
            text: String(index),
            font: "bold 10px sans-serif",
            textAlign: "center",
            textBaseline: "middle",
            fill: new Fill({ color: "#ffffff" })
        })
    });

let map = null;
let dblClickZoomInteraction = null;
let previewTimestamp = 0;
let hoverTimestamp = 0;

/* ---------- 渲染 ---------- */

const addLabel = (start, end, text, style) => {
    const label = new Feature({
        geometry: new Point([(start[0] + end[0]) / 2, (start[1] + end[1]) / 2])
    });
    const labelStyle = style.clone();
    labelStyle.getText().setText(text);
    label.setStyle(labelStyle);
    measureSource.addFeature(label);
};

const renderMeasure = () => {
    measureSource.clear();
    const points = measurePoints.value;
    if (!points.length) return;

    if (points.length > 1) {
        const line = new Feature({ geometry: new LineString(points) });
        line.setStyle(measureLineStyle);
        measureSource.addFeature(line);
    }

    points.forEach((point, index) => {
        const vertex = new Feature({ geometry: new Point(point) });
        vertex.setStyle(measureVertexStyle);
        measureSource.addFeature(vertex);
        if (index > 0) {
            addLabel(points[index - 1], point, formatDistance(distance(points[index - 1], point)), segmentLabelStyle);
        }
    });

    if (previewPoint.value) {
        const last = points[points.length - 1];
        const previewLine = new Feature({ geometry: new LineString([last, previewPoint.value]) });
        previewLine.setStyle(previewLineStyle);
        measureSource.addFeature(previewLine);
        addLabel(last, previewPoint.value, formatDistance(distance(last, previewPoint.value)), previewLabelStyle);
    }
};

/* ---------- 交互 ---------- */

const setCursor = (cursor) => {
    if (!map) return;
    map.getViewport().style.cursor = cursor;
};

// 测距时禁用 OL 默认双击缩放，避免双击结束测距时误触发地图放大
const setDblClickZoom = (active) => {
    if (!map) return;
    if (!dblClickZoomInteraction) {
        map.getInteractions().forEach((interaction) => {
            if (interaction instanceof DoubleClickZoom) dblClickZoomInteraction = interaction;
        });
    }
    dblClickZoomInteraction?.setActive(active);
};

const handleClick = (event) => {
    if (mode.value === MODE.MEASURE) {
        const points = measurePoints.value;
        const last = points[points.length - 1];
        // 忽略与上一点几乎重合的点击，避免产生 0 距离线段
        if (last && distance(last, event.coordinate) < 0.5) return;
        measurePoints.value.push(event.coordinate);
        previewPoint.value = null;
        renderMeasure();
        return;
    }
    if (mode.value === MODE.PICK) {
        applyPick(event.coordinate, { center: false });
    }
};

// 双击结束测距：保留已测点位与结果，仅退出测距模式
const handleDblClick = () => {
    if (mode.value !== MODE.MEASURE) return;
    mode.value = MODE.NONE;
    emit("mode-change", MODE.NONE);
    previewPoint.value = null;
    setDblClickZoom(true);
    setCursor("");
    renderMeasure();
};

const handlePointerMove = (event) => {
    // 仅在坐标拾取模式下显示悬停坐标
    if (mode.value === MODE.PICK) {
        const now = performance.now();
        if (now - hoverTimestamp > 40) {
            hoverTimestamp = now;
            const [lon, lat] = toLonLat(event.coordinate);
            hover.lon = lon;
            hover.lat = lat;
            hover.x = event.pixel[0];
            hover.y = event.pixel[1];
            const size = map.getSize() || [0, 0];
            hover.flipX = event.pixel[0] > size[0] - 300;
            // 纵向做夹取而不是翻转，保证提示框始终落在地图可视范围内
            hover.y = Math.min(event.pixel[1], Math.max(size[1] - 76, 0));
            hover.visible = true;
        }
        return;
    }

    if (mode.value === MODE.MEASURE && measurePoints.value.length) {
        previewPoint.value = event.coordinate;
        const now = performance.now();
        if (now - previewTimestamp > 32) {
            previewTimestamp = now;
            renderMeasure();
        }
    }
};

const hideHover = () => {
    hover.visible = false;
};

/* ---------- 模式切换 ---------- */

const resetInteractions = () => {
    previewPoint.value = null;
    hover.visible = false;
    setCursor("");
};

const toggleMeasure = () => {
    if (mode.value === MODE.MEASURE) {
        mode.value = MODE.NONE;
        emit("mode-change", MODE.NONE);
        setDblClickZoom(true);
        resetInteractions();
        renderMeasure();
        return;
    }
    mode.value = MODE.MEASURE;
    emit("mode-change", MODE.MEASURE);
    hover.visible = false;
    setDblClickZoom(false);
    setCursor("crosshair");
};

const togglePick = () => {
    if (mode.value === MODE.PICK) {
        mode.value = MODE.NONE;
        emit("mode-change", MODE.NONE);
        resetInteractions();
        // 关闭坐标拾取时同步移除拾取标记，避免残留红点
        pickSource.clear();
        pickedCoord.value = null;
        inputText.value = "";
        return;
    }
    const wasMeasure = mode.value === MODE.MEASURE;
    mode.value = MODE.PICK;
    emit("mode-change", MODE.PICK);
    previewPoint.value = null;
    if (wasMeasure) {
        setDblClickZoom(true);
        renderMeasure();
    }
    setCursor("crosshair");
};

const clearMeasure = () => {
    measurePoints.value = [];
    previewPoint.value = null;
    measureSource.clear();
    if (mode.value === MODE.MEASURE) {
        mode.value = MODE.NONE;
        emit("mode-change", MODE.NONE);
    }
    setDblClickZoom(true);
    setCursor("");
};

/* ---------- 坐标拾取 ---------- */

const applyPick = (coordinate, { center = true } = {}) => {
    const [lon, lat] = toLonLat(coordinate);
    pickedCoord.value = { lon, lat };
    inputText.value = pickedText.value;

    if (recordMode.value) {
        // 记录模式下不再使用临时标记，避免与记录点重叠
        pickSource.clear();
        addRecord(lon, lat);
    } else {
        pickSource.clear();
        const marker = new Feature({ geometry: new Point(coordinate) });
        marker.setStyle(pickMarkerStyle);
        pickSource.addFeature(marker);
    }

    if (center) {
        const view = map.getView();
        view.animate({
            center: coordinate,
            zoom: Math.max(view.getZoom() || 4, 8),
            duration: 300
        });
    }
};

/* ---------- 坐标记录 ---------- */

const toggleRecord = () => {
    recordMode.value = !recordMode.value;
};

const addRecord = (lon, lat) => {
    const id = ++recordSeed;
    records.value.push({ id, lon, lat });

    const feature = new Feature({ geometry: new Point(fromLonLat([lon, lat])) });
    feature.setStyle(recordMarkerStyle(records.value.length));
    recordFeatures.set(id, feature);
    recordSource.addFeature(feature);
};

const refreshRecordIndexes = () => {
    records.value.forEach((item, index) => {
        recordFeatures.get(item.id)?.setStyle(recordMarkerStyle(index + 1));
    });
};

const removeRecord = (item) => {
    const feature = recordFeatures.get(item.id);
    if (feature) recordSource.removeFeature(feature);
    recordFeatures.delete(item.id);
    records.value = records.value.filter((record) => record.id !== item.id);
    refreshRecordIndexes();
};

const clearRecords = () => {
    records.value = [];
    recordFeatures.clear();
    recordSource.clear();
};

/** 列表项二次编辑入口：回到该坐标并回填输入框 */
const focusRecord = (item) => {
    const coordinate = fromLonLat([item.lon, item.lat]);
    pickedCoord.value = { lon: item.lon, lat: item.lat };
    inputText.value = pickedText.value;
    const view = map.getView();
    view.animate({
        center: coordinate,
        zoom: Math.max(view.getZoom() || 4, 8),
        duration: 300
    });
};

/** 导出为 CSV，同时保留小数与度分秒两种格式，便于二次编辑 */
const exportRecords = () => {
    if (!records.value.length) return;
    const header = "序号,经度,纬度,小数格式,度分秒格式";
    const rows = records.value.map((item, index) =>
        [
            index + 1,
            item.lon,
            item.lat,
            `"${formatLonLat(item.lon, item.lat)}"`,
            `"${formatLonLatDms(item.lon, item.lat)}"`
        ].join(",")
    );
    const blob = new Blob([`\ufeff${[header, ...rows].join("\n")}`], {
        type: "text/csv;charset=utf-8"
    });
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.href = url;
    link.download = `坐标记录_${Date.now()}.csv`;
    link.click();
    URL.revokeObjectURL(url);
    ElMessage.success(`已导出 ${records.value.length} 条坐标记录`);
};

const locateByInput = () => {
    const parsed = parseCoordinate(inputText.value);
    if (!parsed) {
        ElMessage.error("请输入正确的经纬度，支持小数或度分秒格式");
        return;
    }
    applyPick(fromLonLat([parsed.lon, parsed.lat]), { center: true });
};

const copyCoord = async () => {
    if (!pickedText.value) return;
    try {
        await navigator.clipboard.writeText(pickedText.value);
        ElMessage.success("坐标已复制");
    } catch (e) {
        // 非安全上下文（http）下 clipboard API 不可用，退化为 execCommand
        const textarea = document.createElement("textarea");
        textarea.value = pickedText.value;
        textarea.style.position = "fixed";
        textarea.style.opacity = "0";
        document.body.appendChild(textarea);
        textarea.select();
        document.execCommand("copy");
        document.body.removeChild(textarea);
        ElMessage.success("坐标已复制");
    }
};

onMounted(() => {
    map = toRaw(props.map);
    map.addLayer(measureLayer);
    map.addLayer(pickLayer);
    map.addLayer(recordLayer);
    map.on("click", handleClick);
    map.on("dblclick", handleDblClick);
    map.on("pointermove", handlePointerMove);
    map.getViewport().addEventListener("mouseleave", hideHover);
});

onBeforeUnmount(() => {
    if (!map) return;
    emit("mode-change", MODE.NONE);
    map.un("click", handleClick);
    map.un("dblclick", handleDblClick);
    map.un("pointermove", handlePointerMove);
    map.getViewport().removeEventListener("mouseleave", hideHover);
    map.removeLayer(measureLayer);
    map.removeLayer(pickLayer);
    map.removeLayer(recordLayer);
    setDblClickZoom(true);
    setCursor("");
    map = null;
});

// 供父级地图工具栏调用
defineExpose({
    toggleMeasure,
    togglePick
});
</script>

<style lang="scss" scoped>
.map-tools {
    position: absolute;
    inset: 0;
    z-index: 120;
    pointer-events: none;
    color: #526974;
    font-size: 12px;
}

.hover-coord {
    position: absolute;
    z-index: 3;
    transform: translate(14px, 14px);
    padding: 6px 10px;
    max-width: 280px;
    background: rgba(250, 252, 252, 0.96);
    border: 1px solid rgba(132, 155, 166, 0.38);
    border-radius: 6px;
    box-shadow: 0 8px 24px rgba(29, 53, 65, 0.16);
    white-space: nowrap;
    line-height: 16px;
    backdrop-filter: blur(12px);

    &.flip-x {
        transform: translate(calc(-100% - 14px), 14px);
    }

    .hover-value {
        display: block;
        color: #263f4b;
        font-size: 13px;
        font-family: Menlo, Consolas, monospace;
    }

    em {
        display: block;
        font-style: normal;
        font-size: 11px;
        color: #89979e;
    }

    i {
        display: block;
        font-style: normal;
        font-size: 11px;
        color: #176f7b;
    }
}

.tool-panel {
    position: absolute;
    z-index: 1;
    top: 12px;
    left: 12px;
    width: min(320px, 42%);
    max-height: calc(100% - 24px);
    padding: 8px 10px;
    overflow: auto;
    background: rgba(250, 252, 252, 0.97);
    border: 1px solid rgba(132, 155, 166, 0.38);
    border-radius: 9px;
    box-shadow: 0 14px 38px rgba(29, 53, 65, 0.2);
    color: #526974;
    pointer-events: auto;
    backdrop-filter: blur(16px);
}

.tool-panel :deep(.el-button) {
    font-size: 12px;
}

.tool-panel :deep(.el-button.is-text) {
    color: #176f7b;
}

.tool-panel :deep(.el-button.is-text.is-disabled) {
    color: #6b7f8b;
    opacity: 1;
}

.panel-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: 4px;
}

.panel-title {
    font-weight: 600;
    color: #263f4b;
}

.panel-total {
    color: #b26a00;
    font-weight: 600;
}

.panel-close {
    cursor: pointer;
    font-size: 16px;
    line-height: 1;
    color: #89979e;

    &:hover {
        color: #263f4b;
    }
}

.segment-list {
    max-height: 96px;
    overflow: auto;
    padding-right: 2px;
}

.panel-empty {
    margin: 0;
    color: #89979e;
    line-height: 18px;
}

.panel-hint {
    margin: 4px 0 0;
    color: #89979e;
    font-size: 11px;
    line-height: 16px;
}

.segment-item {
    display: flex;
    justify-content: space-between;
    margin: 0;
    padding: 2px 0;
    border-bottom: 1px dashed #dfe7e9;

    &.preview {
        color: #176f7b;
    }
}

.panel-actions {
    display: flex;
    gap: 6px;
    margin-top: 8px;
}

.coord-input-row {
    display: flex;
    gap: 6px;
}

.panel-head-actions {
    display: flex;
    align-items: center;
    gap: 8px;

    :deep(.el-radio-group) {
        flex-wrap: nowrap;
    }

    :deep(.el-radio-button__inner) {
        padding: 4px 8px;
    }
}

.coord-result {
    display: flex;
    align-items: center;
    gap: 8px;
    margin-top: 6px;
    padding: 4px 8px;
    background: #f0f4f4;
    border: 1px solid #dfe7e9;
    border-radius: 4px;
}

.coord-label {
    color: #89979e;
    white-space: nowrap;
}

.coord-value {
    flex: 1;
    min-width: 0;
    color: #263f4b;
    font-size: 12px;
    font-family: Menlo, Consolas, monospace;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
}

.record-actions {
    display: flex;
    align-items: center;
    gap: 6px;
    margin-top: 6px;

    :deep(.el-button + .el-button) {
        margin-left: 0;
    }
}

.record-list {
    margin-top: 6px;
    max-height: 96px;
    overflow: auto;
}

.record-title {
    margin: 0 0 4px;
    color: #89979e;
    font-size: 11px;

    span {
        color: #526974;
    }
}

.record-item {
    display: flex;
    align-items: center;
    gap: 6px;
    margin: 0;
    padding: 3px 0;
    border-bottom: 1px dashed #dfe7e9;
}

.record-index {
    flex: none;
    width: 14px;
    height: 14px;
    line-height: 14px;
    text-align: center;
    border-radius: 50%;
    background: #ff3b30;
    color: #ffffff;
    font-size: 10px;
}

.record-value {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: #263f4b;
    font-size: 11px;
    font-family: Menlo, Consolas, monospace;
}

.record-action {
    flex: none;
    padding: 0 3px;
    border: 0;
    background: transparent;
    color: #176f7b;
    font-size: 12px;
    cursor: pointer;

    &.danger {
        color: #d9534f;
    }

    &:hover {
        text-decoration: underline;
    }
}

.record-empty {
    margin: 6px 0 0;
    color: #89979e;
    font-size: 11px;
}

@media (max-width: 640px) {
    .tool-panel {
        left: 8px;
        width: calc(100% - 16px);
        max-width: 300px;
    }
}
</style>
