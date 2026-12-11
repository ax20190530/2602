package com.sincgars.console.security;

import lombok.Data;

import java.io.Serializable;

/**
 * 当前登录用户快照（存放于 Token 与 ThreadLocal）。
 */
@Data
public class LoginUser implements Serializable {

    private Long id;
    private String username;
    private String realName;
    private String role;
    private String radioCode;
}
