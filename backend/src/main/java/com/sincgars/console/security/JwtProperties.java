package com.sincgars.console.security;

import lombok.Data;
import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.stereotype.Component;

/**
 * JWT 配置。
 */
@Data
@Component
@ConfigurationProperties(prefix = "jwt")
public class JwtProperties {

    /** 签名密钥，长度不得少于 32 字节 */
    private String secret;

    /** 有效期（分钟） */
    private long expireMinutes = 120;

    /** 携带 Token 的请求头 */
    private String header = "Authorization";

    /** Token 前缀 */
    private String prefix = "Bearer ";

    public long getExpireSeconds() {
        return expireMinutes * 60L;
    }
}
