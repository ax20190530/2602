/**
 * 地图测距 / 坐标拾取相关的纯函数工具
 * 抽离出来便于复用与单测，组件只负责渲染与事件绑定
 */

/**
 * 距离格式化：小于 1 千米用米，否则用千米，统一保留两位小数
 * @param {number} meters 米
 * @returns {string}
 */
export function formatDistance(meters) {
    const value = Number(meters);
    if (!Number.isFinite(value) || value < 0) return "0.00 米";
    return value < 1000 ? `${value.toFixed(2)} 米` : `${(value / 1000).toFixed(2)} 千米`;
}

/**
 * 经纬度格式化（小数格式）：默认 6 位小数（约 0.11m 精度）
 * @param {number} lon 经度
 * @param {number} lat 纬度
 * @param {number} digits 小数位
 * @returns {string} "116.397428, 39.909230"
 */
export function formatLonLat(lon, lat, digits = 6) {
    return `${Number(lon).toFixed(digits)}, ${Number(lat).toFixed(digits)}`;
}

/**
 * 单个角度转度分秒
 * @param {number} value 角度值
 * @param {boolean} isLat 是否纬度（决定 N/S 还是 E/W）
 * @returns {string} 121°35'42.26"E
 */
export function formatDms(value, isLat) {
    const number = Number(value);
    if (!Number.isFinite(number)) return "--";
    const positiveDir = isLat ? "N" : "E";
    const negativeDir = isLat ? "S" : "W";
    const dir = number < 0 ? negativeDir : positiveDir;
    const abs = Math.abs(number);

    let deg = Math.floor(abs);
    let min = Math.floor((abs - deg) * 60);
    let sec = Math.round((abs - deg - min / 60) * 3600 * 100) / 100;
    if (sec >= 60) {
        sec = 0;
        min += 1;
    }
    if (min >= 60) {
        min = 0;
        deg += 1;
    }
    return `${deg}°${String(min).padStart(2, "0")}'${sec.toFixed(2)}"${dir}`;
}

/**
 * 经纬度格式化（度分秒格式）
 * @returns {string} 121°35'42.26"E, 31°20'25.95"N
 */
export function formatLonLatDms(lon, lat) {
    return `${formatDms(lon, false)}, ${formatDms(lat, true)}`;
}

/** 解析单个坐标分量：支持小数与度分秒 */
const parseCoordinatePart = (part, positiveDir, negativeDir) => {
    if (!part) return null;
    const dirMatch = part.match(/[NSEWnsew]/g);
    if (dirMatch && dirMatch.length > 1) return null;
    const dir = dirMatch ? dirMatch[0].toUpperCase() : "";
    if (dir && dir !== positiveDir && dir !== negativeDir) return null;

    const numbers = part
        .replace(/[NSEWnsew°d°º'′"″m]/g, " ")
        .trim()
        .split(/\s+/)
        .filter(Boolean)
        .map(Number);

    if (!numbers.length || numbers.length > 3) return null;
    if (numbers.some((item) => !Number.isFinite(item))) return null;

    const [deg = 0, min = 0, sec = 0] = numbers;
    if (numbers.length > 2 && (min >= 60 || sec >= 60)) return null;

    let value = deg + min / 60 + sec / 3600;
    if (dir === negativeDir) value = -value;
    return value;
};

/**
 * 解析用户输入的经纬度，兼容：
 * - 小数： "121.595071, 30.047234" / "121.595071 30.047234"
 * - 度分秒： 121°35'42.26"E, 31°20'25.95"N
 * - 中文逗号、分号分隔
 * @param {string} text
 * @returns {{lon: number, lat: number} | null} 非法输入返回 null
 */
export function parseCoordinate(text) {
    if (typeof text !== "string") return null;
    const normalized = text.trim().replace(/[，、;；]/g, ",");
    if (!normalized) return null;

    let lonPart = "";
    let latPart = "";
    const commaParts = normalized.split(",").map((item) => item.trim()).filter(Boolean);
    if (commaParts.length === 2) {
        [lonPart, latPart] = commaParts;
    } else {
        // 无逗号时仅支持小数格式的空格分隔，避免误拆度分秒
        const spaceParts = normalized.split(/\s+/).filter(Boolean);
        if (spaceParts.length !== 2) return null;
        [lonPart, latPart] = spaceParts;
    }

    const lon = parseCoordinatePart(lonPart, "E", "W");
    const lat = parseCoordinatePart(latPart, "N", "S");
    if (lon === null || lat === null) return null;
    if (lon < -180 || lon > 180 || lat < -90 || lat > 90) return null;
    return {lon, lat};
}
