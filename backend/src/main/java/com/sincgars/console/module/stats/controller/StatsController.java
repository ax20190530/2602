package com.sincgars.console.module.stats.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.stats.dto.StatsOverview;
import com.sincgars.console.module.stats.service.StatsService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

/**
 * 统计信息接口。
 */
@Tag(name = "统计信息", description = "电台数量、消息收发、话音与流量趋势统计")
@RestController
@RequestMapping("/stats")
public class StatsController {

    private final StatsService statsService;

    public StatsController(StatsService statsService) {
        this.statsService = statsService;
    }

    /**
     * 统计总览。
     *
     * @param period half_hour（近 30 分钟）/ hour（近 1 小时）/ day（近 24 小时）
     */
    @Operation(summary = "统计总览", description = "返回电台数量、消息收发、话音次数与流量趋势等统计指标")
    @GetMapping("/overview")
    public R<StatsOverview> overview(
            @Parameter(description = "统计周期：half_hour 近 30 分钟 / hour 近 1 小时 / day 近 24 小时，默认 hour")
            @RequestParam(defaultValue = "hour") String period) {
        return R.ok(statsService.overview(period));
    }
}
