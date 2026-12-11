package com.sincgars.console.module.radio.dto;

import com.sincgars.console.common.api.PageQuery;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 电台分页查询条件。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@Schema(description = "电台分页查询条件")
public class RadioQuery extends PageQuery {

    @Schema(description = "在线状态：online 在线 / offline 离线", example = "online")
    private String status;

    @Schema(description = "网络编号", example = "NET-01")
    private String networkId;
}
