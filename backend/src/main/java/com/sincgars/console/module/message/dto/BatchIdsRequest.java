package com.sincgars.console.module.message.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotEmpty;
import lombok.Data;

import java.util.List;

/**
 * 批量操作 ID 请求。
 */
@Data
@Schema(description = "批量操作 ID 请求")
public class BatchIdsRequest {

    @Schema(description = "待操作记录的主键 ID 列表", example = "[1, 2, 3]", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotEmpty(message = "请选择要操作的记录")
    private List<Long> ids;
}
