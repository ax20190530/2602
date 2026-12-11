package com.sincgars.console.module.demo.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 后台触发一条模拟告警，用于演示顶部铃铛与“系统状态与告警”弹窗的实时推送。
 */
@Data
@Schema(description = "后台触发模拟告警请求")
public class AlarmRequest {

    @Schema(description = "错误码，默认 ERR_DEMO", example = "ERR_CONN")
    @Size(max = 32, message = "错误码长度不能超过 32")
    private String code;

    @Schema(description = "告警级别：error / warn / info，默认 error", example = "error")
    @Size(max = 16, message = "告警级别长度不能超过 16")
    private String level;

    @Schema(description = "所属模块，默认 系统核心", example = "网络通信")
    @Size(max = 32, message = "模块名称长度不能超过 32")
    private String module;

    @Schema(description = "告警描述", example = "目标电台连接超时，请检查物理链路。")
    @Size(max = 255, message = "告警描述长度不能超过 255")
    private String message;
}
