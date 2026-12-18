package com.sincgars.console.module.system.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.ws.SocketSessionRegistry;
import com.sincgars.console.module.device.entity.NetworkConfig;
import com.sincgars.console.module.device.mapper.NetworkConfigMapper;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.mapper.RadioStationMapper;
import com.sincgars.console.module.system.dto.SystemStatus;
import com.sincgars.console.module.system.entity.SystemAlarm;
import com.sincgars.console.module.system.mapper.SystemAlarmMapper;
import com.sincgars.console.module.system.service.SystemStatusService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.util.StringUtils;

import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ThreadLocalRandom;

/**
 * 系统状态与告警服务实现。
 *
 * <p>IP 与 GPS 来自设备/台站配置；温度与误帧率暂无真实遥测通道，
 * 由后端在合理区间内模拟下发，后续接入硬件采集后只需替换 {@link #simulate()}。</p>
 */
@Service
public class SystemStatusServiceImpl implements SystemStatusService {

    private static final DateTimeFormatter DATE_TIME_FORMATTER = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss");
    private static final DateTimeFormatter TIME_FORMATTER = DateTimeFormatter.ofPattern("HH:mm:ss");

    private static final String SELF_RADIO_NAME = "本台";
    private static final Set<String> ALARM_LEVELS = Collections.unmodifiableSet(
            new HashSet<>(Arrays.asList("error", "warn", "info")));

    private final NetworkConfigMapper networkConfigMapper;
    private final RadioStationMapper radioStationMapper;
    private final SystemAlarmMapper alarmMapper;
    private final SocketSessionRegistry socketSessionRegistry;

    private double temperature = 36.2;
    private double frameErrorRate = 0.02;

    public SystemStatusServiceImpl(NetworkConfigMapper networkConfigMapper,
                                   RadioStationMapper radioStationMapper,
                                   SystemAlarmMapper alarmMapper,
                                   SocketSessionRegistry socketSessionRegistry) {
        this.networkConfigMapper = networkConfigMapper;
        this.radioStationMapper = radioStationMapper;
        this.alarmMapper = alarmMapper;
        this.socketSessionRegistry = socketSessionRegistry;
    }

    @Override
    public synchronized SystemStatus currentStatus() {
        simulate();
        SystemStatus status = new SystemStatus();
        status.setTemperature(round(temperature, 1));
        status.setFrameErrorRate(round(frameErrorRate, 2));

        NetworkConfig network = networkConfigMapper.selectById(1L);
        status.setRadioIp(network != null && StringUtils.hasText(network.getIp()) ? network.getIp() : "—");

        RadioStation self = selfRadio();
        status.setWorkStatus(self != null && "online".equalsIgnoreCase(self.getStatus()) ? "待机" : "离线");
        if (self != null && self.getLongitude() != null && self.getLatitude() != null) {
            double longitude = self.getLongitude().doubleValue();
            double latitude = self.getLatitude().doubleValue();
            status.setGpsLongitude(longitude);
            status.setGpsLatitude(latitude);
            status.setGpsText(formatGps(longitude, latitude));
        } else {
            status.setGpsText("—");
        }
        status.setUpdatedAt(LocalDateTime.now().format(DATE_TIME_FORMATTER));
        return status;
    }

    @Override
    public List<SystemAlarm> recentAlarms(int limit) {
        int size = Math.max(1, Math.min(100, limit));
        return alarmMapper.selectList(Wrappers.<SystemAlarm>lambdaQuery()
                .orderByDesc(SystemAlarm::getOccurredAt)
                .last("LIMIT " + size));
    }

    @Override
    public void clearAlarms() {
        alarmMapper.delete(null);
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public SystemAlarm raiseAlarm(String code, String level, String module, String message) {
        SystemAlarm alarm = new SystemAlarm();
        alarm.setCode(StringUtils.hasText(code) ? code.trim() : "ERR_DEMO");
        String normalizedLevel = StringUtils.hasText(level) ? level.trim().toLowerCase(Locale.ROOT) : "error";
        alarm.setLevel(ALARM_LEVELS.contains(normalizedLevel) ? normalizedLevel : "error");
        alarm.setModule(StringUtils.hasText(module) ? module.trim() : "系统核心");
        alarm.setMessage(StringUtils.hasText(message) ? message.trim() : "收到一条模拟告警，请核查设备状态。");
        alarm.setOccurredAt(LocalDateTime.now());
        alarmMapper.insert(alarm);

        // 推送用 Map 组装，时间统一转字符串，避免 WebSocket 序列化 LocalDateTime 失败
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("id", alarm.getId());
        payload.put("code", alarm.getCode());
        payload.put("level", alarm.getLevel());
        payload.put("module", alarm.getModule());
        payload.put("message", alarm.getMessage());
        payload.put("time", alarm.getOccurredAt().format(TIME_FORMATTER));
        payload.put("occurredAt", alarm.getOccurredAt().format(DATE_TIME_FORMATTER));
        socketSessionRegistry.broadcast("systemAlarm", payload);
        return alarm;
    }

    /** 本台台站：优先取名称为“本台”的记录，缺失时退回第一台有坐标的台站 */
    private RadioStation selfRadio() {
        RadioStation self = radioStationMapper.selectOne(Wrappers.<RadioStation>lambdaQuery()
                .eq(RadioStation::getName, SELF_RADIO_NAME)
                .last("LIMIT 1"));
        if (self != null) {
            return self;
        }
        List<RadioStation> stations = radioStationMapper.selectList(Wrappers.<RadioStation>lambdaQuery()
                .isNotNull(RadioStation::getLongitude)
                .isNotNull(RadioStation::getLatitude)
                .last("LIMIT 1"));
        return stations.isEmpty() ? null : stations.get(0);
    }

    /** 温度 / 误帧率小幅漂移，模拟实时遥测 */
    private void simulate() {
        ThreadLocalRandom random = ThreadLocalRandom.current();
        temperature = Math.max(34.0, Math.min(39.0, temperature + random.nextDouble(-0.15, 0.15)));
        frameErrorRate = Math.max(0.0, Math.min(0.2, frameErrorRate + random.nextDouble(-0.004, 0.004)));
    }

    private String formatGps(double longitude, double latitude) {
        return formatCoord(latitude, "N", "S") + " " + formatCoord(longitude, "E", "W");
    }

    private String formatCoord(double value, String positive, String negative) {
        String hemisphere = value >= 0 ? positive : negative;
        double absolute = Math.abs(value);
        int degrees = (int) Math.floor(absolute);
        long minutes = Math.round((absolute - degrees) * 60);
        if (minutes >= 60) {
            degrees += 1;
            minutes -= 60;
        }
        return String.format(Locale.ROOT, "%s%d°%02d'", hemisphere, degrees, minutes);
    }

    private double round(double value, int scale) {
        double factor = Math.pow(10, scale);
        return Math.round(value * factor) / factor;
    }
}
