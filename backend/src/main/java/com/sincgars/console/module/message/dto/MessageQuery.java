package com.sincgars.console.module.message.dto;

import com.sincgars.console.common.api.PageQuery;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;
import org.springframework.format.annotation.DateTimeFormat;

import java.time.LocalDateTime;

/**
 * 通信消息分页查询条件。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@Schema(description = "通信记录分页查询条件")
public class MessageQuery extends PageQuery {

    @Schema(description = "消息类型：text 文本 / audio 语音 / image 图片 / video 视频 / location 位置 / system 系统", example = "text")
    private String msgType;

    @Schema(description = "电台编号", example = "01")
    private String radioCode;

    @Schema(description = "收发方向：send 发送 / receive 接收", example = "receive")
    private String direction;

    @Schema(description = "对方电台名称：接收匹配电台名称，发送匹配 @ 呼叫对象", example = "电台2")
    private String peerName;

    /** true 仅收藏 / false 仅未收藏 / null 全部 */
    @Schema(description = "收藏筛选：true 仅收藏 / false 仅未收藏 / 不传为全部")
    private Boolean favorite;

    /** true 仅已读 / false 仅未读 / null 全部 */
    @Schema(description = "已读筛选：true 仅已读 / false 仅未读 / 不传为全部")
    private Boolean readFlag;

    @Schema(description = "开始时间，格式 yyyy-MM-dd HH:mm:ss", example = "2026-01-01 00:00:00")
    @DateTimeFormat(pattern = "yyyy-MM-dd HH:mm:ss")
    private LocalDateTime startTime;

    @Schema(description = "结束时间，格式 yyyy-MM-dd HH:mm:ss", example = "2026-01-31 23:59:59")
    @DateTimeFormat(pattern = "yyyy-MM-dd HH:mm:ss")
    private LocalDateTime endTime;
}
