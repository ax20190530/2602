package com.sincgars.console.module.radio.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

/**
 * 电台业务数据下发回执。
 */
@Data
@Schema(description = "电台业务数据下发回执")
public class RadioDataResult {

    @Schema(description = "是否已下发到电台桥接", example = "true")
    private boolean forwarded;

    @Schema(description = "实际下发字节数", example = "18")
    private int bytes;

    @Schema(description = "桥接端生成的 FPGA 发送帧数", example = "1")
    private int frames;
}
