package com.sincgars.console.module.demo.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 后台触发一次模拟来电。
 */
@Data
@Schema(description = "后台触发模拟来电请求")
public class IncomingCallRequest {

    /** 呼叫方电台编号，留空时随机选择一台在线电台 */
    @Schema(description = "呼叫方电台编号，留空时随机选择一台在线电台", example = "02")
    @Size(max = 16, message = "电台编号长度不能超过 16")
    private String radioCode;

    /** 呼叫方显示名称，留空时使用电台名称 */
    @Schema(description = "呼叫方显示名称，留空时使用电台名称", example = "电台2")
    @Size(max = 64, message = "电台名称长度不能超过 64")
    private String radioName;

    /** 通话时长（秒），默认 8 秒 */
    @Schema(description = "通话时长（秒），默认 8 秒", example = "8")
    @Min(value = 1, message = "通话时长不能小于 1 秒")
    @Max(value = 120, message = "通话时长不能超过 120 秒")
    private Integer durationSeconds;
}
