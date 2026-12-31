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
import com.sincgars.console.module.device.RadioConfigCodes;
import com.sincgars.console.module.device.entity.WorkConfig;
import com.sincgars.console.common.exception.BusinessException;
import java.util.function.Consumer;
import java.util.function.Supplier;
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

/** 只有 recv 的主动事件可以建立接收记录。 */
@Component
public class RadioBridgeClient {

    private static final Logger log = LoggerFactory.getLogger(RadioBridgeClient.class);

    private final RadioBridgeProperties properties;
    private final SocketSessionRegistry registry;
    private final ObjectMapper objectMapper = new ObjectMapper();
    private final ScheduledExecutorService scheduler = Executors.newSingleThreadScheduledExecutor(r -> {
        Thread thread = new Thread(r, "radio-bridge-scheduler");
        thread.setDaemon(true);
        return thread;
    });

    private volatile Consumer<JsonNode> voice = n -> {};
    private volatile Consumer<byte[]> packets = b -> {};
    public void onVoice(Consumer<JsonNode> fn) { voice = fn; }
    public void onPacket(Consumer<byte[]> fn) { packets = fn; }

    private volatile WorkConfig desired;
    private volatile String reason = "等待本站配置";
    private volatile String occupation = "";
    private final AtomicLong epoch = new AtomicLong();
    private boolean reapply;

    public synchronized void login(Supplier<WorkConfig> load) {
        if (!occupation.isEmpty()) reapply = true;
        else configure(load.get());
    }

    public synchronized WorkConfig update(Supplier<WorkConfig> save) {
        if (!occupation.isEmpty()) throw BusinessException.conflict("本站收发中，请结束或取消后再切换");
        configure(save.get());
        return desired;
    }

    // 每次配置或重连均作废旧回执。不阻塞读线程等待另一节点。
    private synchronized void configure(WorkConfig work) {
        desired = work;
        long revision = epoch.incrementAndGet();
        reason = "等待收发程序确认";
        if (connections.size() != 2 || connections.stream().noneMatch(c -> "send".equals(c.name))
                || connections.stream().noneMatch(c -> "recv".equals(c.name))) {
            reason = "本站需要独立的 send 和 recv 节点";
            return;
        }
        if (!connections.stream().allMatch(BridgeConnection::isConnected)) {
            reason = "本站收发程序未全部连接";
            return;
        }
        Map<String,Object> cmd = new LinkedHashMap<>();
        cmd.put("type", "configure");
        cmd.put("revision", revision);
        cmd.put("networkId", work.getNetworkId());
        cmd.put("mode", work.getMessageMode());
        cmd.put("waveform", work.getWaveform());
        cmd.put("rateBps", work.getRateBps());
        cmd.put("radioVersion", work.getRadioVersion());
        cmd.put("fskDeviationKhz", work.getFskDeviationKhz());
        cmd.put("joinMode", work.getJoinMode());
        cmd.put("channel", work.getChannel());
        // 设备编码仅随下发请求发送，保留原业务字段用于独立核对。
        Map<String,Object> command = new LinkedHashMap<>(cmd);
        try {
            command.putAll(RadioConfigCodes.encode(work));
        } catch (BusinessException invalid) {
            reason = invalid.getMessage();
            return;
        }
        for (BridgeConnection c : connections) {
            c.requestAsync(command).whenCompleteAsync((v, err) -> {
                synchronized (RadioBridgeClient.this) {
                    if (epoch.get() != revision) return;
                    if (err == null && matchesReadback(cmd, c.name, v)) {
                        c.confirmed = revision;
                        if (ready(work.getMessageMode())) reason = "";
                    } else {
                        reason = c.name + " 配置失败：" + (err == null ? "回执不匹配" : err.getMessage());
                        log.warn("{}", reason);
                    }
                }
            }, scheduler);
        }
    }

    private boolean matchesReadback(Map<String,Object> requested, String role, JsonNode reply) {
        if (!"configured".equals(reply.path("type").textValue()) || !reply.path("ok").booleanValue()
                || !role.equals(reply.path("role").textValue())) return false;
        for (Map.Entry<String,Object> field : requested.entrySet()) {
            if ("type".equals(field.getKey())) continue;
            Object expected = field.getValue();
            JsonNode actual = reply.path(field.getKey());
            if (expected instanceof Number) {
                if (!actual.isIntegralNumber() || !actual.canConvertToLong()
                        || actual.longValue() != ((Number) expected).longValue()) return false;
            } else if (expected == null || !expected.equals(actual.textValue())) return false;
        }
        return true;
    }

