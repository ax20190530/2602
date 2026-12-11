package com.sincgars.console.module.stats.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import java.time.LocalDateTime;
import java.util.ArrayList;
import java.util.List;

/**
 * 统计信息总览：供「统计信息」面板与流量表格使用。
 */
@Data
@Schema(description = "统计信息总览")
public class StatsOverview {

    /** half_hour / hour / day */
    @Schema(description = "统计周期：half_hour / hour / day", example = "hour")
    private String period;

    /** 人类可读周期，如「近 30 分钟」 */
    @Schema(description = "统计周期中文描述", example = "近 1 小时")
    private String windowLabel;

    @Schema(description = "统计窗口开始时间", example = "2026-01-01 08:00:00")
    private LocalDateTime windowStart;

    @Schema(description = "统计窗口结束时间", example = "2026-01-01 09:00:00")
    private LocalDateTime windowEnd;

    @Schema(description = "电台总数", example = "12")
    private int radioTotal;

    @Schema(description = "在线电台数", example = "9")
    private int radioOnline;

    @Schema(description = "离线电台数", example = "3")
    private int radioOffline;

    /** 全部消息条数 */
    @Schema(description = "全部报文条数", example = "1280")
    private long messageTotal;

    /** 今日消息条数 */
    @Schema(description = "今日报文条数", example = "56")
    private long messageToday;

    /** 当前统计周期内消息条数 */
    @Schema(description = "当前统计周期内报文条数", example = "18")
    private long messageInWindow;

    @Schema(description = "发送条数", example = "10")
    private long sendCount;

    @Schema(description = "接收条数", example = "8")
    private long receiveCount;

    /** 周期内话音通话次数 */
    @Schema(description = "周期内话音通话次数", example = "4")
    private long voiceCount;

    /** 平均通话时长 mm:ss */
    @Schema(description = "平均通话时长，格式 mm:ss", example = "00:42")
    private String avgVoiceDuration;

    /** 按消息类型分布 */
    @Schema(description = "按消息类型统计的分布列表")
    private List<TypeStat> types = new ArrayList<>();

    /** 流量表格行：业务总量 / 短信 / 上网 / 话音 / 位置报文 × 收/发 */
    @Schema(description = "流量表格行：业务总量 / 短信 / 上网 / 话音 / 位置报文 × 收/发")
    private List<TrafficRow> traffic = new ArrayList<>();

    /** 近 24 小时收发趋势 */
    @Schema(description = "近 24 小时收发趋势")
    private List<TrendPoint> trend = new ArrayList<>();

    @Data
    @Schema(description = "按消息类型统计")
    public static class TypeStat {

        @Schema(description = "消息类型标识", example = "text")
        private String type;

        @Schema(description = "消息类型中文名称", example = "文本报文")
        private String label;

        @Schema(description = "总条数", example = "120")
        private long count;

        @Schema(description = "发送条数", example = "70")
        private long sendCount;

        @Schema(description = "接收条数", example = "50")
        private long receiveCount;

        @Schema(description = "流量大小", example = "36 KB")
        private String size;
    }

    @Data
    @Schema(description = "流量统计行")
    public static class TrafficRow {

        @Schema(description = "业务名称，如 业务总量 / 短信 / 上网 / 话音 / 位置报文", example = "话音")
        private String name;

        @Schema(description = "方向：send 发送 / receive 接收", example = "send")
        private String direction;

        @Schema(description = "流量大小", example = "1.2 MB")
        private String size;

        @Schema(description = "流量字节数", example = "1258291")
        private long bytes;

        @Schema(description = "耗时或时间描述", example = "00:03:12")
        private String time;
    }

    @Data
    @Schema(description = "收发趋势数据点")
    public static class TrendPoint {

        @Schema(description = "时间标签", example = "08:00")
        private String label;

        @Schema(description = "发送条数", example = "12")
        private long send;

        @Schema(description = "接收条数", example = "9")
        private long receive;

        @Schema(description = "合计条数", example = "21")
        private long total;
    }
}
