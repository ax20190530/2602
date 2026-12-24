package com.sincgars.console.module.stats.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.service.VoiceArchive;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.mapper.RadioStationMapper;
import com.sincgars.console.module.stats.dto.StatsOverview;
import com.sincgars.console.module.stats.service.StatsService;
import org.springframework.stereotype.Service;
import org.springframework.util.StringUtils;

import java.nio.charset.StandardCharsets;
import java.time.Duration;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.time.temporal.ChronoUnit;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * 统计信息服务实现：全部指标由数据库聚合，不使用前端硬编码。
 */
@Service
public class StatsServiceImpl implements StatsService {

    private static final DateTimeFormatter TIME_FORMATTER = DateTimeFormatter.ofPattern("HH:mm:ss");
    private static final DateTimeFormatter HOUR_FORMATTER = DateTimeFormatter.ofPattern("HH:00");

    /** 话音编码：16 kHz / 16 bit / 单声道 ≈ 32 KB/s */
    private static final long AUDIO_BYTES_PER_SECOND = 32000L;

    private static final Pattern FILE_SIZE_PATTERN =
            Pattern.compile("([\\d.]+)\\s*(B|KB|MB|GB)", Pattern.CASE_INSENSITIVE);

    private static final int CAT_TOTAL = 0;
    private static final int CAT_TEXT = 1;
    private static final int CAT_INTERNET = 2;
    private static final int CAT_VOICE = 3;
    private static final int CAT_LOCATION = 4;
    private static final int CATEGORY_COUNT = 5;

    private static final String[] CATEGORY_NAMES = {
            "业务总量流量", "短信业务流量", "上网业务流量", "话音业务流量", "位置报文流量"
    };

    /** 消息类型 → 展示名，同时决定类型分布的输出顺序 */
    private static final Map<String, String> TYPE_LABELS = new LinkedHashMap<>();

    static {
        TYPE_LABELS.put("text", "报文");
        TYPE_LABELS.put("audio", "话音");
        TYPE_LABELS.put("image", "图片");
        TYPE_LABELS.put("video", "视频");
        TYPE_LABELS.put("location", "位置");
    }

    private final CommMessageMapper messageMapper;
    private final RadioStationMapper radioStationMapper;

    public StatsServiceImpl(CommMessageMapper messageMapper, RadioStationMapper radioStationMapper) {
        this.messageMapper = messageMapper;
        this.radioStationMapper = radioStationMapper;
    }

