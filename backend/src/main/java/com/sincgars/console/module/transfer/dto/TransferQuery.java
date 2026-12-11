package com.sincgars.console.module.transfer.dto;

import com.sincgars.console.common.api.PageQuery;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 文件传输分页查询条件。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@Schema(description = "文件传输分页查询条件")
public class TransferQuery extends PageQuery {

    @Schema(description = "传输状态：pending 等待 / running 传输中 / done 已完成 / failed 失败", example = "done")
    private String state;

    @Schema(description = "传输方向：send 发送 / receive 接收", example = "send")
    private String direction;

    @Schema(description = "传输模式：voice 话音 / data 数据", example = "data")
    private String mode;
}
