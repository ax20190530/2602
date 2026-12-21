package com.sincgars.console.module.radio.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import javax.validation.constraints.Size;

/**
 * 电台业务数据下发请求：text/content 按 UTF-8 文本下发，payload 按 Base64 二进制下发。
 */
@Data
@Schema(description = "电台业务数据下发请求")
public class RadioDataRequest {

    @Schema(description = "文本内容，UTF-8 编码后经桥接下发电台", example = "收到，准备出发")
    @Size(max = 4096, message = "文本内容长度不能超过 4096")
    private String text;

    @Schema(description = "文本内容兼容字段，text 为空时生效", example = "收到，准备出发")
    @Size(max = 4096, message = "文本内容长度不能超过 4096")
    private String content;

    @Schema(description = "二进制负载（Base64），优先级高于 text；业务协议确定后按协议组包", example = "AAECAw==")
    @Size(max = 16384, message = "payload 长度不能超过 16384")
    private String payload;
}
