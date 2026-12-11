package com.sincgars.console.module.system.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.system.entity.SystemAlarm;
import org.apache.ibatis.annotations.Mapper;

/**
 * 系统告警表 Mapper。
 */
@Mapper
public interface SystemAlarmMapper extends BaseMapper<SystemAlarm> {
}
