package com.sincgars.console.common.ws;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.sincgars.console.module.message.service.VoiceArchive;
import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import com.sincgars.console.security.JwtUtils;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

import javax.annotation.PreDestroy;
import java.io.ByteArrayOutputStream;
import java.util.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** 单个公共组。浏览器、桥接读线程、断线和超时在同一把锁下顺序变更发话权。 */
@Component
public class RadioCommSocketHandler extends TextWebSocketHandler {
    private static final Logger log = LoggerFactory.getLogger(RadioCommSocketHandler.class);
    private final ObjectMapper json = new ObjectMapper();
    private final SocketSessionRegistry registry;
    private final RadioBridgeClient bridge;
    private final JwtUtils jwt;
    private final VoiceArchive archive;
    private final ExecutorService saves = Executors.newSingleThreadExecutor();
    private final Map<WebSocketSession, Member> members = new HashMap<>();
    // 数据收件端独立于实时话音开关。
    private final Map<WebSocketSession, Member> inboxes = new HashMap<>();

    public synchronized Map<WebSocketSession, String> recipients() {
        Map<WebSocketSession, String> snapshot = new HashMap<>();
        inboxes.forEach((s, m) -> {
            if (!s.isOpen()) return;
            try { jwt.parse(m.token); snapshot.put(s, m.owner); }
            catch (RuntimeException expired) { /* 登录过期不再投递 */ }
        });
        return snapshot;
    }

    public synchronized void deliver(Map<WebSocketSession, String> recipients, Map<String, String> ids) {
        recipients.forEach((s, owner) -> {
            Member current = inboxes.get(s);
            if (current != null && current.owner.equals(owner))
                registry.send(s, "attachmentSaved", Collections.singletonMap("id", ids.get(owner)));
        });
    }

    public void notifyInboxes(String event, Object payload) {
        recipients().keySet().forEach(s -> registry.send(s,event,payload));
    }

    private Call active;
    private boolean bridgeOnline;

    public RadioCommSocketHandler(SocketSessionRegistry registry, RadioBridgeClient bridge,
                                  JwtUtils jwt, VoiceArchive archive) {
        this.registry = registry;
        this.bridge = bridge;
        this.jwt = jwt;
        this.archive = archive;
        bridge.onVoice(this::receive);
    }

    private static final class Member {
        final String owner, token;
        Member(String owner, String token) { this.owner = owner; this.token = token; }
    }

    private static final class Call {
        final String id = "ptt-" + UUID.randomUUID();
        final String request;
        final WebSocketSession sender;
        final Map<WebSocketSession, Member> audience;
        final ByteArrayOutputStream audio = new ByteArrayOutputStream();
        final long start = System.nanoTime();
        long lastRx = start;
        int sent, received;
        String remoteId, source;
        boolean granted, ending, interrupted;

        Call(WebSocketSession sender, String request, Map<WebSocketSession, Member> members) {
            this.sender = sender;
            this.request = request;
            this.audience = new HashMap<>(members);
        }
    }

    @Override public void afterConnectionEstablished(WebSocketSession s) { registry.add(s); }

    @Override public void afterConnectionClosed(WebSocketSession s, CloseStatus status) {
        synchronized (this) { inboxes.remove(s); }
        leave(s);
        registry.remove(s);
    }

    private synchronized void leave(WebSocketSession s) {
        members.remove(s);
        if (active == null) return;
        if (active.sender == s) end(active, true);
        else active.audience.remove(s);
    }

    private void error(WebSocketSession s, String request, String message) {
        Map<String,String> data = new HashMap<>();
        data.put("request", request);
        data.put("message", message);
        registry.send(s, "voiceError", data);
    }

