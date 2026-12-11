package com.sincgars.console.module.transfer.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

import java.time.LocalDateTime;

/**
 * 文件传输记录。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("file_transfer")
@Schema(description = "文件传输记录")
public class FileTransfer extends BaseEntity {

    /** 业务传输编号 */
    @Schema(description = "业务传输编号", example = "FT202601010800001")
    private String transferNo;

    /** send / receive */
    @Schema(description = "传输方向：send 发送 / receive 接收", example = "send")
    private String direction;

    /** voice / data */
    @Schema(description = "传输模式：voice 话音 / data 数据", example = "data")
    private String mode;

    @Schema(description = "节点编号", example = "1")
    private Integer nodeId;

    @Schema(description = "文件名", example = "order.txt")
    private String fileName;

    @Schema(description = "文件存储路径", example = "/data/transfer/order.txt")
    private String filePath;

    @Schema(description = "文件总字节数", example = "102400")
    private Long totalBytes;

    @Schema(description = "分片总数", example = "10")
    private Integer chunks;

    @Schema(description = "已发送分片数", example = "10")
    private Integer sentChunks;

    /** pending / running / done / failed */
    @Schema(description = "传输状态：pending 等待 / running 传输中 / done 已完成 / failed 失败", example = "done")
    private String state;

    @Schema(description = "失败原因", example = "链路中断")
    private String errorMsg;

    @Schema(description = "完成时间", example = "2026-01-01 08:05:00")
    private LocalDateTime finishedAt;
}
