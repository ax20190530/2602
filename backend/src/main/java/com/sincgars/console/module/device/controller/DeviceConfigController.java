package com.sincgars.console.module.device.controller;

import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import com.sincgars.console.common.api.R;
import com.sincgars.console.module.device.dto.NetworkConfigRequest;
import com.sincgars.console.module.device.dto.WorkConfigRequest;
import com.sincgars.console.module.device.entity.NetworkConfig;
import com.sincgars.console.module.device.entity.WorkConfig;
import com.sincgars.console.module.device.service.DeviceConfigService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.tags.Tag;
import javax.validation.Valid;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * 电台设备配置接口。
 */
@Tag(name = "工作/网络配置", description = "电台工作参数与网络参数的查询与更新")
@RestController
@RequestMapping("/config")
public class DeviceConfigController {

    private final RadioBridgeClient bridge;
    private final DeviceConfigService deviceConfigService;

    public DeviceConfigController(DeviceConfigService deviceConfigService, RadioBridgeClient bridge) {
        this.bridge = bridge;
        this.deviceConfigService = deviceConfigService;
    }

    @Operation(summary = "获取工作配置", description = "返回波形、报文模式、速率、信道等工作参数")
    @GetMapping("/work")
    public R<WorkConfig> getWorkConfig() {
        return R.ok(deviceConfigService.getWorkConfig());
    }

    @Operation(summary = "更新工作配置", description = "保存波形、报文模式、速率、信道等工作参数")
    @PutMapping("/work")
    public R<WorkConfig> updateWorkConfig(@Valid @RequestBody WorkConfigRequest request) {
        return R.ok(bridge.update(() -> deviceConfigService.updateWorkConfig(request)));
    }

    @Operation(summary = "获取网络配置", description = "返回 IP、子网掩码、网关与 MAC 地址")
    @GetMapping("/network")
    public R<NetworkConfig> getNetworkConfig() {
        return R.ok(deviceConfigService.getNetworkConfig());
    }

    @Operation(summary = "更新网络配置", description = "保存 IP、子网掩码、网关与 MAC 地址")
    @PutMapping("/network")
    public R<NetworkConfig> updateNetworkConfig(@Valid @RequestBody NetworkConfigRequest request) {
        return R.ok(deviceConfigService.updateNetworkConfig(request));
    }
}
