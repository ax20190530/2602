package com.sincgars.console.module.demo.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.demo.dto.AlarmRequest;
import com.sincgars.console.module.demo.dto.IncomingCallRequest;
import com.sincgars.console.module.demo.service.DemoService;
import com.sincgars.console.module.system.entity.SystemAlarm;
import com.sincgars.console.module.system.service.SystemStatusService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.security.SecurityRequirements;
import io.swagger.v3.oas.annotations.tags.Tag;
import javax.validation.Valid;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.util.Map;

/**
 * 演示控制接口：后台触发模拟来电、模拟告警。
 */
@Tag(name = "演示控制", description = "演示用接口：后台触发模拟来电、模拟告警等场景")
@RestController
@RequestMapping("/demo")
public class DemoController {

    private final DemoService demoService;
    private final SystemStatusService systemStatusService;

    public DemoController(DemoService demoService, SystemStatusService systemStatusService) {
        this.demoService = demoService;
        this.systemStatusService = systemStatusService;
    }

    /**
     * 触发一次来电，前端收到 radioCall 后进入接听界面。
     * 请求体可省略：{@code {"radioCode":"02","radioName":"电台2","durationSeconds":8}}
     */
    @Operation(summary = "触发模拟来电", description = "后台触发一次来电，前端收到 radioCall 事件后进入接听界面；请求体可省略")
    @SecurityRequirements
    @PostMapping("/incoming-call")
    public R<Map<String, Object>> incomingCall(@Valid @RequestBody(required = false) IncomingCallRequest request) {
        throw com.sincgars.console.common.exception.BusinessException.conflict("模拟来电已停用");
    }

    /**
     * 触发一条模拟告警，前端收到 systemAlarm 后追加到顶部铃铛与告警弹窗。
     * 请求体可省略：{@code {"code":"ERR_CONN","level":"error","module":"网络通信","message":"链路超时"}}
     */
    @Operation(summary = "触发模拟告警", description = "后台新增一条告警并推送给前端，事件名 systemAlarm；请求体可省略")
    @SecurityRequirements
    @PostMapping("/alarm")
    public R<SystemAlarm> alarm(@Valid @RequestBody(required = false) AlarmRequest request) {
        AlarmRequest query = request == null ? new AlarmRequest() : request;
        return R.ok(systemStatusService.raiseAlarm(query.getCode(), query.getLevel(),
                query.getModule(), query.getMessage()));
    }
}