    @Override protected void handleTextMessage(WebSocketSession s, TextMessage message) throws Exception {
        JsonNode root = json.readTree(message.getPayload());
        if (root == null) return;
        String type = root.path("type").asText();
        JsonNode p = root.path("payload");
        if ("ping".equals(type)) {
            registry.send(s, "pong", System.currentTimeMillis());
        } else if ("attachmentLeave".equals(type)) {
            synchronized (this) { inboxes.remove(s); }
        } else if ("attachmentJoin".equals(type)) {
            String token = p.path("token").asText();
            synchronized (this) {
                inboxes.remove(s);
                try {
                    String owner = VoiceArchive.owner(jwt.parse(token).getId(), p.path("device").asText());
                    if (owner != null) inboxes.put(s, new Member(owner, token));
                } catch (RuntimeException expired) { /* 保持未注册 */ }
                registry.send(s, "attachmentJoined", inboxes.containsKey(s));
            }
        } else if ("voiceJoin".equals(type)) {
            String token = p.path("token").asText();
            try {
                String owner = VoiceArchive.owner(jwt.parse(token).getId(), p.path("device").asText());
                if (owner == null) throw new IllegalArgumentException();
                synchronized (this) {
                    leave(s);
                    members.put(s, new Member(owner, token));
                    registry.send(s, "voiceJoined", bridge.ready("voice"));
                }
            } catch (RuntimeException ex) {
                leave(s);
                error(s, "", "实时话音登录已失效，请重新登录");
            }
        } else if ("voiceLeave".equals(type)) leave(s);
        else if (type.startsWith("voice")) transmit(s, type, p);
    }

    private synchronized void transmit(WebSocketSession s, String type, JsonNode p) {
        if (!members.containsKey(s)) return;
        String request = p.path("request").asText();
        if ("voiceStart".equals(type)) {
            if (request.isEmpty() || request.length() > 80) return;
            if (active != null) { error(s, request, "对讲占用中，请稍后重新按住讲话"); return; }
            Call c = new Call(s, request, Collections.singletonMap(s, members.get(s)));
            try { bridge.claim("voice", c.id); }
            catch (RuntimeException busy) { error(s,request,busy.getMessage()); return; }
            active = c;
            c.source = bridge.networkId();
            bridge.startVoice(c.id,8000).whenComplete((v,e) -> {
                synchronized (RadioCommSocketHandler.this) {
                    if (c != active || c.ending) return;
                    if (e != null || !"voiceStarted".equals(v.path("type").asText())
                            || !c.id.equals(v.path("callId").asText())) { fail(c); return; }
                    c.granted = true;
                    c.lastRx = System.nanoTime();
                    Map<String,String> grant = new HashMap<>();
                    grant.put("request",c.request);
                    grant.put("callId",c.id);
                    registry.send(s,"voiceGranted",grant);
                }
            });
            return;
        }
        Call c = active;
        if (c == null || c.sender != s || c.ending || !c.request.equals(request)) return;
        if ("voiceStop".equals(type)) {
            end(c, p.path("interrupted").asBoolean());
        } else if ("voiceFrame".equals(type) && c.granted && c.id.equals(p.path("callId").asText())
                && p.path("seq").asInt(-1) == c.sent) {
            String frame = p.path("frame").asText();
            byte[] pcm = decode(frame);
            if (pcm == null) return;
            c.audio.write(pcm,0,pcm.length);
            c.lastRx = System.nanoTime();
            if (!bridge.sendVoiceFrame(c.id, c.sent++, frame)) fail(c);
            else if (c.sent == 3000) end(c, false);
        }
    }

    private static byte[] decode(String frame) {
        if (frame.length() != 216) return null;
        try {
            byte[] bytes = Base64.getDecoder().decode(frame);
            return bytes.length == 160 ? bytes : null;
        } catch (IllegalArgumentException e) { return null; }
    }

    private void end(Call c, boolean interrupted) {
        if (c.ending) return;
        c.ending = true;
        c.interrupted = interrupted;
        c.lastRx = System.nanoTime();
        if (!bridge.isConnected()) { fail(c); return; }
        bridge.endVoice(c.id).whenComplete((v,e) -> {
            synchronized (RadioCommSocketHandler.this) {
                if (active != c) return;
                if (e != null || !"voiceResult".equals(v.path("type").asText()) || !v.path("ok").asBoolean()
                        || !c.id.equals(v.path("callId").asText()) || v.path("alawBytes").asInt(-1) != c.audio.size())
                    fail(c);
                else finish(c);
            }
        });
    }

