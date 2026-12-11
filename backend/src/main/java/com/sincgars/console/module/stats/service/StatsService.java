package com.sincgars.console.module.stats.service;

import com.sincgars.console.module.stats.dto.StatsOverview;

/**
 * 统计信息服务。
 */
public interface StatsService {

    /**
     * 统计总览。
     *
     * @param period half_hour / hour / day
     */
    StatsOverview overview(String period);
}
