/**
 * 统计信息接口（Spring Boot）
 */
import { request } from './http'

/**
 * 统计总览 GET /stats/overview
 * @param {'half_hour'|'hour'|'day'} period
 * @returns {Promise<object>} 字段见后端 StatsOverview
 */
export function getStatsOverview(period = 'hour') {
    return request({ url: '/stats/overview', params: { period } })
}
