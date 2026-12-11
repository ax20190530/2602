package com.sincgars.console.module.demo.service;

import com.sincgars.console.module.demo.dto.IncomingCallRequest;

import java.util.Map;

/**
 * 演示控制服务：由后台主动触发前端演示事件。
 */
public interface DemoService {

    /** 触发一次来电，通过 WebSocket 广播 radioCall 事件 */
    Map<String, Object> triggerIncomingCall(IncomingCallRequest request);
}
