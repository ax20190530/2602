package com.sincgars.console.module.device.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 网络配置更新请求。
 */
@Data
@Schema(description = "网络配置更新请求")
public class NetworkConfigRequest {

    private static final String IPV4 = "^(25[0-5]|2[0-4]\\d|1\\d{2}|[1-9]?\\d)(\\.(25[0-5]|2[0-4]\\d|1\\d{2}|[1-9]?\\d)){3}$";

    @Schema(description = "IP 地址", example = "192.168.1.10", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "IP 地址不能为空")
    @Pattern(regexp = IPV4, message = "IP 地址格式不正确")
    private String ip;

    @Schema(description = "子网掩码", example = "255.255.255.0", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "子网掩码不能为空")
    @Pattern(regexp = IPV4, message = "子网掩码格式不正确")
    private String netmask;

    @Schema(description = "网关地址", example = "192.168.1.1", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "网关不能为空")
    @Pattern(regexp = IPV4, message = "网关格式不正确")
    private String gateway;

    @Schema(description = "MAC 地址", example = "00:11:22:33:44:55")
    @Size(max = 32, message = "MAC 地址长度不能超过 32")
    private String mac;
}
