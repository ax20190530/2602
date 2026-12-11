package com.sincgars.console.common.ws;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledFuture;
import java.util.concurrent.ThreadLocalRandom;
import java.util.concurrent.TimeUnit;

/**
 * 实时频谱通道：由后端生成模拟频谱并按固定帧率推送。
 *
 * <p>报文格式与 src/components/spectrum/前后端接入与使用说明.md 一致：
 * {@code {"sequence":1,"timestampMs":...,"channelNo":0,"data":{"currentFFT":[[30000,-91],...]}}}。
 * 频率单位 kHz、幅度单位 dB，512 个频点在 30–88 MHz 内等间隔分布（约 113.5 kHz 步进），
 * 并在该频段内叠加 9 个窄带波峰；9 个波峰的位置与幅度逐帧（250ms）随机游走，
 * 使每一帧的波峰都落在不同位置。</p>
 *
 * <p>客户端通过同一连接发送 {@code {"channelNo":0|1}} 切换接收链路（0 卫星 / 1 终端）。</p>
 */
@Component
public class SpectrumSocketHandler extends TextWebSocketHandler {

    private static final Logger log = LoggerFactory.getLogger(SpectrumSocketHandler.class);

    /** 频点数量 */
    private static final int POINT_COUNT = 512;
    /** 起始频率 MHz */
    private static final double START_FREQ_MHZ = 30.0;
    /** 终止频率 MHz */
    private static final double END_FREQ_MHZ = 88.0;
    /** 频率步进 kHz */
    private static final double FREQ_STEP_KHZ = (END_FREQ_MHZ - START_FREQ_MHZ) * 1000 / (POINT_COUNT - 1);
    /** 9 个波峰的中心频率（MHz） */
    private static final double[] PEAK_FREQ_MHZ = {
            33.6, 38.4, 43.2, 48.5, 54.0, 60.2, 67.5, 75.0, 83.5
    };
    /** 帧间隔，与前端动画帧率对应 */
    private static final long FRAME_INTERVAL_MS = 250L;

    private final ObjectMapper objectMapper = new ObjectMapper();
    private final Map<String, SessionState> states = new ConcurrentHashMap<>();
    private final ScheduledExecutorService scheduler = Executors.newScheduledThreadPool(2, runnable -> {
        Thread thread = new Thread(runnable, "spectrum-pusher");
        thread.setDaemon(true);
        return thread;
    });

    @Override
    public void afterConnectionEstablished(WebSocketSession session) {
        SessionState state = new SessionState();
        state.task = scheduler.scheduleAtFixedRate(
                () -> pushFrame(session, state), 0, FRAME_INTERVAL_MS, TimeUnit.MILLISECONDS);
        states.put(session.getId(), state);
        log.debug("频谱连接建立：{}", session.getId());
    }

    @Override
    protected void handleTextMessage(WebSocketSession session, TextMessage message) {
        SessionState state = states.get(session.getId());
        if (state == null) {
            return;
        }
        try {
            JsonNode node = objectMapper.readTree(message.getPayload());
            JsonNode channel = node.get("channelNo");
            if (channel != null && channel.canConvertToInt()) {
                int value = channel.asInt();
                if (value == 0 || value == 1) {
                    state.channelNo = value;
                }
            }
        } catch (Exception e) {
            log.debug("频谱通道切换报文解析失败：{}", e.getMessage());
        }
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) {
        stop(session);
        log.debug("频谱连接关闭：{}", session.getId());
    }

    @Override
    public void handleTransportError(WebSocketSession session, Throwable exception) {
        stop(session);
        log.debug("频谱连接异常：{}", exception.getMessage());
    }

    private void stop(WebSocketSession session) {
        SessionState state = states.remove(session.getId());
        if (state != null && state.task != null) {
            state.task.cancel(false);
        }
    }

    private void pushFrame(WebSocketSession session, SessionState state) {
        if (!session.isOpen()) {
            stop(session);
            return;
        }
        try {
            long sequence = ++state.sequence;
            int channelNo = state.channelNo;
            // 卫星/终端链路使用同一组波峰，终端链路整体轻微偏移，便于区分
            double channelOffset = channelNo == 0 ? 0 : 0.35;
            ThreadLocalRandom random = ThreadLocalRandom.current();

            // 每帧为 9 个波峰生成一次增益抖动，避免逐点随机导致画面闪烁
            double[] peakGain = new double[PEAK_FREQ_MHZ.length];
            for (int p = 0; p < PEAK_FREQ_MHZ.length; p++) {
                peakGain[p] = (p % 4 == 0 ? 34 : 28)
                        + random.nextDouble() * 3
                        + 2.2 * Math.sin(sequence / 5.0 + p * 0.9);
            }

            // 波峰位置逐帧随机游走（带均值回归）：每帧都落在不同位置，但不会漂出各自频段
            double[] peakDrift = state.peakDrift;
            for (int p = 0; p < peakDrift.length; p++) {
                peakDrift[p] = peakDrift[p] * 0.90 + random.nextGaussian() * 0.9;
                peakDrift[p] = Math.max(-0.60, Math.min(0.60, peakDrift[p]));
            }

            StringBuilder json = new StringBuilder(12 * POINT_COUNT);
            json.append("{\"sequence\":").append(sequence)
                    .append(",\"timestampMs\":").append(System.currentTimeMillis())
                    .append(",\"channelNo\":").append(channelNo)
                    .append(",\"data\":{\"currentFFT\":[");
            for (int i = 0; i < POINT_COUNT; i++) {
                double freqMhz = START_FREQ_MHZ + i * FREQ_STEP_KHZ / 1000.0;
                // 平滑底噪（低频起伏，避免逐点随机把单个波峰拆成双峰）+ 9 个高斯波峰
                double amplitude = -93
                        + 2.0 * Math.sin(freqMhz * 1.9 + sequence / 11.0)
                        + 1.2 * Math.sin(freqMhz * 5.1 - sequence / 17.0);
                for (int p = 0; p < PEAK_FREQ_MHZ.length; p++) {
                    double center = PEAK_FREQ_MHZ[p] + channelOffset + peakDrift[p]
                            + 0.45 * Math.sin(sequence / 3.5 + p * 1.7);
                    double sigma = 0.22 + (p % 3) * 0.12;
                    double distance = freqMhz - center;
                    amplitude += peakGain[p] * Math.exp(-(distance * distance) / (2 * sigma * sigma));
                }
                if (i > 0) {
                    json.append(',');
                }
                json.append('[')
                        .append(Math.round(freqMhz * 1000))
                        .append(',')
                        .append(Math.round(amplitude * 10) / 10.0)
                        .append(']');
            }
            json.append("]}}");
            session.sendMessage(new TextMessage(json.toString()));
        } catch (Exception e) {
            stop(session);
            log.debug("频谱推送失败，连接已移除：{}", e.getMessage());
        }
    }

    /** 单个连接的推送状态 */
    private static final class SessionState {
        /** 0 卫星 / 1 终端 */
        private volatile int channelNo = 0;
        /** 帧号，仅推送线程递增 */
        private long sequence = 0;
        private volatile ScheduledFuture<?> task;
        /** 9 个波峰相对中心频率的当前漂移量（MHz），逐帧随机游走 */
        private final double[] peakDrift = new double[PEAK_FREQ_MHZ.length];
    }
}