    @Override
    public StatsOverview overview(String period) {
        WindowSpec window = resolveWindow(period);
        LocalDateTime now = LocalDateTime.now();
        LocalDateTime start = now.minus(window.duration());

        StatsOverview overview = new StatsOverview();
        overview.setPeriod(window.code());
        overview.setWindowLabel(window.label());
        overview.setWindowStart(start);
        overview.setWindowEnd(now);

        long radioTotal = count(radioStationMapper.selectCount(null));
        long radioOnline = count(radioStationMapper.selectCount(
                Wrappers.<RadioStation>lambdaQuery().eq(RadioStation::getStatus, "online")));
        overview.setRadioTotal((int) radioTotal);
        overview.setRadioOnline((int) radioOnline);
        overview.setRadioOffline((int) (radioTotal - radioOnline));

        overview.setMessageTotal(count(messageMapper.selectCount(VoiceArchive.visible())));
        overview.setMessageToday(count(messageMapper.selectCount(
                VoiceArchive.visible()
                        .ge(CommMessage::getSentAt, LocalDate.now().atStartOfDay()))));

        List<CommMessage> windowMessages = messageMapper.selectList(
                VoiceArchive.visible()
                        .ge(CommMessage::getSentAt, start)
                        .le(CommMessage::getSentAt, now)
                        .orderByAsc(CommMessage::getSentAt));
        overview.setMessageInWindow(windowMessages.size());

        long[][] bytes = new long[CATEGORY_COUNT][2];
        LocalDateTime[][] lastTime = new LocalDateTime[CATEGORY_COUNT][2];
        Map<String, long[]> typeCounts = new LinkedHashMap<>();
        TYPE_LABELS.keySet().forEach(type -> typeCounts.put(type, new long[2]));

        long sendCount = 0;
        long receiveCount = 0;
        long voiceCount = 0;
        long voiceSeconds = 0;

        for (CommMessage message : windowMessages) {
            boolean isSend = "send".equalsIgnoreCase(message.getDirection());
            int direction = isSend ? 1 : 0;
            if (isSend) {
                sendCount++;
            } else {
                receiveCount++;
            }

            long size = estimateBytes(message);
            int category = categoryOf(message.getMsgType());
            accumulate(bytes, lastTime, CAT_TOTAL, direction, size, message.getSentAt());
            if (category != CAT_TOTAL) {
                accumulate(bytes, lastTime, category, direction, size, message.getSentAt());
            }

            long[] typeCounter = typeCounts.get(message.getMsgType());
            if (typeCounter != null) {
                typeCounter[direction]++;
            }
            if ("audio".equals(message.getMsgType())) {
                voiceCount++;
                voiceSeconds += parseDurationSeconds(message.getDuration());
            }
        }

        overview.setSendCount(sendCount);
        overview.setReceiveCount(receiveCount);
        overview.setVoiceCount(voiceCount);
        overview.setAvgVoiceDuration(formatDuration(voiceCount == 0 ? 0 : voiceSeconds / voiceCount));

        typeCounts.forEach((type, counter) -> {
            StatsOverview.TypeStat stat = new StatsOverview.TypeStat();
            stat.setType(type);
            stat.setLabel(TYPE_LABELS.get(type));
            stat.setReceiveCount(counter[0]);
            stat.setSendCount(counter[1]);
            stat.setCount(counter[0] + counter[1]);
            int category = categoryOf(type);
            long categoryBytes = category == CAT_TOTAL ? 0 : bytes[category][0] + bytes[category][1];
            stat.setSize(formatBytes(categoryBytes));
            overview.getTypes().add(stat);
        });

        for (int category = 0; category < CATEGORY_COUNT; category++) {
            overview.getTraffic().add(trafficRow(CATEGORY_NAMES[category], "接收 (收)",
                    bytes[category][0], lastTime[category][0]));
            overview.getTraffic().add(trafficRow(CATEGORY_NAMES[category], "发送 (发)",
                    bytes[category][1], lastTime[category][1]));
        }

        overview.setTrend(buildTrend(now));
        return overview;
    }

    private List<StatsOverview.TrendPoint> buildTrend(LocalDateTime now) {
        LocalDateTime start = now.minusHours(23).truncatedTo(ChronoUnit.HOURS);
        List<CommMessage> messages = messageMapper.selectList(
                VoiceArchive.visible()
                        .ge(CommMessage::getSentAt, start)
                        .orderByAsc(CommMessage::getSentAt));

        long[][] buckets = new long[24][2];
        for (CommMessage message : messages) {
            LocalDateTime sentAt = message.getSentAt();
            if (sentAt == null) {
                continue;
            }
            int index = (int) Duration.between(start, sentAt).toHours();
            index = Math.max(0, Math.min(23, index));
            int direction = "send".equalsIgnoreCase(message.getDirection()) ? 1 : 0;
            buckets[index][direction]++;
        }

        List<StatsOverview.TrendPoint> trend = new java.util.ArrayList<>(24);
        for (int i = 0; i < 24; i++) {
            StatsOverview.TrendPoint point = new StatsOverview.TrendPoint();
            point.setLabel(start.plusHours(i).format(HOUR_FORMATTER));
            point.setReceive(buckets[i][0]);
            point.setSend(buckets[i][1]);
            point.setTotal(buckets[i][0] + buckets[i][1]);
            trend.add(point);
        }
        return trend;
    }

    private void accumulate(long[][] bytes, LocalDateTime[][] lastTime, int category, int direction,
                            long size, LocalDateTime sentAt) {
        bytes[category][direction] += size;
        if (sentAt != null && (lastTime[category][direction] == null
                || sentAt.isAfter(lastTime[category][direction]))) {
            lastTime[category][direction] = sentAt;
        }
    }

