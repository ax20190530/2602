package com.sincgars.console.common.ws;

import org.springframework.stereotype.Component;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

/**
 * 电台通讯实时通道处理器：接收心跳，连接生命周期交由注册表管理。
 */
@Component
public class RadioCommSocketHandler extends TextWebSocketHandler {

    private final SocketSessionRegistry registry;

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
        if (payload != null && payload.contains("ping")) {
            session.sendMessage(new TextMessage("{\"type\":\"pong\",\"payload\":" + System.currentTimeMillis() + "}"));
        }
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) {
        registry.remove(session);
    }
}
