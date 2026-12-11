package com.sincgars.console.module.device.service;

import com.sincgars.console.module.device.dto.NetworkConfigRequest;
import com.sincgars.console.module.device.dto.WorkConfigRequest;
import com.sincgars.console.module.device.entity.NetworkConfig;
import com.sincgars.console.module.device.entity.WorkConfig;

/**
 * 电台设备配置服务。
 */
public interface DeviceConfigService {

    WorkConfig getWorkConfig();

    WorkConfig updateWorkConfig(WorkConfigRequest request);

    NetworkConfig getNetworkConfig();

    NetworkConfig updateNetworkConfig(NetworkConfigRequest request);
}
