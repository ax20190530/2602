package com.sincgars.console.module.auth.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Builder;
import lombok.Data;

import java.io.Serializable;

/**
 * 登录响应。
 */
@Data
@Builder
@Schema(description = "登录响应")
public class LoginResponse implements Serializable {

    @Schema(description = "访问令牌（JWT）", example = "eyJhbGciOiJIUzI1NiJ9...")
    private String token;

    @Schema(description = "令牌类型", example = "Bearer")
    private String tokenType;

    @Schema(description = "令牌有效期（秒）", example = "7200")
    private long expiresIn;

    @Schema(description = "登录用户信息")
    private UserInfo user;

    @Data
    @Builder
    @Schema(description = "登录用户信息")
    public static class UserInfo implements Serializable {

        @Schema(description = "用户主键 ID", example = "1")
        private Long id;

        @Schema(description = "用户名", example = "admin")
        private String username;

        @Schema(description = "姓名", example = "管理员")
        private String realName;

        @Schema(description = "角色：admin 管理员 / operator 操作员", example = "admin")
        private String role;

        @Schema(description = "绑定电台编号", example = "01")
        private String radioCode;
    }
}
