package com.sincgars.console.module.user.dto;

import com.sincgars.console.common.validation.ValidGroups.Create;
import com.sincgars.console.common.validation.ValidGroups.Update;
import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 用户新增/修改请求。新增（Create）要求密码必填，修改（Update）不允许改密码。
 */
@Data
@Schema(description = "用户新增/修改请求：新增时密码必填，修改时不允许改密码")
public class UserSaveRequest {

    @Schema(description = "用户名", example = "operator01", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(groups = {Create.class, Update.class}, message = "用户名不能为空")
    @Size(max = 64, groups = {Create.class, Update.class}, message = "用户名长度不能超过 64")
    private String username;

    @Schema(description = "密码，长度 6-32 位，仅新增时必填", example = "123456")
    @NotBlank(groups = Create.class, message = "密码不能为空")
    @Size(min = 6, max = 32, groups = Create.class, message = "密码长度需在 6-32 位之间")
    private String password;

    @Schema(description = "姓名", example = "张操作员")
    @Size(max = 64, groups = {Create.class, Update.class}, message = "姓名长度不能超过 64")
    private String realName;

    @Schema(description = "角色：admin 管理员 / operator 操作员", example = "operator",
            requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(groups = {Create.class, Update.class}, message = "角色不能为空")
    @Pattern(regexp = "admin|operator", groups = {Create.class, Update.class}, message = "角色只能是 admin 或 operator")
    private String role;

    @Schema(description = "绑定电台编号", example = "01")
    @Size(max = 16, groups = {Create.class, Update.class}, message = "电台编号长度不能超过 16")
    private String radioCode;

    @Schema(description = "状态：1 启用 / 0 禁用", example = "1")
    @Min(value = 0, groups = {Create.class, Update.class}, message = "状态只能是 0 或 1")
    @Max(value = 1, groups = {Create.class, Update.class}, message = "状态只能是 0 或 1")
    private Integer status;
}
