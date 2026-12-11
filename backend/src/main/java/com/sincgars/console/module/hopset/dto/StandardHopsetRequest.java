package com.sincgars.console.module.hopset.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 标准信道 01-06 导入加密跳频集文件：只登记元数据。
 */
@Data
@Schema(description = "标准信道 01-06 导入加密跳频集文件请求：只登记元数据")
public class StandardHopsetRequest {

    @Schema(description = "跳频集文件名", example = "hopset_ch01.dat", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "文件名不能为空")
    @Size(max = 255, message = "文件名长度不能超过 255")
    private String fileName;

    /** 文件内频点数量，未知时传 0 */
    @Schema(description = "文件内频点数量，未知时传 0", example = "232")
    private Integer freqCount;
}
