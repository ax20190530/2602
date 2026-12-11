package com.sincgars.console.module.user.dto;

import com.sincgars.console.common.api.PageQuery;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 用户分页查询条件。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@Schema(description = "用户分页查询条件")
public class UserQuery extends PageQuery {

    @Schema(description = "角色：admin 管理员 / operator 操作员", example = "operator")
    private String role;

    @Schema(description = "状态：1 启用 / 0 禁用", example = "1")
    private Integer status;
}
