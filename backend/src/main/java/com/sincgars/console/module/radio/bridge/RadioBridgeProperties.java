package com.sincgars.console.module.radio.bridge;

import lombok.Data;
import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.stereotype.Component;

import java.util.ArrayList;
import java.util.List;

/**
 * C++ 电台桥接（radio_bridge）连接配置，对应 application.yml 的 {@code radio.bridge.*}。
 */
@Data
@Component
@ConfigurationProperties(prefix = "radio.bridge")
public class RadioBridgeProperties {

    /** 是否启用桥接；关闭时话音仅做浏览器间转发，/radio/data 返回失败 */
    private boolean enabled = true;

    /** 兼容旧配置：未配置 nodes 时使用该地址作为唯一桥接节点 */
    private String host = "127.0.0.1";

    private int port = 9100;

    /** 多桥接节点列表；第一个节点为主节点（发送/话音/附件/状态默认走它），其余节点接收其主动上报事件 */
    private List<Node> nodes = new ArrayList<>();

    private int connectTimeoutMs = 1500;

    private int requestTimeoutMs = 10000;

    private int reconnectIntervalMs = 3000;

    @Data
    public static class Node {
        private String name;
        private String host = "127.0.0.1";
        private int port;
    }
}
