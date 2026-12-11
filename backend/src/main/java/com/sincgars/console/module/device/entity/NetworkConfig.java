package com.sincgars.console.module.device.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 电台网络配置（单行配置，固定 id = 1）。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("network_config")
@Schema(description = "电台网络配置（单行配置，固定 id = 1）")
public class NetworkConfig extends BaseEntity {

    @Schema(description = "IP 地址", example = "192.168.1.10")
    private String ip;

    @Schema(description = "子网掩码", example = "255.255.255.0")
    private String netmask;

    @Schema(description = "网关地址", example = "192.168.1.1")
    private String gateway;

    @Schema(description = "MAC 地址", example = "00:11:22:33:44:55")
    private String mac;
}
