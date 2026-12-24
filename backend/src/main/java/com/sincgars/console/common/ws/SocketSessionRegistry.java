package com.sincgars.console.common.ws;

import com.fasterxml.jackson.databind.ObjectMapper;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;

import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

/**
 * WebSocket 会话注册表：维护在线连接并按业务事件广播。
 */
@Component
public class SocketSessionRegistry {

    private static final Logger log = LoggerFactory.getLogger(SocketSessionRegistry.class);

    private final Set<WebSocketSession> sessions = ConcurrentHashMap.newKeySet();
    private final ObjectMapper objectMapper = new ObjectMapper();

    public void add(WebSocketSession session) {
        sessions.add(session);
        log.info("WebSocket 连接建立，当前在线 {} 个", sessions.size());
    }

    public void remove(WebSocketSession session) {
        sessions.remove(session);
        log.info("WebSocket 连接关闭，当前在线 {} 个", sessions.size());
    }

    public int onlineCount() {
        return sessions.size();
    }

    /**
     * 广播事件，报文格式与前端 socket 工具约定一致：{ "type": "...", "payload": {...} }
     */
    public void broadcast(String type, Object payload) {
        doBroadcast((String) null, type, payload);
    }

    /**
     * 广播给除 origin 之外的所有连接（实时话音流转发使用，避免回声）
     */
    public void broadcastExcept(WebSocketSession origin, String type, Object payload) {
        doBroadcast(origin != null ? origin.getId() : null, type, payload);
    }

    /**
     * 按会话 ID 排除发送方广播（C++ 回环话音转发给除 A 外的在线会话）
     */
    public void broadcastExcept(String originSessionId, String type, Object payload) {
        doBroadcast(originSessionId, type, payload);
    }

    public void send(WebSocketSession session, String type, Object payload) {
        Map<String, Object> envelope = new LinkedHashMap<>();
        envelope.put("type", type);
        envelope.put("payload", payload);
        try {
            synchronized (session) {
                if (session.isOpen()) session.sendMessage(new TextMessage(objectMapper.writeValueAsString(envelope)));
            }
        } catch (Exception e) {
            log.warn("定向消息发送失败 {}", type);
        }
    }

    private void doBroadcast(WebSocketSession origin, String type, Object payload) {
        doBroadcast(origin != null ? origin.getId() : null, type, payload);
    }

    private void doBroadcast(String originSessionId, String type, Object payload) {
        if (sessions.isEmpty()) {
            return;
        }
        String text;
        try {
            Map<String, Object> envelope = new LinkedHashMap<>();
            envelope.put("type", type);
            envelope.put("payload", payload);
            text = objectMapper.writeValueAsString(envelope);
        } catch (Exception e) {
            log.warn("WebSocket 消息序列化失败: {}", e.getMessage());
            return;
        }
        TextMessage message = new TextMessage(text);
        sessions.forEach(session -> {
            if (originSessionId != null && originSessionId.equals(session.getId())) {
                return;
            }
            try {
                if (session.isOpen()) {
                    synchronized (session) { session.sendMessage(message); }
                } else {
                    sessions.remove(session);
                }
            } catch (Exception e) {
                sessions.remove(session);
                log.debug("WebSocket 推送失败，已移除会话: {}", e.getMessage());
            }
        });
    }
}
