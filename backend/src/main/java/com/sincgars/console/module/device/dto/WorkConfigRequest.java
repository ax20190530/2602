package com.sincgars.console.module.device.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import javax.validation.constraints.Max;
import javax.validation.constraints.Min;
import javax.validation.constraints.NotBlank;
import javax.validation.constraints.NotNull;
import javax.validation.constraints.Pattern;
import javax.validation.constraints.Size;
import lombok.Data;

/**
 * 工作配置更新请求。
 */
@Data
@Schema(description = "工作配置更新请求")
public class WorkConfigRequest {

    @Schema(description = "波形", example = "SDM-定频-密文", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "波形不能为空")
    @Size(max = 16, message = "波形长度不能超过 16")
    private String waveform;

    /** 显控网络 ID 是本站编号，保留前导零。 */
    @Pattern(regexp = "[0-9]{1,3}", message = "网络 ID 应为 0–999")
    private String networkId;

    @Schema(description = "报文模式：voice 话音 / data 数据", example = "voice", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "报文模式不能为空")
    @Pattern(regexp = "voice|data", message = "报文模式只能是 voice 或 data")
    private String messageMode;

    @Schema(description = "传输速率（bps）", example = "16000")
    @Min(value = 0, message = "速率不能为负数")
    @Max(value = 100000000, message = "速率超出合理范围")
    private Integer rateBps;

    @Schema(description = "电台版本", example = "domestic")
    @Size(max = 16, message = "电台版本长度不能超过 16")
    private String radioVersion;

    @Schema(description = "FSK 频偏（kHz），范围 0-100", example = "5")
    @Min(value = 0, message = "FSK 频偏不能为负数")
    @Max(value = 100, message = "FSK 频偏不能超过 100")
    private Integer fskDeviationKhz;

    @Schema(description = "入网模式", example = "late")
    @Size(max = 16, message = "入网模式长度不能超过 16")
    private String joinMode;

    @Schema(description = "信道号，范围 0-7", example = "1", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotNull(message = "信道不能为空")
    @Min(value = 0, message = "信道范围应为 0-7")
    @Max(value = 7, message = "信道范围应为 0-7")
    private Integer channel;
}