    private synchronized void invalidate(String message) {
        epoch.incrementAndGet();
        reason = message;
    }

    private synchronized void reconnected() {
        if (desired == null) return;
        if (occupation.isEmpty()) configure(desired);
        else reapply = true;
    }

    public synchronized boolean ready(String mode) {
        return desired != null && mode.equals(desired.getMessageMode()) && connections.size() == 2
                && connections.stream().allMatch(n -> n.confirmed == epoch.get() && n.isConnected());
    }

    public synchronized Map<String,Object> state() {
        Map<String,Object> out = new LinkedHashMap<>();
        out.put("revision", epoch.get());
        out.put("ready", ready("voice") || ready("data"));
        out.put("mode", desired == null ? "" : desired.getMessageMode());
        out.put("networkId", networkId());
        out.put("reason", reason);
        out.put("busy", occupation);
        out.put("nodes", getNodesStatus());
        return out;
    }

    public String networkId() { return desired == null ? "" : desired.getNetworkId(); }

    public synchronized void claim(String mode, String key) {
        if (!occupation.isEmpty()) throw BusinessException.conflict("本站正在收发，无法抢占");
        if (!ready(mode)) throw BusinessException.conflict(reason.isEmpty() ? "请先切换到对应模式" : reason);
        occupation = key;
    }

    public synchronized void release(String key) {
        if (!occupation.equals(key)) return;
        occupation = "";
        if (reapply) {
            reapply = false;
            configure(desired);
        }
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
            if ("send".equals(connection.name) || primary == null) {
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
            item.put("confirmed", connection.confirmed == epoch.get() && connection.isConnected());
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

    public JsonNode transmit(String key, byte[] packet) throws IOException {
        if (!occupation.equals(key) || !ready("data")) throw new IOException("数据模式尚未确认");
        Map<String,Object> body = new LinkedHashMap<>();
        body.put("type", "txData");
        body.put("payload", Base64.getEncoder().encodeToString(packet));
        JsonNode result = requirePrimary().request(body);
        if (!"txDataResult".equals(result.path("type").asText()) || !result.path("ok").asBoolean()
                || result.path("bytes").asInt() != packet.length || result.path("frames").asInt() <= 0)
            throw new IOException("本端发送回执不匹配");
        return result;
    }

    public JsonNode sendData(String text, String payload) throws IOException {
        String key = java.util.UUID.randomUUID().toString();
        claim("data", key);
        try {
            return transmit(key, payload == null ? text.getBytes(StandardCharsets.UTF_8) : Base64.getDecoder().decode(payload));
        } finally { release(key); }
    }

    public CompletableFuture<JsonNode> startVoice(String callId, int sampleRate) {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceStart");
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
        if (!occupation.equals(callId) || !ready("voice") || current == null || !current.isConnected()) {
            return false;
        }
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceFrame");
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

    public CompletableFuture<JsonNode> endVoice(String callId) {
        Map<String, Object> body = new LinkedHashMap<>();
        body.put("type", "voiceEnd");
        body.put("callId", callId);
        return requestPrimaryAsync(body);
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
        private volatile long confirmed = -1;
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
                scheduler.execute(RadioBridgeClient.this::reconnected);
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
                        if (socket == source) handleLine(line);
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
            invalidate(reason);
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
            if (node.has("id") && (!node.path("id").isIntegralNumber() || !node.path("id").canConvertToLong())) return;
            long id = node.path("id").asLong(0);
            if ("configurationLost".equals(type) && name.equals(node.path("role").textValue())) {
                invalidate(name + " 配置失效，请重新确认本站模式");
                return;
            }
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
            if (id != 0) return;
            try {
                if ("recv".equals(name) && "rxPacket".equals(type) && ready("data")) {
                    packets.accept(node.path("payload").binaryValue());
                } else if ("recv".equals(name) && type.startsWith("rxVoice") && ready("voice")) {
                    voice.accept(node);
                } else if ("send".equals(name) && "error".equals(type)) {
                    voice.accept(node);
                }
            } catch (Exception ex) {
                log.warn("桥接事件处理失败 [{}] {}", name, type, ex);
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
                if (!isConnected()) throw new IOException("桥接断开");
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
