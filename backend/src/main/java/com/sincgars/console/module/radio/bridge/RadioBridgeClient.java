package com.sincgars.console.module.radio.bridge;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.sincgars.console.common.ws.SocketSessionRegistry;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;
import org.springframework.util.StringUtils;

import javax.annotation.PostConstruct;
import javax.annotation.PreDestroy;
import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.time.LocalDateTime;
import java.util.ArrayList;
import java.util.Base64;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledFuture;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.concurrent.atomic.AtomicLong;

/**
 * C++ 电台桥接客户端：与一个或多个 radio_bridge 保持长连接，按 NDJSON（每行一条 JSON）收发。
 *
 * <p>默认第一个节点为主节点（发送端 127.0.0.1:9100），负责 txData、话音下发、附件回传与状态查询；
 * 其余节点（如接收端 127.0.0.1:9101）只接收其主动上报的 rxData/rxVoiceFile 等事件。</p>
 */
@Component
public class RadioBridgeClient {

    private static final Logger log = LoggerFactory.getLogger(RadioBridgeClient.class);

    private final RadioBridgeProperties properties;
    private final SocketSessionRegistry registry;
    private final ObjectMapper objectMapper = new ObjectMapper();
    private final ConcurrentHashMap<String, RxVoiceSession> rxVoiceSessions = new ConcurrentHashMap<>();
    /** 话音 callId → 发送方 A 的 WebSocket 会话 ID：C++ 回环广播时排除 A 自己 */
    private final ConcurrentHashMap<String, String> voiceOrigins = new ConcurrentHashMap<>();
    private final AtomicLong requestId = new AtomicLong(0);
    private final ScheduledExecutorService scheduler = Executors.newSingleThreadScheduledExecutor(r -> {
        Thread thread = new Thread(r, "radio-bridge-scheduler");
        thread.setDaemon(true);
        return thread;
    });

    private volatile java.util.function.Consumer<JsonNode> relayListener = node -> {};

    public void onRelay(java.util.function.Consumer<JsonNode> listener) {
        relayListener = listener;
    }

    private final List<BridgeConnection> connections = new ArrayList<>();
    private volatile BridgeConnection primary;
    private volatile boolean running = true;

    public RadioBridgeClient(RadioBridgeProperties properties, SocketSessionRegistry registry) {
        this.properties = properties;
        this.registry = registry;
    }

    @PostConstruct
    public void start() {
        if (!properties.isEnabled()) {
            log.info("电台桥接未启用（radio.bridge.enabled=false），/radio/data 与真实电台话音下发将不可用");
            return;
        }
        List<RadioBridgeProperties.Node> nodes = resolveNodes();
        for (RadioBridgeProperties.Node node : nodes) {
            BridgeConnection connection = new BridgeConnection(node.getName(), node.getHost(), node.getPort());
            connections.add(connection);
            if (primary == null) {
                primary = connection;
            }
        }
        if (connections.isEmpty()) {
            log.warn("电台桥接未配置任何有效节点，/radio/data 与真实电台话音下发将不可用");
            return;
        }
        for (final BridgeConnection connection : connections) {
            scheduler.scheduleWithFixedDelay(connection::maintainConnection, 0,
                    Math.max(500, properties.getReconnectIntervalMs()), TimeUnit.MILLISECONDS);
        }
        if (connections.size() == 1) {
            BridgeConnection only = connections.get(0);
            log.info("电台桥接客户端已启动，目标 [{}] {}:{}", only.name, only.host, only.port);
        } else {
            StringBuilder targets = new StringBuilder();
            for (BridgeConnection connection : connections) {
                if (targets.length() > 0) {
                    targets.append(", ");
                }
                targets.append(connection.name).append('=').append(connection.host).append(':').append(connection.port);
            }
            log.info("电台桥接客户端已启动，共 {} 个节点：{}（主节点 [{}]）",
                    connections.size(), targets, primary.name);
        }
    }

    @PreDestroy
    public void stop() {
        running = false;
        scheduler.shutdownNow();
        for (BridgeConnection connection : connections) {
            connection.closeQuietly("服务关闭");
        }
    }

