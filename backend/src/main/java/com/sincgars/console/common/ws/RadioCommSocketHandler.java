package com.sincgars.console.common.ws;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * 电台通讯实时通道处理器：心跳、实时话音帧转发（8 kHz / 8 bit A-law，20 ms/帧）。
 * 话音帧不落库，仅在在线客户端之间实时转发。
 */
@Component
public class RadioCommSocketHandler extends TextWebSocketHandler {

    /** 允许转发的话音事件 */
    private static final Set<String> VOICE_EVENTS = Collections.unmodifiableSet(
            new HashSet<>(Arrays.asList("voiceStart", "voiceFrame", "voiceStop")));

    /** 单帧 base64 上限：160 字节编码后约 216 字符，留足余量 */
    private static final int MAX_FRAME_LENGTH = 1024;

    private final SocketSessionRegistry registry;
    private final ObjectMapper objectMapper = new ObjectMapper();

    public RadioCommSocketHandler(SocketSessionRegistry registry) {
        this.registry = registry;
    }

    @Override
    public void afterConnectionEstablished(WebSocketSession session) {
        registry.add(session);
    }

    @Override
    protected void handleTextMessage(WebSocketSession session, TextMessage message) throws Exception {
        String payload = message.getPayload();
        if (payload == null || payload.trim().isEmpty()) {
            return;
        }
        if (payload.contains("\"ping\"")) {
            session.sendMessage(new TextMessage("{\"type\":\"pong\",\"payload\":" + System.currentTimeMillis() + "}"));
            return;
        }

        JsonNode root;
        try {
            root = objectMapper.readTree(payload);
        } catch (Exception e) {
            return;
        }
        String type = root.path("type").asText("");
        if (!VOICE_EVENTS.contains(type)) {
            return;
        }
        JsonNode data = root.get("payload");
        if (data == null || !data.isObject()) {
            return;
        }
        if ("voiceFrame".equals(type) && data.path("frame").asText("").length() > MAX_FRAME_LENGTH) {
            return;
        }
        // 按原事件名转发给其他在线客户端，发送方自己不回显
        registry.broadcastExcept(session, type, objectMapper.convertValue(data, Map.class));
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) {
        registry.remove(session);
    }
}
