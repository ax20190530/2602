package com.sincgars.console.module.hopset.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotEmpty;
import jakarta.validation.constraints.Size;
import lombok.Data;

import java.util.List;

/**
 * 保存自定义跳频集（信道 07）。
 */
@Data
@Schema(description = "保存自定义跳频集请求（信道 07）")
public class CustomHopsetRequest {

    @Schema(description = "跳频集文件名", example = "custom_ch07.dat")
    @Size(max = 255, message = "文件名长度不能超过 255")
    private String fileName;

    @Schema(description = "频点列表（kHz）", example = "[45000, 45125, 45250]", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotEmpty(message = "频点列表不能为空")
    private List<Integer> freqs;
}