    private List<RadioBridgeProperties.Node> resolveNodes() {
        List<RadioBridgeProperties.Node> result = new ArrayList<>();
        if (properties.getNodes() != null && !properties.getNodes().isEmpty()) {
            for (RadioBridgeProperties.Node node : properties.getNodes()) {
                if (node == null || !StringUtils.hasText(node.getHost()) || node.getPort() <= 0) {
                    continue;
                }
                RadioBridgeProperties.Node copy = new RadioBridgeProperties.Node();
                copy.setName(StringUtils.hasText(node.getName())
                        ? node.getName().trim() : ("node-" + (result.size() + 1)));
                copy.setHost(node.getHost().trim());
                copy.setPort(node.getPort());
                result.add(copy);
            }
        }
        if (result.isEmpty()) {
            RadioBridgeProperties.Node legacy = new RadioBridgeProperties.Node();
            legacy.setName("primary");
            legacy.setHost(properties.getHost());
            legacy.setPort(properties.getPort());
            result.add(legacy);
        }
        return result;
    }

    public boolean isEnabled() {
        return properties.isEnabled();
    }

    public boolean isConnected() {
        BridgeConnection current = primary;
        return current != null && current.isConnected();
    }

    public String getHost() {
        BridgeConnection current = primary;
        return current != null ? current.host : properties.getHost();
    }

    public int getPort() {
        BridgeConnection current = primary;
        return current != null ? current.port : properties.getPort();
    }

    /** 返回所有桥接节点的连接概况，供 /radio/status 展示 */
    public List<Map<String, Object>> getNodesStatus() {
        List<Map<String, Object>> result = new ArrayList<>();
        for (BridgeConnection connection : connections) {
            Map<String, Object> item = new LinkedHashMap<>();
            item.put("name", connection.name);
            item.put("host", connection.host);
            item.put("port", connection.port);
            item.put("connected", connection.isConnected());
            item.put("primary", connection == primary);
            result.add(item);
        }
        return result;
    }

