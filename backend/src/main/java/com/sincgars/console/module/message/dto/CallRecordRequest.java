package com.sincgars.console.module.message.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 话音通话记录：对讲结束后落库，不保存音频内容。
 */
@Data
@Schema(description = "话音通话记录请求：对讲结束后落库，不保存音频内容")
public class CallRecordRequest {

    @Schema(description = "电台编号", example = "02")
    @Size(max = 16, message = "电台编号长度不能超过 16")
    private String radioCode;

    @Schema(description = "电台名称", example = "电台2")
    @Size(max = 64, message = "电台名称长度不能超过 64")
    private String radioName;

    @Schema(description = "通话时长，格式 mm:ss 或 hh:mm:ss", example = "00:08", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "通话时长不能为空")
    @Pattern(regexp = "\\d{1,3}:\\d{2}(:\\d{2})?", message = "通话时长格式不正确")
    private String duration;

    @Schema(description = "音频文件大小", example = "128 KB")
    @Size(max = 16, message = "文件大小格式不正确")
    private String fileSize;

    @Schema(description = "音频 MIME 类型", example = "audio/wav")
    @Size(max = 64, message = "MIME 类型长度不能超过 64")
    private String mimeType;

    @Schema(description = "语音采样率", example = "16 kHz")
    @Size(max = 16, message = "采样率格式不正确")
    private String sampleRate;

    @Schema(description = "通话说明", example = "呼叫电台2，通话 8 秒")
    @Size(max = 500, message = "通话说明长度不能超过 500")
    private String content;
}
