package com.sincgars.console.module.system.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.system.dto.SystemStatus;
import com.sincgars.console.module.system.entity.SystemAlarm;
import com.sincgars.console.module.system.service.SystemStatusService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

import java.util.List;

/**
 * 系统状态与告警接口。
 */
@Tag(name = "系统状态与告警", description = "顶部状态栏指标与异常告警记录")
@RestController
@RequestMapping("/system")
public class SystemController {

    private final SystemStatusService systemStatusService;

    public SystemController(SystemStatusService systemStatusService) {
        this.systemStatusService = systemStatusService;
    }

    @Operation(summary = "获取系统状态", description = "返回温度、误帧率、本机 IP、工作状态与 GPS，WebSocket 事件名 systemStatus")
    @GetMapping("/status")
    public R<SystemStatus> status() {
        return R.ok(systemStatusService.currentStatus());
    }

    @Operation(summary = "查询告警记录", description = "按发生时间倒序返回最近的告警记录")
    @GetMapping("/alarms")
    public R<List<SystemAlarm>> alarms(
            @Parameter(description = "返回条数，1-100，默认 20") @RequestParam(defaultValue = "20") int limit) {
        return R.ok(systemStatusService.recentAlarms(limit));
    }

    @Operation(summary = "清空告警记录", description = "逻辑删除全部告警记录")
    @DeleteMapping("/alarms")
    public R<Void> clearAlarms() {
        systemStatusService.clearAlarms();
        return R.ok();
    }
}