    /** 查询主桥接状态（含 FPGA 连接、编解码器、话音会话状态） */
    public JsonNode queryStatus() throws IOException {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "status");
        return requirePrimary().request(body);
    }

    /**
     * 业务数据下发：{@code payload}（Base64）优先，否则按 UTF-8 发送 {@code text}。
     */
    public JsonNode sendData(String text, String base64Payload) throws IOException {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "txData");
        if (StringUtils.hasText(base64Payload)) {
            body.put("payload", base64Payload);
        } else {
            body.put("text", text);
        }
        return requirePrimary().request(body);
    }

    /** 记录一次话音发送的源 WebSocket 会话，供 C++ 回环广播时排除回声 */
    public void registerVoiceOrigin(String callId, String sessionId) {
        if (StringUtils.hasText(callId) && StringUtils.hasText(sessionId)) {
            voiceOrigins.put(callId, sessionId);
        }
    }

    public void unregisterVoiceOrigin(String callId) {
        if (StringUtils.hasText(callId)) {
            voiceOrigins.remove(callId);
        }
    }

    public CompletableFuture<JsonNode> startVoice(String callId, int sampleRate) {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceStart");
        body.put("relay", "group");
        body.put("callId", callId);
        body.put("sampleRate", sampleRate);
        return requestPrimaryAsync(body);
    }

    /**
     * 转发一帧 20 ms A-law（160 字节，Base64）；桥接端不回执，失败仅记录日志。
     *
     * @return 是否已写入桥接连接
     */
    public boolean sendVoiceFrame(String callId, int seq, String frameBase64) {
        BridgeConnection current = primary;
        if (!properties.isEnabled() || current == null || !current.isConnected()) {
            return false;
        }
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceFrame");
        body.put("relay", "group");
        body.put("callId", callId);
        body.put("seq", seq);
        body.put("frame", frameBase64);
        try {
            current.writeLine(body);
            return true;
        } catch (IOException e) {
            log.debug("话音帧写入桥接失败: {}", e.getMessage());
            return false;
        }
    }

    /**
     * 上传前台话音文件到桥接：桥接端打印前 100 字节，并把原始文件按原格式保存到本地。
     */
    public JsonNode sendVoiceFile(String fileName, String base64Payload) throws IOException {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceFile");
        body.put("fileName", fileName);
        body.put("payload", base64Payload);
        return requirePrimary().request(body);
    }

    public CompletableFuture<JsonNode> endVoice(String callId) {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceEnd");
        body.put("relay", "group");
        body.put("callId", callId);
        return requestPrimaryAsync(body);
    }

    /** 只有同一任务、同一序号且逐字节一致的 C++ 回传数据可以落盘。 */
    public byte[] relayAttachment(String transfer, int seq, byte[] bytes, boolean last) throws IOException {
        BridgeConnection current = requirePrimary();
        if (!current.isConnected()) throw new IOException("C++ 未连接");
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "attachmentChunk");
        body.put("transfer", transfer);
        body.put("seq", seq);
        body.put("last", last ? 1 : 0);
        body.put("data", java.util.Base64.getEncoder().encodeToString(bytes));
        JsonNode reply = current.request(body);
        if (!"attachmentResult".equals(reply.path("type").asText())
                || !transfer.equals(reply.path("transfer").asText()) || seq != reply.path("seq").asInt(-1))
            throw new IOException("附件分片回执不匹配");
        byte[] returned = reply.path("data").binaryValue();
        if (!java.util.Arrays.equals(bytes, returned)) throw new IOException("附件回传校验失败");
        return returned;
    }

    private BridgeConnection requirePrimary() throws IOException {
        BridgeConnection current = primary;
        if (current == null) {
            throw new IOException("电台桥接未配置");
        }
        return current;
    }

    private CompletableFuture<JsonNode> requestPrimaryAsync(Map<String, Object> body) {
        if (!properties.isEnabled()) {
            CompletableFuture<JsonNode> future = new CompletableFuture<>();
            future.completeExceptionally(new IOException("电台桥接未启用（radio.bridge.enabled=false）"));
            return future;
        }
        BridgeConnection current = primary;
        if (current == null) {
            CompletableFuture<JsonNode> future = new CompletableFuture<>();
            future.completeExceptionally(new IOException("电台桥接未配置"));
            return future;
        }
        return current.requestAsync(body);
    }

    /** 处理桥接端主动上报的接收事件：C++/FPGA → 后台 → 前端 WebSocket */
    private boolean handleAsyncEvent(String type, JsonNode node) {
        // 组内话音只交仲裁器，绝不进入模拟来电的全量广播。
        if ("group".equals(node.path("relay").asText()) || node.path("callId").asText().startsWith("ptt-")) {
            relayListener.accept(node);
            return true;
        }
        if ("rxData".equals(type)) {
            handleRxData(node);
            return true;
        }
        if ("rxVoiceStart".equals(type)) {
            handleRxVoiceStart(node);
            return true;
        }
        if ("rxVoiceFrame".equals(type)) {
            handleRxVoiceFrame(node);
            return true;
        }
        if ("rxVoiceEnd".equals(type)) {
            handleRxVoiceEnd(node);
            return true;
        }
        if ("rxVoiceFile".equals(type)) {
            handleRxVoiceFile(node);
            return true;
        }
        return false;
    }

    private void handleRxData(JsonNode node) {
        String text = node.path("text").asText("");
        if (!StringUtils.hasText(text)) {
            return;
        }
        String code = radioCode(node);
        String name = radioName(node, code);
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("code", code);
        payload.put("name", name);
        payload.put("type", "text");
        payload.put("content", text);
        payload.put("direction", "receive");
        payload.put("sentAt", LocalDateTime.now().toString());
        registry.broadcast("radioComm", payload);
        log.info("电台桥接上传数据已推送到前台 code={} content={}", code, text);
    }

    private void handleRxVoiceStart(JsonNode node) {
        String callId = node.path("callId").asText("");
        if (!StringUtils.hasText(callId)) {
            callId = "rx-" + requestId.incrementAndGet();
        }
        String code = radioCode(node);
        String name = radioName(node, code);
        rxVoiceSessions.put(callId, new RxVoiceSession(code, name));

        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("from", name);
        payload.put("code", code);
        payload.put("callId", callId);
        payload.put("sampleRate", 8000);
        broadcastRxVoice(callId, "voiceStart", payload);
        log.info("电台桥接上传话音开始 callId={} code={}", callId, code);
    }

    private void handleRxVoiceFrame(JsonNode node) {
        String callId = node.path("callId").asText("");
        String frame = node.path("frame").asText("");
        if (!StringUtils.hasText(frame) || frame.length() > 1024) {
            return;
        }
        RxVoiceSession session = rxVoiceSessions.get(callId);
        String code = session != null ? session.code : radioCode(node);
        String name = session != null ? session.name : radioName(node, code);
        if (session != null) {
            session.frames++;
        }
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("from", name);
        payload.put("code", code);
        payload.put("callId", callId);
        payload.put("seq", node.path("seq").asInt(0));
        payload.put("frame", frame);
        broadcastRxVoice(callId, "voiceFrame", payload);
    }

    private void handleRxVoiceEnd(JsonNode node) {
        String callId = node.path("callId").asText("");
        RxVoiceSession session = rxVoiceSessions.remove(callId);
        String code = session != null ? session.code : radioCode(node);
        String name = session != null ? session.name : radioName(node, code);

        Map<String, Object> stop = new LinkedHashMap<>();
        stop.put("from", name);
        stop.put("code", code);
        stop.put("callId", callId);
        broadcastRxVoice(callId, "voiceStop", stop);

        int frames = session != null ? session.frames : 0;
        int durationMs = node.path("durationMs").asInt(frames * 20);
        int seconds = Math.max(1, (int) Math.ceil(durationMs / 1000.0));
        String duration = String.format("%02d:%02d", seconds / 60, seconds % 60);

        Map<String, Object> audio = new LinkedHashMap<>();
        audio.put("code", code);
        audio.put("name", name);
        audio.put("type", "audio");
        audio.put("content", "实时话音 · 电台桥接上传");
        audio.put("duration", duration);
        audio.put("mime", "audio/wav");
        audio.put("direction", "receive");
        audio.put("sentAt", LocalDateTime.now().toString());
        broadcastRxVoice(callId, "radioComm", audio);
        voiceOrigins.remove(callId);
        log.info("电台桥接上传话音结束 callId={} frames={} duration={}", callId, frames, duration);
    }

    /** 按 callId 对应的发送方会话排除 A，广播给所有其它在线会话；无来源时全量广播 */
    private void broadcastRxVoice(String callId, String type, Map<String, Object> payload) {
        String originSessionId = StringUtils.hasText(callId) ? voiceOrigins.get(callId) : null;
        if (StringUtils.hasText(originSessionId)) {
            registry.broadcastExcept(originSessionId, type, payload);
        } else {
            registry.broadcast(type, payload);
        }
    }

    /** 处理桥接端上传的本地话音文件：转为前台可直接播放的 data URL 话音记录并广播 */
    private void handleRxVoiceFile(JsonNode node) {
        String fileName = node.path("fileName").asText("voice.wav");
        String payload = node.path("payload").asText("").trim();
        if (!StringUtils.hasText(payload) || payload.length() > 32 * 1024 * 1024) {
            log.warn("电台桥接上传话音文件无效或过大: fileName={} payloadLength={}",
                    fileName, payload.length());
            return;
        }
        byte[] audioBytes;
        try {
            audioBytes = Base64.getDecoder().decode(payload);
        } catch (IllegalArgumentException e) {
            log.warn("电台桥接上传话音文件 Base64 非法: fileName={}", fileName);
            return;
        }
        if (audioBytes.length == 0) {
            return;
        }
        String code = radioCode(node);
        String name = radioName(node, code);
        int durationMs = node.path("durationMs").asInt(0);
        int seconds = Math.max(1, (int) Math.ceil(durationMs / 1000.0));
        String duration = String.format("%02d:%02d", seconds / 60, seconds % 60);
        String mime = node.path("mime").asText("audio/wav");
        if (!StringUtils.hasText(mime)) {
            mime = "audio/wav";
        }

        Map<String, Object> audio = new LinkedHashMap<>();
        audio.put("code", code);
        audio.put("name", name);
        audio.put("type", "audio");
        audio.put("content", "话音文件 · " + fileName);
        audio.put("duration", duration);
        audio.put("size", formatFileSize(audioBytes.length));
        audio.put("mime", mime);
        audio.put("direction", "receive");
        audio.put("sentAt", LocalDateTime.now().toString());
        audio.put("src", "data:" + mime + ";base64," + payload);
        audio.put("autoPlay", Boolean.TRUE);
        registry.broadcast("radioComm", audio);
        log.info("电台桥接上传话音文件已推送到前台 fileName={} bytes={} duration={}",
                fileName, audioBytes.length, duration);
    }

    private static String formatFileSize(int bytes) {
        if (bytes < 1024 * 1024) {
            return Math.max(1, Math.round(bytes / 1024.0f)) + " KB";
        }
        return String.format("%.1f MB", bytes / (1024.0 * 1024.0));
    }

    private static String radioCode(JsonNode node) {
        String code = node.path("radioCode").asText("");
        return StringUtils.hasText(code) ? code : "02";
    }

    private static String radioName(JsonNode node, String code) {
        String name = node.path("radioName").asText("");
        return StringUtils.hasText(name) ? name : "电台" + code;
    }

    private static final class RxVoiceSession {
        private final String code;
        private final String name;
        private int frames;

        private RxVoiceSession(String code, String name) {
            this.code = code;
            this.name = name;
        }
    }

    /**
     * 单个桥接节点连接：维护自己的 socket、写锁、请求 id 与待响应表。
     */
    private final class BridgeConnection {
        private final String name;
        private final String host;
        private final int port;
        private final Object writeLock = new Object();
        private final AtomicLong requestId = new AtomicLong(0);
        private final ConcurrentHashMap<Long, CompletableFuture<JsonNode>> pending = new ConcurrentHashMap<>();
        private volatile Socket socket;
        private volatile BufferedWriter writer;
        private volatile boolean connected = false;
        private volatile String lastConnectError;

        private BridgeConnection(String name, String host, int port) {
            this.name = name;
            this.host = host;
            this.port = port;
        }

        private boolean isConnected() {
            Socket current = socket;
            return connected && current != null && current.isConnected() && !current.isClosed();
        }

        private void maintainConnection() {
            if (!running || !properties.isEnabled() || isConnected()) {
                return;
            }
            try {
                ensureConnected();
            } catch (IOException e) {
                String message = e.getMessage();
                if (message == null || !message.equals(lastConnectError)) {
                    lastConnectError = message;
                    log.warn("电台桥接节点[{}]未连接 {}:{}（{}），将每 {} ms 自动重试",
                            name, host, port, message, properties.getReconnectIntervalMs());
                }
            }
        }

        private void ensureConnected() throws IOException {
            if (!properties.isEnabled()) {
                throw new IOException("电台桥接未启用（radio.bridge.enabled=false）");
            }
            if (isConnected()) {
                return;
            }
            synchronized (this) {
                if (isConnected()) {
                    return;
                }
                connectInternal();
            }
        }

        private void connectInternal() throws IOException {
            Socket newSocket = new Socket();
            try {
                newSocket.connect(new InetSocketAddress(host, port),
                        Math.max(100, properties.getConnectTimeoutMs()));
                newSocket.setTcpNoDelay(true);
                newSocket.setKeepAlive(true);

                BufferedReader reader = new BufferedReader(
                        new InputStreamReader(newSocket.getInputStream(), StandardCharsets.UTF_8));
                BufferedWriter newWriter = new BufferedWriter(
                        new OutputStreamWriter(newSocket.getOutputStream(), StandardCharsets.UTF_8));

                synchronized (writeLock) {
                    this.socket = newSocket;
                    this.writer = newWriter;
                }
                connected = true;
                lastConnectError = null;

                Thread readerThread = new Thread(() -> readLoop(newSocket, reader), "radio-bridge-reader-" + name);
                readerThread.setDaemon(true);
                readerThread.start();
                log.info("已连接电台桥接节点[{}] {}:{}", name, host, port);
            } catch (IOException e) {
                try {
                    newSocket.close();
                } catch (IOException ignored) {
                    // ignore
                }
                throw e;
            }
        }

        private void readLoop(Socket source, BufferedReader reader) {
            try {
                String line;
                while (running && (line = reader.readLine()) != null) {
                    if (!line.trim().isEmpty()) {
                        handleLine(line);
                    }
                }
            } catch (IOException e) {
                if (running && socket == source) {
                    log.warn("电台桥接节点[{}]连接中断: {}", name, e.getMessage());
                }
            } finally {
                if (socket == source) {
                    closeQuietly("电台桥接节点[" + name + "]连接已断开");
                }
            }
        }

        private synchronized void closeQuietly(String reason) {
            Socket current = this.socket;
            connected = false;
            this.socket = null;
            synchronized (writeLock) {
                this.writer = null;
            }
            if (current != null) {
                try {
                    current.close();
                } catch (IOException ignored) {
                    // ignore
                }
            }
            if (!pending.isEmpty()) {
                IOException error = new IOException(reason);
                for (Map.Entry<Long, CompletableFuture<JsonNode>> entry : pending.entrySet()) {
                    CompletableFuture<JsonNode> future = pending.remove(entry.getKey());
                    if (future != null) {
                        future.completeExceptionally(error);
                    }
                }
            }
        }

        private void handleLine(String line) {
            JsonNode node;
            try {
                node = objectMapper.readTree(line);
            } catch (Exception e) {
                log.warn("电台桥接节点[{}]返回了无法解析的报文: {}", name, line);
                return;
            }
            String type = node.path("type").asText("");
            long id = node.path("id").asLong(0);
            if (id > 0) {
                CompletableFuture<JsonNode> future = pending.remove(id);
                if (future != null) {
                    if ("error".equals(type)) {
                        future.completeExceptionally(new IOException(
                                node.path("message").asText("电台桥接返回错误")));
                    } else {
                        future.complete(node);
                    }
                    return;
                }
            }
            if (handleAsyncEvent(type, node)) {
                return;
            }
            if ("error".equals(type)) {
                log.debug("电台桥接节点[{}]异步错误: {}", name, node.path("message").asText(""));
            } else {
                log.debug("电台桥接节点[{}]异步消息: {}", name, line);
            }
        }

        private JsonNode request(Map<String, Object> body) throws IOException {
            long timeoutMs = Math.max(200, properties.getRequestTimeoutMs());
            try {
                return requestAsync(body).get(timeoutMs + 1000L, TimeUnit.MILLISECONDS);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IOException("电台桥接请求被中断", e);
            } catch (TimeoutException e) {
                throw new IOException("电台桥接响应超时（" + timeoutMs + "ms）");
            } catch (ExecutionException e) {
                Throwable cause = e.getCause();
                if (cause instanceof IOException) {
                    throw (IOException) cause;
                }
                throw new IOException(cause != null && cause.getMessage() != null
                        ? cause.getMessage() : "电台桥接调用失败", cause);
            }
        }

        private CompletableFuture<JsonNode> requestAsync(Map<String, Object> body) {
            CompletableFuture<JsonNode> future = new CompletableFuture<>();
            if (!properties.isEnabled()) {
                future.completeExceptionally(new IOException("电台桥接未启用（radio.bridge.enabled=false）"));
                return future;
            }
            long timeoutMs = Math.max(200, properties.getRequestTimeoutMs());
            long id = requestId.incrementAndGet();
            Map<String, Object> envelope = new LinkedHashMap<>(body);
            envelope.put("id", id);
            pending.put(id, future);
            try {
                if (!"group".equals(body.get("relay"))) ensureConnected();
                writeLine(envelope);
            } catch (IOException e) {
                pending.remove(id);
                future.completeExceptionally(e);
                return future;
            }
            ScheduledFuture<?> timeoutTask = scheduler.schedule(() -> {
                if (pending.remove(id, future)) {
                    future.completeExceptionally(new IOException("电台桥接响应超时（" + timeoutMs + "ms）"));
                }
            }, timeoutMs, TimeUnit.MILLISECONDS);
            future.whenComplete((result, error) -> timeoutTask.cancel(false));
            return future;
        }

        private void writeLine(Map<String, Object> payload) throws IOException {
            String json;
            try {
                json = objectMapper.writeValueAsString(payload);
            } catch (Exception e) {
                throw new IOException("电台桥接报文序列化失败", e);
            }
            synchronized (writeLock) {
                BufferedWriter current = this.writer;
                if (!connected || current == null) {
                    throw new IOException("电台桥接服务未连接");
                }
                current.write(json);
                current.write('\n');
                current.flush();
            }
        }
    }
}
