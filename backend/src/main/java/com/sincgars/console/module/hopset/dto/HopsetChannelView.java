package com.sincgars.console.module.hopset.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import java.util.ArrayList;
import java.util.List;

/**
 * 信道跳频集视图（1-6 标准信道 / 7 自定义信道）。
 */
@Data
@Schema(description = "信道跳频集视图（1-6 标准信道 / 7 自定义信道）")
public class HopsetChannelView {

    @Schema(description = "信道号，1-7", example = "1")
    private Integer channelNo;

    /** standard / custom */
    @Schema(description = "跳频集类型：standard 标准 / custom 自定义", example = "standard")
    private String type;

    @Schema(description = "跳频集名称", example = "标准信道 01")
    private String name;

    @Schema(description = "跳频集文件名", example = "hopset_ch01.dat")
    private String fileName;

    @Schema(description = "频点数量", example = "232")
    private Integer freqCount;

    /** active / empty */
    @Schema(description = "状态：active 已配置 / empty 未配置", example = "active")
    private String status;

    /** 最近更新时间 yyyy-MM-dd */
    @Schema(description = "最近更新时间，格式 yyyy-MM-dd", example = "2026-01-01")
    private String updatedAt;

    /** 自定义信道 07 的频点明细（kHz），标准信道为空 */
    @Schema(description = "自定义信道 07 的频点明细（kHz），标准信道为空", example = "[45000, 45125, 45250]")
    private List<Integer> freqs = new ArrayList<>();
}
