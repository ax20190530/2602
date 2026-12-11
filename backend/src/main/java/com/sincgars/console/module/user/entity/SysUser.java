package com.sincgars.console.module.user.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.fasterxml.jackson.annotation.JsonIgnore;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

import java.time.LocalDateTime;

/**
 * 系统用户。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("sys_user")
@Schema(description = "系统用户")
public class SysUser extends BaseEntity {

    @Schema(description = "用户名", example = "admin")
    private String username;

    /** BCrypt 密文，不参与响应序列化 */
    @Schema(description = "密码（BCrypt 密文，不参与响应）", hidden = true)
    @JsonIgnore
    private String password;

    @Schema(description = "姓名", example = "管理员")
    private String realName;

    /** admin / operator */
    @Schema(description = "角色：admin 管理员 / operator 操作员", example = "admin")
    private String role;

    /** 绑定电台编号 */
    @Schema(description = "绑定电台编号", example = "01")
    private String radioCode;

    /** 1 启用 / 0 禁用 */
    @Schema(description = "状态：1 启用 / 0 禁用", example = "1")
    private Integer status;

    @Schema(description = "最近登录时间", example = "2026-01-01 08:00:00")
    private LocalDateTime lastLoginAt;
}