    // 接收端没有本站发话请求。录音由本站 Java 按接收帧归档，与浏览器出声无关。
    private synchronized void receive(JsonNode node) {
        String type = node.path("type").asText();
        String id = node.path("callId").asText();
        if ("error".equals(type)) {
            if (active != null && active.sender != null) fail(active);
            return;
        }
        if ("rxVoiceStart".equals(type)) {
            if (active != null || id.isEmpty()) return;
            Call next = new Call(null,"",inboxes);
            next.remoteId = id;
            next.source = node.path("radioCode").asText();
            if (!next.source.matches("[0-9]{1,16}")) next.source = "";
            if (next.source.equals(bridge.networkId())) return;
            bridge.claim("voice",next.id);
            active = next;
            next.granted = true;
            next.audience.keySet().forEach(s -> registry.send(s,"voiceStart",node));
            return;
        }
        Call c = active;
        if (c == null || !id.equals(c.remoteId)) return;
        if ("rxVoiceFrame".equals(type)) {
            byte[] raw = decode(node.path("frame").asText());
            if (raw == null || node.path("seq").asInt(-1) != c.received || c.received >= 3100) {
                fail(c); return;
            }
            c.audio.write(raw,0,raw.length);
            c.received++;
            c.lastRx = System.nanoTime();
            c.audience.keySet().forEach(s -> registry.send(s,"voiceFrame",node));
        } else if ("rxVoiceEnd".equals(type)) {
            c.interrupted = node.path("interrupted").asBoolean() || node.path("frames").asInt(-1) != c.received;
            finish(c);
        }
    }

    private synchronized void fail(Call c) {
        if (active != c) return;
        c.interrupted = true;
        if (c.sender != null && !c.ending && bridge.isConnected()) bridge.endVoice(c.id);
        c.audience.keySet().forEach(s -> error(s, c.request, "话音传输中断，请检查本站设备连接"));
        finish(c);
    }

    private void finish(Call c) {
        active = null;
        bridge.release(c.id);
        Map<String,Object> stop = new HashMap<>();
        stop.put("callId", c.sender == null ? c.remoteId : c.id);
        stop.put("request", c.request);
        stop.put("interrupted", c.interrupted);
        c.audience.keySet().forEach(s -> registry.send(s, "voiceStop", stop));
        log.info("公共对讲 {} 下发 {} 帧，接收 {} 帧，中断 {}", c.id, c.sent, c.received, c.interrupted);
        if (c.audio.size() == 0 || c.audience.isEmpty()) return;
        saves.execute(() -> {
            try {
                Set<String> owners = new HashSet<>();
                c.audience.values().forEach(m -> owners.add(m.owner));
                Map<String, String> ids = archive.save(c.id, c.audio.toByteArray(), c.sender == null ? "" : c.audience.get(c.sender).owner, owners, c.interrupted, c.source);
                c.audience.forEach((s, m) -> {
                    Map<String,String> record = new HashMap<>();
                    record.put("callId", c.id);
                    record.put("id", ids.get(m.owner));
                    registry.send(s, "voiceSaved", record);
                });
            } catch (Exception e) {
                log.error("对讲录音保存失败 {}", c.id, e);
                c.audience.keySet().forEach(s -> registry.send(s, "voiceSaveError", "对讲录音保存失败"));
            }
        });
    }

    @Scheduled(fixedDelay = 250)
    public synchronized void watchdog() {
        boolean online = bridge.ready("voice");
        if (bridgeOnline != online) {
            bridgeOnline = online;
            members.keySet().forEach(s -> registry.send(s, "voiceBridge", online));
        }
        Call c = active;
        if (c == null) return;
        long now = System.nanoTime();
        if (!online || now - c.lastRx > (c.ending || !c.granted ? 12000000000L : 5000000000L)) fail(c);
        else if (c.sender != null && !c.ending && now - c.start >= 60000000000L) end(c, false);
    }

    @Scheduled(fixedDelay = 15000)
    public synchronized void checkMembership() {
        new HashMap<>(members).forEach((s, m) -> {
            try { jwt.parse(m.token); }
            catch (RuntimeException ex) { leave(s); error(s, "", "登录已失效，请重新登录"); }
        });
    }

    @PreDestroy public synchronized void shutdown() {
        if (active != null) {
            active.interrupted = true;
            finish(active);
        }
        saves.shutdown();
        try { saves.awaitTermination(5, java.util.concurrent.TimeUnit.SECONDS); }
        catch (InterruptedException e) { Thread.currentThread().interrupt(); }
    }
}
