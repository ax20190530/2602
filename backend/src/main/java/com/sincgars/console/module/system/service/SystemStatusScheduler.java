package com.sincgars.console.module.system.service;

import com.sincgars.console.common.ws.SocketSessionRegistry;
import org.springframework.boot.autoconfigure.condition.ConditionalOnProperty;
import org.springframework.context.annotation.Profile;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Component;

/**
 * 系统状态实时推送（仅 dev 环境）：定期把状态快照通过 WebSocket 广播给前端。
 *
 * <p>事件名 {@code systemStatus}，payload 与 GET /system/status 一致。</p>
 */
@Component
@Profile("dev")
@ConditionalOnProperty(name = "app.demo.status-push-enabled", havingValue = "true", matchIfMissing = true)
public class SystemStatusScheduler {

    private final SystemStatusService systemStatusService;
    private final SocketSessionRegistry socketSessionRegistry;

    public SystemStatusScheduler(SystemStatusService systemStatusService,
                                 SocketSessionRegistry socketSessionRegistry) {
        this.systemStatusService = systemStatusService;
        this.socketSessionRegistry = socketSessionRegistry;
    }

    @Scheduled(fixedDelayString = "${app.demo.status-push-interval-ms:5000}")
    public void push() {
        if (socketSessionRegistry.onlineCount() == 0) {
            return;
        }
        socketSessionRegistry.broadcast("systemStatus", systemStatusService.currentStatus());
    }
}
