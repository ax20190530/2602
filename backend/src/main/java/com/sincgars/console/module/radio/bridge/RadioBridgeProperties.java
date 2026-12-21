package com.sincgars.console.module.radio.bridge;

import lombok.Data;
import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.stereotype.Component;

/**
 * C++ 电台桥接（radio_bridge）连接配置，对应 application.yml 的 {@code radio.bridge.*}。
 */
@Data
@Component
@ConfigurationProperties(prefix = "radio.bridge")
public class RadioBridgeProperties {

    /** 是否启用桥接；关闭时话音仅做浏览器间转发，/radio/data 返回失败 */
    private boolean enabled = true;

    private String host = "127.0.0.1";

    private int port = 9100;

    private int connectTimeoutMs = 1500;

    private int requestTimeoutMs = 10000;

    private int reconnectIntervalMs = 3000;
}
