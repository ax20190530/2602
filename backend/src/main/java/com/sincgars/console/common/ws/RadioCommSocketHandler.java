package com.sincgars.console.common.ws;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;
import org.springframework.util.StringUtils;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicLong;

/**
 * 电台通讯实时通道处理器：心跳、实时话音帧转发（8 kHz / 8 bit A-law，20 ms/帧）。
 *
 * <p>话音事件保留原有浏览器间实时转发；当 {@code radio.bridge.enabled=true} 时，
 * 同时将 voiceStart/voiceFrame/voiceStop 映射为 C++ 桥接协议（voiceStart/voiceFrame/voiceEnd）
 * 经 {@link RadioBridgeClient} 发往 127.0.0.1:9100，由桥接层解码为 PCM16 并驱动 FPGA 发送。</p>
 */
@Component
public class RadioCommSocketHandler extends TextWebSocketHandler {

    private static final Logger log = LoggerFactory.getLogger(RadioCommSocketHandler.class);

    /** 允许转发的话音事件 */
    private static final Set<String> VOICE_EVENTS = Collections.unmodifiableSet(
            new HashSet<>(Arrays.asList("voiceStart", "voiceFrame", "voiceStop")));

    /** 单帧 base64 上限：160 字节编码后约 216 字符，留足余量 */
    private static final int MAX_FRAME_LENGTH = 1024;

    private final SocketSessionRegistry registry;
    private final RadioBridgeClient radioBridge;
    private final ObjectMapper objectMapper = new ObjectMapper();
    private final ConcurrentHashMap<String, VoiceSession> voiceSessions = new ConcurrentHashMap<>();
    private final AtomicLong callSeq = new AtomicLong(0);

    public RadioCommSocketHandler(SocketSessionRegistry registry, RadioBridgeClient radioBridge) {
        this.registry = registry;
        this.radioBridge = radioBridge;
    }

    @Override
    public void afterConnectionEstablished(WebSocketSession session) {
        registry.add(session);
    }

    @Override
    protected void handleTextMessage(WebSocketSession session, TextMessage message) throws Exception {
        String raw = message.getPayload();
        if (raw == null || raw.trim().isEmpty()) {
            return;
        }
        if (raw.contains("\"ping\"")) {
            session.sendMessage(new TextMessage("{\"type\":\"pong\",\"payload\":" + System.currentTimeMillis() + "}"));
            return;
        }

        JsonNode root;
        try {
            root = objectMapper.readTree(raw);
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

        @SuppressWarnings("unchecked")
        Map<String, Object> payload = objectMapper.convertValue(data, Map.class);
        String sessionId = session.getId();

        if ("voiceStart".equals(type)) {
            handleVoiceStart(session, sessionId, data, payload);
        } else if ("voiceFrame".equals(type)) {
            handleVoiceFrame(session, sessionId, data, payload);
        } else {
            handleVoiceStop(session, sessionId, data, payload);
        }
    }

    private void handleVoiceStart(WebSocketSession session, String sessionId,
                                  JsonNode data, Map<String, Object> payload) {
        String callId = data.path("callId").asText("");
        if (!StringUtils.hasText(callId)) {
            callId = "vc-" + sessionId + "-" + callSeq.incrementAndGet();
        }
        int sampleRate = data.path("sampleRate").asInt(0);
        if (sampleRate <= 0) {
            sampleRate = data.path("rate").asInt(8000);
        }
        payload.put("callId", callId);
        payload.put("sampleRate", sampleRate);

        VoiceSession previous = voiceSessions.put(sessionId, new VoiceSession(callId));
        if (previous != null) {
            finishBridgeVoice(previous.callId);
        }
        // 保留原有浏览器间实时转发，发送方自己不回显
        registry.broadcastExcept(session, "voiceStart", payload);

        if (!radioBridge.isEnabled()) {
            return;
        }
        final String activeCallId = callId;
        final VoiceSession current = voiceSessions.get(sessionId);
        CompletableFuture<JsonNode> future = radioBridge.startVoice(callId, sampleRate);
        future.whenComplete((response, error) -> {
            if (error == null) {
                return;
            }
            if (current != null) {
                current.bridgeFailed = true;
            }
            String message = errorMessage(error);
            log.warn("话音开始下发桥接失败 callId={}: {}", activeCallId, message);
            broadcastBridgeError("voiceStart", activeCallId, message);
        });
    }

    private void handleVoiceFrame(WebSocketSession session, String sessionId,
                                  JsonNode data, Map<String, Object> payload) {
        VoiceSession state = voiceSessions.get(sessionId);
        String callId = state != null ? state.callId : data.path("callId").asText("");
        if (StringUtils.hasText(callId)) {
            payload.put("callId", callId);
        }
        registry.broadcastExcept(session, "voiceFrame", payload);

        if (state == null || state.bridgeFailed || !radioBridge.isEnabled()) {
            return;
        }
        String frame = data.path("frame").asText("");
        if (frame.isEmpty()) {
            return;
        }
        radioBridge.sendVoiceFrame(state.callId, data.path("seq").asInt(0), frame);
    }

    private void handleVoiceStop(WebSocketSession session, String sessionId,
                                 JsonNode data, Map<String, Object> payload) {
        VoiceSession state = voiceSessions.remove(sessionId);
        String callId = state != null ? state.callId : data.path("callId").asText("");
        if (StringUtils.hasText(callId)) {
            payload.put("callId", callId);
        }
        registry.broadcastExcept(session, "voiceStop", payload);
        if (state != null) {
            finishBridgeVoice(state.callId);
        }
    }

    /** 通知桥接结束本次话音会话，并把桥接回执广播给在线客户端 */
    private void finishBridgeVoice(String callId) {
        if (!radioBridge.isEnabled()) {
            return;
        }
        radioBridge.endVoice(callId).whenComplete((response, error) -> {
            if (error != null) {
                String message = errorMessage(error);
                log.warn("话音结束下发桥接失败 callId={}: {}", callId, message);
                broadcastBridgeError("voiceEnd", callId, message);
                return;
            }
            registry.broadcast("voiceResult", objectMapper.convertValue(response, Map.class));
        });
    }

    private void broadcastBridgeError(String stage, String callId, String message) {
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("stage", stage);
        payload.put("callId", callId);
        payload.put("message", message);
        registry.broadcast("bridgeError", payload);
    }

    private static String errorMessage(Throwable error) {
        Throwable cause = error;
        while (cause.getCause() != null) {
            cause = cause.getCause();
        }
        return cause.getMessage() != null ? cause.getMessage() : "电台桥接调用失败";
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) {
        VoiceSession state = voiceSessions.remove(session.getId());
        if (state != null) {
            finishBridgeVoice(state.callId);
        }
        registry.remove(session);
    }

    /** 每个浏览器会话当前进行中的话音会话（映射桥接端 callId） */
    private static final class VoiceSession {
        private final String callId;
        private volatile boolean bridgeFailed = false;

        private VoiceSession(String callId) {
            this.callId = callId;
        }
    }
}
