package com.sincgars.console.module.system.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

/**
 * 系统状态快照：顶部状态栏与“系统状态与告警”弹窗展示的实时指标。
 */
@Data
@Schema(description = "系统状态快照")
public class SystemStatus {

    @Schema(description = "环境温度（℃）", example = "36.2")
    private Double temperature;

    @Schema(description = "接收误帧率（%）", example = "0.02")
    private Double frameErrorRate;

    @Schema(description = "本机电台 IP", example = "192.168.1.36")
    private String radioIp;

    @Schema(description = "工作状态：待机 / 离线", example = "待机")
    private String workStatus;

    @Schema(description = "本机 GPS 经度", example = "121.666")
    private Double gpsLongitude;

    @Schema(description = "本机 GPS 纬度", example = "39.33")
    private Double gpsLatitude;

    @Schema(description = "GPS 度分格式文本", example = "N39°19' E121°39'")
    private String gpsText;

    @Schema(description = "快照生成时间", example = "2026-01-01 10:45:12")
    private String updatedAt;
}
