package com.sincgars.console.module.radio.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import javax.validation.constraints.NotBlank;
import javax.validation.constraints.Size;

/**
 * 前台话音文件上传请求：文件内容以 Base64 形式经桥接下发给 C++ 程序。
 */
@Data
@Schema(description = "前台话音文件上传请求")
public class RadioVoiceFileRequest {

    @NotBlank(message = "fileName 不能为空")
    @Size(max = 255, message = "fileName 长度不能超过 255")
    @Schema(description = "话音文件名（含扩展名，如 xxx.wav）", example = "261119_testvoice_bak_ALaw.wav")
    private String fileName;

    @NotBlank(message = "payload 不能为空")
    @Size(max = 33554432, message = "payload 长度不能超过 33554432")
    @Schema(description = "话音文件内容（Base64，原始文件字节）", example = "UklGRg==")
    private String payload;
}
