package com.sincgars.console.module.demo.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.ws.SocketSessionRegistry;
import com.sincgars.console.module.demo.dto.IncomingCallRequest;
import com.sincgars.console.module.demo.service.DemoService;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.mapper.RadioStationMapper;
import org.springframework.stereotype.Service;
import org.springframework.util.StringUtils;

import java.time.LocalDateTime;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ThreadLocalRandom;

/**
 * 演示控制服务实现：来电由后台统一触发，前端不再自行模拟。
 */
@Service
public class DemoServiceImpl implements DemoService {

    private static final int DEFAULT_DURATION_SECONDS = 8;

    /** 本台电台代表指挥终端自身，不能作为来电方 */
    private static final String SELF_RADIO_NAME = "本台";

    private final RadioStationMapper radioStationMapper;
    private final SocketSessionRegistry socketSessionRegistry;

    public DemoServiceImpl(RadioStationMapper radioStationMapper,
                           SocketSessionRegistry socketSessionRegistry) {
        this.radioStationMapper = radioStationMapper;
        this.socketSessionRegistry = socketSessionRegistry;
    }

    @Override
    public Map<String, Object> triggerIncomingCall(IncomingCallRequest request) {
        IncomingCallRequest query = request == null ? new IncomingCallRequest() : request;
        String code = trimToNull(query.getRadioCode());
        String name = trimToNull(query.getRadioName());

        if (code != null) {
            RadioStation station = radioStationMapper.selectOne(Wrappers.<RadioStation>lambdaQuery()
                    .eq(RadioStation::getCode, code)
                    .last("LIMIT 1"));
            if (name == null) {
                name = station != null ? station.getName() : "电台 " + code;
            }
        } else {
            RadioStation station = pickStation();
            code = station.getCode();
            if (name == null) {
                name = station.getName();
            }
        }

        int duration = query.getDurationSeconds() == null
                ? DEFAULT_DURATION_SECONDS
                : Math.max(1, Math.min(120, query.getDurationSeconds()));

        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("callId", "CALL-" + UUID.randomUUID().toString().replace("-", "").substring(0, 12).toUpperCase());
        payload.put("code", code);
        payload.put("name", name);
        payload.put("durationSeconds", duration);
        payload.put("startedAt", LocalDateTime.now().toString());

        socketSessionRegistry.broadcast("radioCall", payload);
        return payload;
    }

    private RadioStation pickStation() {
        List<RadioStation> online = radioStationMapper.selectList(Wrappers.<RadioStation>lambdaQuery()
                .eq(RadioStation::getStatus, "online")
                .ne(RadioStation::getName, SELF_RADIO_NAME));
        if (online.isEmpty()) {
            online = radioStationMapper.selectList(Wrappers.<RadioStation>lambdaQuery()
                    .ne(RadioStation::getName, SELF_RADIO_NAME));
        }
        if (online.isEmpty()) {
            throw BusinessException.badRequest("暂无可用于模拟来电的电台");
        }
        return online.get(ThreadLocalRandom.current().nextInt(online.size()));
    }

    private String trimToNull(String value) {
        return StringUtils.hasText(value) ? value.trim() : null;
    }
}
