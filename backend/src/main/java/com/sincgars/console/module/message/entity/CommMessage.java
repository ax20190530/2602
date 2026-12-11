package com.sincgars.console.module.message.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

import java.math.BigDecimal;
import java.time.LocalDateTime;

/**
 * 通信消息（文本 / 语音 / 图片 / 视频 / 位置 / 系统）。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("comm_message")
@Schema(description = "通信消息（文本 / 语音 / 图片 / 视频 / 位置 / 系统）")
public class CommMessage extends BaseEntity {

    /** 业务消息编号 */
    @Schema(description = "业务消息编号", example = "MSG202601010800001")
    private String msgNo;

    /** send / receive */
    @Schema(description = "收发方向：send 发送 / receive 接收", example = "receive")
    private String direction;

    /** self / radio / system */
    @Schema(description = "发送方类型：self 本机 / radio 电台 / system 系统", example = "radio")
    private String senderType;

    @Schema(description = "电台编号", example = "02")
    private String radioCode;

    @Schema(description = "电台名称", example = "电台2")
    private String radioName;

    /** text / audio / image / video / location / system */
    @Schema(description = "消息类型：text 文本 / audio 语音 / image 图片 / video 视频 / location 位置 / system 系统",
            example = "text")
    private String msgType;

    @Schema(description = "文本内容或消息描述", example = "收到，准备出发")
    private String content;

    /** 语音时长，如 00:12 */
    @Schema(description = "语音时长", example = "00:12")
    private String duration;

    /** 附件大小，如 96 KB */
    @Schema(description = "附件大小", example = "96 KB")
    private String fileSize;

    @Schema(description = "媒体文件地址", example = "/media/audio/20260101.mp3")
    private String mediaUrl;

    @Schema(description = "媒体 MIME 类型", example = "audio/mpeg")
    private String mimeType;

    /** 采样率，如 16 kHz */
    @Schema(description = "语音采样率", example = "16 kHz")
    private String sampleRate;

    /** 位置名称 */
    @Schema(description = "位置名称", example = "三号高地")
    private String area;

    @Schema(description = "经度", example = "116.397128")
    private BigDecimal longitude;

    @Schema(description = "纬度", example = "39.916527")
    private BigDecimal latitude;

    /** 定位精度，如 ±15 m */
    @Schema(description = "定位精度", example = "±15 m")
    private String accuracy;

    /** @提及列表，逗号分隔 */
    @Schema(description = "@提及列表，逗号分隔", example = "02,03")
    private String mentions;

    @Schema(description = "引用内容", example = "原消息内容")
    private String quoteContent;

    /** 1 已读 / 0 未读 */
    @Schema(description = "是否已读：1 已读 / 0 未读", example = "1")
    private Integer isRead;

    /** 1 已收藏 / 0 未收藏 */
    @Schema(description = "是否收藏：1 已收藏 / 0 未收藏", example = "0")
    private Integer isFavorite;

    @Schema(description = "发送时间", example = "2026-01-01 08:00:00")
    private LocalDateTime sentAt;
}
