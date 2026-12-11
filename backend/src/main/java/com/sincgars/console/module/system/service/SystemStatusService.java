package com.sincgars.console.module.system.service;

import com.sincgars.console.module.system.dto.SystemStatus;
import com.sincgars.console.module.system.entity.SystemAlarm;

import java.util.List;

/**
 * 系统状态与告警服务。
 */
public interface SystemStatusService {

    /** 当前系统状态快照 */
    SystemStatus currentStatus();

    /** 最近的告警记录（按发生时间倒序） */
    List<SystemAlarm> recentAlarms(int limit);

    /** 清空全部告警记录（逻辑删除） */
    void clearAlarms();

    /** 新增一条告警并通过 WebSocket 推送 */
    SystemAlarm raiseAlarm(String code, String level, String module, String message);
}
