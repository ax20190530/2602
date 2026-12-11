package com.sincgars.console.module.device.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.device.entity.NetworkConfig;
import org.apache.ibatis.annotations.Mapper;

/**
 * 网络配置 Mapper。
 */
@Mapper
public interface NetworkConfigMapper extends BaseMapper<NetworkConfig> {
}
