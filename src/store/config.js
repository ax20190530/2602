import { defineStore } from "pinia";
import { reactive, ref } from "vue";
import { buildRadioSocketUrl, resolveRuntimeHost } from "@/api/config";
import { socket } from "@/utils/socket";
import dayjs from "dayjs";
import {
  getNetworkConfig as getNetworkConfigApi,
  getWorkConfig as getWorkConfigApi,
  updateNetworkConfig as updateNetworkConfigApi,
  updateWorkConfig as updateWorkConfigApi,
} from "@/api/system";

// 界面值 ↔ 后端枚举
const MESSAGE_MODE_TEXT = { data: "数据", voice: "话音" };
const VERSION_TEXT = { export: "出口版", domestic: "本土版" };
const JOIN_MODE_TEXT = { in_network: "在网", late: "迟网" };
const FSK_TEXT = { 5: "±5K", 10: "±10K" };

/** 后端工作配置 → 界面表单字段 */
function toConfigData(raw = {}) {
  return {
    networkId: String(raw.networkId ?? "0"),
    waveform: raw.waveform || "数据模式-定频-密文",
    messageType: MESSAGE_MODE_TEXT[raw.messageMode] || "数据",
    dataRate: raw.rateBps ? `${raw.rateBps}bps` : "2400bps",
    version: VERSION_TEXT[raw.radioVersion] || "出口版",
    fskWidth: FSK_TEXT[raw.fskDeviationKhz] || "±5K",
    networkMode: JOIN_MODE_TEXT[raw.joinMode] || "迟网",
    activeChannel: raw.channel ? String(raw.channel) : "1",
  };
}

/** 界面表单字段 → 后端工作配置请求体 */
function toWorkPayload(data = {}) {
  const rate = parseInt(data.dataRate, 10);
  return {
    networkId: String(data.networkId ?? "0").trim(),
    waveform: data.waveform || "数据模式-定频-密文",
    messageMode: data.messageType === "话音" ? "voice" : "data",
    rateBps: Number.isFinite(rate) ? rate : 2400,
    radioVersion: data.version === "本土版" ? "domestic" : "export",
    fskDeviationKhz: String(data.fskWidth).includes("10") ? 10 : 5,
    joinMode: data.networkMode === "在网" ? "in_network" : "late",
    channel: Number(data.activeChannel) || 1,
  };
}

export const useConfigStore = defineStore("config", () => {
  // 全局共享的配置参数（字段名保持界面既有用法）
  const configData = reactive({
    waveform: "数据模式-定频-密文",
    messageType: "数据",
    dataRate: "2400bps",
    version: "出口版",
    fskWidth: "±5K",
    networkMode: "迟网",
    networkId: "0",
    freqSet: "未选择",
    activeChannel: "1",
  });

  const sysConfig = ref({});
  const receiveDataList = ref([]);
  const receiveRecordList = ref([]);
  // 后端原始配置快照
  const workConfig = ref(null);
  const networkConfig = reactive({ ip: "", netmask: "", gateway: "", mac: "" });

  // 更新配置
  const updateConfig = (newConfig) => {
    Object.assign(configData, newConfig);
  };

  /** 读取工作配置 GET /config/work */
  const loadWorkConfig = async () => {
    const data = await getWorkConfigApi();
    workConfig.value = data || null;
    if (data) updateConfig(toConfigData(data));
    return data;
  };

  /** 保存工作配置 PUT /config/work（以当前 configData 为准） */
  const saveWorkConfig = async (patch = null) => {
    const data = await updateWorkConfigApi(toWorkPayload({ ...configData, ...patch }));
    workConfig.value = data || null;
    if (data) updateConfig(toConfigData(data));
    return data;
  };

  /** 读取网络配置 GET /config/network */
  const loadNetworkConfig = async () => {
    const data = await getNetworkConfigApi();
    if (data) {
      networkConfig.ip = data.ip || "";
      networkConfig.netmask = data.netmask || "";
      networkConfig.gateway = data.gateway || "";
      networkConfig.mac = data.mac || "";
    }
    return data;
  };

  /** 保存网络配置 PUT /config/network */
  const saveNetworkConfig = async (patch = {}) => {
    Object.assign(networkConfig, patch);
    const data = await updateNetworkConfigApi({
      ip: networkConfig.ip,
      netmask: networkConfig.netmask,
      gateway: networkConfig.gateway,
      mac: networkConfig.mac,
    });
    if (data) {
      networkConfig.ip = data.ip || "";
      networkConfig.netmask = data.netmask || "";
      networkConfig.gateway = data.gateway || "";
      networkConfig.mac = data.mac || "";
    }
    return data;
  };

  const handleRealTimeData = (payload) => {
    console.log(payload, "实时数据");
    const timeStr = dayjs().format("HH:mm:ss");
    if (payload.event == "data") {
      // 插入到最前面
      receiveDataList.value.unshift({
        time: timeStr,
        content: payload.data.text,
      });
    }
    // 限制最多显示 20 条，防止卡顿
    if (receiveDataList.value.length > 20) receiveDataList.value.pop();

    // 同时追加到接收记录中
    receiveRecordList.value.unshift({
      time: timeStr,
      type: payload.data.data_type,
      content: payload.data.text,
    });
  };
  const handleSystemError = (error) => {
    console.error(error, "系统socket报错");
  };

  const getSysJsonConfig = () => {
    return new Promise(async function (resolve, reject) {
      let data = await fetch("/config/web.json");
      data
        .json()
        .then((res) => {
          sysConfig.value = res;
          socket.connect(buildRadioSocketUrl());
          socket.on("message", handleRealTimeData);
          socket.on("system_error", handleSystemError);
          // 地图全局地址服务路径
          const mapHost = resolveRuntimeHost(res.mapAddressIp || window.location.hostname);
          window.apiConfig = {
            mapUrlV: `http://${mapHost}:7050/v10`,
            mapUrlS: `http://${mapHost}:7050/s10`,
          };
          resolve();
          // 防止内存泄漏
          socket.off("realTimeData", handleRealTimeData);
          socket.off("system_error", handleSystemError);
        })
        .catch((err) => reject(err));
    });
  };

  return {
    configData,
    sysConfig,
    receiveDataList,
    receiveRecordList,
    workConfig,
    networkConfig,
    updateConfig,
    loadWorkConfig,
    saveWorkConfig,
    loadNetworkConfig,
    saveNetworkConfig,
    getSysJsonConfig,
  };
});
