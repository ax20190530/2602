package com.sincgars.console.module.message.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.DecimalMax;
import jakarta.validation.constraints.DecimalMin;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;
import lombok.Data;

import java.math.BigDecimal;

/**
 * 发送消息请求。
 */
@Data
@Schema(description = "发送报文请求")
public class MessageSendRequest {

    @Schema(description = "消息类型：text 文本 / audio 语音 / image 图片 / video 视频 / location 位置 / system 系统",
            example = "text", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "消息类型不能为空")
    @Pattern(regexp = "text|audio|image|video|location|system", message = "消息类型不合法")
    private String msgType;

    @Schema(description = "文本内容或消息描述", example = "收到，准备出发")
    @Size(max = 20000, message = "文本内容长度不能超过 20000")
    private String content;

    @Schema(description = "语音时长，格式 mm:ss", example = "00:12")
    @Size(max = 16, message = "时长格式不正确")
    private String duration;

    @Schema(description = "附件大小", example = "96 KB")
    @Size(max = 16, message = "文件大小格式不正确")
    private String fileSize;

    @Schema(description = "媒体文件地址", example = "/media/audio/20260101.mp3")
    @Size(max = 512, message = "媒体地址长度不能超过 512")
    private String mediaUrl;

    @Schema(description = "媒体 MIME 类型", example = "audio/mpeg")
    @Size(max = 64, message = "MIME 类型长度不能超过 64")
    private String mimeType;

    @Schema(description = "语音采样率", example = "16 kHz")
    @Size(max = 16, message = "采样率格式不正确")
    private String sampleRate;

    @Schema(description = "位置名称", example = "三号高地")
    @Size(max = 128, message = "位置名称长度不能超过 128")
    private String area;

    @Schema(description = "经度，范围 -180 ~ 180", example = "116.397128")
    @DecimalMin(value = "-180.0", message = "经度范围应为 -180 ~ 180")
    @DecimalMax(value = "180.0", message = "经度范围应为 -180 ~ 180")
    private BigDecimal longitude;

    @Schema(description = "纬度，范围 -90 ~ 90", example = "39.916527")
    @DecimalMin(value = "-90.0", message = "纬度范围应为 -90 ~ 90")
    @DecimalMax(value = "90.0", message = "纬度范围应为 -90 ~ 90")
    private BigDecimal latitude;

    @Schema(description = "定位精度", example = "±15 m")
    @Size(max = 32, message = "定位精度格式不正确")
    private String accuracy;

    @Schema(description = "@提及列表，逗号分隔", example = "02,03")
    @Size(max = 255, message = "提及列表长度不能超过 255")
    private String mentions;

    @Schema(description = "引用内容", example = "原消息内容")
    @Size(max = 500, message = "引用内容长度不能超过 500")
    private String quoteContent;
}