    private StatsOverview.TrafficRow trafficRow(String name, String direction, long bytes, LocalDateTime time) {
        StatsOverview.TrafficRow row = new StatsOverview.TrafficRow();
        row.setName(name);
        row.setDirection(direction);
        row.setBytes(bytes);
        row.setSize(formatBytes(bytes));
        row.setTime(time == null ? "—" : time.format(TIME_FORMATTER));
        return row;
    }

    private WindowSpec resolveWindow(String period) {
        if ("half_hour".equalsIgnoreCase(period)) {
            return new WindowSpec("half_hour", "近 30 分钟", Duration.ofMinutes(30));
        }
        if ("day".equalsIgnoreCase(period)) {
            return new WindowSpec("day", "近 24 小时", Duration.ofHours(24));
        }
        return new WindowSpec("hour", "近 1 小时", Duration.ofHours(1));
    }

    private int categoryOf(String msgType) {
        if (msgType == null) {
            return CAT_TOTAL;
        }
        switch (msgType) {
            case "text":
                return CAT_TEXT;
            case "image":
            case "video":
                return CAT_INTERNET;
            case "audio":
                return CAT_VOICE;
            case "location":
                return CAT_LOCATION;
            default:
                return CAT_TOTAL;
        }
    }

    private long estimateBytes(CommMessage message) {
        String type = message.getMsgType();
        if (type == null) {
            return 0;
        }
        switch (type) {
            case "audio":
                return Math.max(1, parseDurationSeconds(message.getDuration())) * AUDIO_BYTES_PER_SECOND;
            case "image":
            case "video":
                return parseFileSize(message.getFileSize(), "image".equals(type) ? 96 * 1024 : 2 * 1024 * 1024);
            case "location":
                return 96;
            case "text":
                return message.getContent() == null ? 0
                        : message.getContent().getBytes(StandardCharsets.UTF_8).length;
            default:
                return message.getContent() == null ? 0
                        : message.getContent().getBytes(StandardCharsets.UTF_8).length;
        }
    }

    private long parseDurationSeconds(String duration) {
        if (!StringUtils.hasText(duration)) {
            return 0;
        }
        try {
            long seconds = 0;
            for (String part : duration.trim().split(":")) {
                seconds = seconds * 60 + Long.parseLong(part.trim());
            }
            return Math.max(0, seconds);
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    private long parseFileSize(String text, long fallback) {
        if (!StringUtils.hasText(text)) {
            return fallback;
        }
        Matcher matcher = FILE_SIZE_PATTERN.matcher(text);
        if (!matcher.find()) {
            return fallback;
        }
        double value;
        try {
            value = Double.parseDouble(matcher.group(1));
        } catch (NumberFormatException e) {
            return fallback;
        }
        double multiplier;
        switch (matcher.group(2).toUpperCase(Locale.ROOT)) {
            case "GB":
                multiplier = 1024D * 1024 * 1024;
                break;
            case "MB":
                multiplier = 1024D * 1024;
                break;
            case "KB":
                multiplier = 1024D;
                break;
            default:
                multiplier = 1D;
                break;
        }
        return Math.max(0, Math.round(value * multiplier));
    }

    private String formatBytes(long bytes) {
        if (bytes <= 0) {
            return "0 B";
        }
        if (bytes < 1024) {
            return bytes + " B";
        }
        if (bytes < 1024L * 1024) {
            return String.format(Locale.ROOT, "%.1f KB", bytes / 1024.0);
        }
        if (bytes < 1024L * 1024 * 1024) {
            return String.format(Locale.ROOT, "%.1f MB", bytes / (1024.0 * 1024));
        }
        return String.format(Locale.ROOT, "%.2f GB", bytes / (1024.0 * 1024 * 1024));
    }

    private String formatDuration(long seconds) {
        return String.format(Locale.ROOT, "%02d:%02d", seconds / 60, seconds % 60);
    }

    private long count(Long value) {
        return value == null ? 0 : value;
    }

    private static final class WindowSpec {
        private final String code;
        private final String label;
        private final Duration duration;

        private WindowSpec(String code, String label, Duration duration) {
            this.code = code;
            this.label = label;
            this.duration = duration;
        }

        private String code() {
            return code;
        }

        private String label() {
            return label;
        }

        private Duration duration() {
            return duration;
        }
    }
}
