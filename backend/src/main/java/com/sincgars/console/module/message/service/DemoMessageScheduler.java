package com.sincgars.console.module.message.service;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.ws.SocketSessionRegistry;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.mapper.RadioStationMapper;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.boot.autoconfigure.condition.ConditionalOnProperty;
import org.springframework.context.annotation.Profile;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Component;

import java.math.BigDecimal;
import java.time.LocalDateTime;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ThreadLocalRandom;

/**
 * 演示数据推送（仅 dev 环境）。
 *
 * <p>原前端 mock 定时器已迁移到后端：按随机间隔由在线电台生成一条报文，
 * 落库后通过 WebSocket 广播给所有前端，保证列表中展示的数据全部来自数据库。</p>
 */
@Component
@Profile("dev")
@ConditionalOnProperty(name = "app.demo.push-enabled", havingValue = "true", matchIfMissing = true)
public class DemoMessageScheduler {

    private static final Logger log = LoggerFactory.getLogger(DemoMessageScheduler.class);

    /** 本台电台代表指挥终端自身，不参与模拟发信（避免自己给自己发报） */
    private static final String SELF_RADIO_NAME = "本台";

    private static final String[] TEXT_TEMPLATES = {
            "%s 呼叫本机，请求通联确认。",
            "%s 值守正常，链路稳定。",
            "%s 已到达指定海域，保持守听。",
    };

    private final CommMessageMapper messageMapper;
    private final RadioStationMapper radioStationMapper;
    private final SocketSessionRegistry registry;

    public DemoMessageScheduler(CommMessageMapper messageMapper,
                                RadioStationMapper radioStationMapper,
                                SocketSessionRegistry registry) {
        this.messageMapper = messageMapper;
        this.radioStationMapper = radioStationMapper;
        this.registry = registry;
    }

    @Scheduled(fixedDelayString = "${app.demo.push-interval-ms:18000}")
    public void push() {
        if (ThreadLocalRandom.current().nextDouble() > 0.6) {
            return;
        }
        List<RadioStation> radios = radioStationMapper.selectList(
                Wrappers.<RadioStation>lambdaQuery()
                        .eq(RadioStation::getStatus, "online")
                        .ne(RadioStation::getName, SELF_RADIO_NAME));
        if (radios.isEmpty()) {
            return;
        }
        RadioStation radio = radios.get(ThreadLocalRandom.current().nextInt(radios.size()));
        CommMessage message = buildMessage(radio);
        messageMapper.insert(message);
        registry.broadcast("radioComm", toPayload(radio, message));
        log.debug("演示报文推送：{} {} {}", radio.getCode(), message.getMsgType(), message.getMsgNo());
    }

    private CommMessage buildMessage(RadioStation radio) {
        int typeIndex = ThreadLocalRandom.current().nextInt(4);
        CommMessage message = new CommMessage();
        message.setMsgNo("M" + System.currentTimeMillis() + ThreadLocalRandom.current().nextInt(1000, 9999));
        message.setDirection("receive");
        message.setSenderType("radio");
        message.setRadioCode(radio.getCode());
        message.setRadioName(radio.getName());
        message.setIsRead(0);
        message.setIsFavorite(0);
        message.setMentions("");
        message.setSentAt(LocalDateTime.now());

        if (typeIndex < 2) {
            int seconds = 5 + ThreadLocalRandom.current().nextInt(10);
            message.setMsgType("audio");
            message.setDuration(String.format("00:%02d", seconds));
            message.setFileSize(Math.max(1, seconds * 32) + " KB");
            message.setSampleRate("16 kHz");
            message.setMimeType("audio/wav");
            message.setContent("PCM 话音 · 对方发起呼叫");
        } else if (typeIndex == 2) {
            double lng = 120 + ThreadLocalRandom.current().nextDouble() * 4;
            double lat = 38 + ThreadLocalRandom.current().nextDouble() * 2;
            message.setMsgType("location");
            message.setArea(radio.getName() + " 位置上报");
            message.setLongitude(BigDecimal.valueOf(lng).setScale(6, java.math.RoundingMode.HALF_UP));
            message.setLatitude(BigDecimal.valueOf(lat).setScale(6, java.math.RoundingMode.HALF_UP));
            message.setAccuracy("±15 m");
        } else {
            message.setMsgType("text");
            message.setContent(String.format(
                    TEXT_TEMPLATES[ThreadLocalRandom.current().nextInt(TEXT_TEMPLATES.length)],
                    radio.getName()));
        }
        return message;
    }

    private Map<String, Object> toPayload(RadioStation radio, CommMessage message) {
        Map<String, Object> payload = new HashMap<>();
        payload.put("id", message.getId());
        payload.put("code", radio.getCode());
        payload.put("name", radio.getName());
        payload.put("type", message.getMsgType());
        payload.put("content", message.getContent());
        if (message.getDuration() != null) {
            payload.put("duration", message.getDuration());
        }
        if (message.getFileSize() != null) {
            payload.put("size", message.getFileSize());
        }
        if (message.getMimeType() != null) {
            payload.put("mime", message.getMimeType());
        }
        if (message.getArea() != null) {
            payload.put("area", message.getArea());
            payload.put("lng", message.getLongitude() + "°E");
            payload.put("lat", message.getLatitude() + "°N");
            payload.put("accuracy", message.getAccuracy());
        }
        payload.put("sentAt", message.getSentAt() == null ? null : message.getSentAt().toString());
        return payload;
    }
}
