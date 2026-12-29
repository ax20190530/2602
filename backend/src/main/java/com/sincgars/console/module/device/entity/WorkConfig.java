package com.sincgars.console.module.device.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 电台工作配置（单行配置，固定 id = 1）。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("work_config")
@Schema(description = "电台工作配置（单行配置，固定 id = 1）")
public class WorkConfig extends BaseEntity {

    @Schema(description = "波形", example = "SINCGARS")
    private String waveform;

    /** 显控网络 ID 是本站编号，保留前导零。 */
    private String networkId;

    /** voice / data */
    @Schema(description = "报文模式：voice 话音 / data 数据", example = "voice")
    private String messageMode;

    @Schema(description = "传输速率（bps）", example = "16000")
    private Integer rateBps;

    @Schema(description = "电台版本", example = "V1.2.3")
    private String radioVersion;

    @Schema(description = "FSK 频偏（kHz）", example = "25")
    private Integer fskDeviationKhz;

    @Schema(description = "入网模式", example = "auto")
    private String joinMode;

    /** 信道 1-6 */
    @Schema(description = "信道号，范围 1-6", example = "1")
    private Integer channel;
}
