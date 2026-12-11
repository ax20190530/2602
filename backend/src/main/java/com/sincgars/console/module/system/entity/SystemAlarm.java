package com.sincgars.console.module.system.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

import java.time.LocalDateTime;

/**
 * 系统告警记录：顶部铃铛与“系统状态与告警”弹窗的数据来源。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("system_alarm")
@Schema(description = "系统告警记录")
public class SystemAlarm extends BaseEntity {

    @Schema(description = "错误码", example = "ERR_CONN")
    private String code;

    /** error / warn / info */
    @Schema(description = "告警级别：error / warn / info", example = "error")
    private String level;

    @Schema(description = "所属模块", example = "网络通信")
    private String module;

    @Schema(description = "告警描述", example = "目标电台连接超时，请检查物理链路。")
    private String message;

    @Schema(description = "发生时间", example = "2026-01-01 10:45:12")
    private LocalDateTime occurredAt;
}
