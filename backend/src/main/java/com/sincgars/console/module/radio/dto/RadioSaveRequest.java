package com.sincgars.console.module.radio.dto;

import com.sincgars.console.common.validation.ValidGroups.Create;
import com.sincgars.console.common.validation.ValidGroups.Update;
import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.DecimalMax;
import jakarta.validation.constraints.DecimalMin;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Size;
import lombok.Data;

import java.math.BigDecimal;
import java.time.LocalDateTime;

/**
 * 电台新增/修改请求。
 */
@Data
@Schema(description = "电台新增/修改请求")
public class RadioSaveRequest {

    @Schema(description = "电台编号", example = "01", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(groups = {Create.class, Update.class}, message = "电台编号不能为空")
    @Size(max = 16, groups = {Create.class, Update.class}, message = "电台编号长度不能超过 16")
    private String code;

    @Schema(description = "电台名称", example = "指挥电台", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(groups = {Create.class, Update.class}, message = "电台名称不能为空")
    @Size(max = 64, groups = {Create.class, Update.class}, message = "电台名称长度不能超过 64")
    private String name;

    @Schema(description = "电台型号", example = "SINCGARS RT-1523")
    @Size(max = 64, groups = {Create.class, Update.class}, message = "型号长度不能超过 64")
    private String model;

    @Schema(description = "在线状态：online 在线 / offline 离线", example = "online")
    @Pattern(regexp = "online|offline", groups = {Create.class, Update.class}, message = "状态只能是 online 或 offline")
    private String status;

    @Schema(description = "IP 地址", example = "192.168.1.11")
    @Size(max = 45, groups = {Create.class, Update.class}, message = "IP 长度不能超过 45")
    private String ip;

    @Schema(description = "网络编号", example = "NET-01")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "网络编号长度不能超过 32")
    private String networkId;

    @Schema(description = "节点编号", example = "N01")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "节点编号长度不能超过 32")
    private String nodeId;

    @Schema(description = "工作频段", example = "30-88 MHz")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "频段长度不能超过 32")
    private String band;

    @Schema(description = "工作频率", example = "45.000 MHz")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "频率长度不能超过 32")
    private String freq;

    @Schema(description = "传输速率", example = "16 kbps")
    @Size(max = 16, groups = {Create.class, Update.class}, message = "速率长度不能超过 16")
    private String rate;

    @Schema(description = "调制方式", example = "FSK")
    @Size(max = 16, groups = {Create.class, Update.class}, message = "调制方式长度不能超过 16")
    private String modulation;

    @Schema(description = "跳频集名称", example = "CH-01")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "跳频集长度不能超过 32")
    private String hopset;

    @Schema(description = "误码率", example = "1e-5")
    @Size(max = 32, groups = {Create.class, Update.class}, message = "误码率长度不能超过 32")
    private String ber;

    @Schema(description = "密钥模式", example = "CT")
    @Size(max = 16, groups = {Create.class, Update.class}, message = "密钥模式长度不能超过 16")
    private String keyMode;

    @Schema(description = "信号强度，范围 0-100", example = "86")
    @Min(value = 0, groups = {Create.class, Update.class}, message = "信号强度不能小于 0")
    @Max(value = 100, groups = {Create.class, Update.class}, message = "信号强度不能大于 100")
    private Integer signal;

    @Schema(description = "经度，范围 -180 ~ 180", example = "116.397128")
    @DecimalMin(value = "-180.0", groups = {Create.class, Update.class}, message = "经度范围应为 -180 ~ 180")
    @DecimalMax(value = "180.0", groups = {Create.class, Update.class}, message = "经度范围应为 -180 ~ 180")
    private BigDecimal longitude;

    @Schema(description = "纬度，范围 -90 ~ 90", example = "39.916527")
    @DecimalMin(value = "-90.0", groups = {Create.class, Update.class}, message = "纬度范围应为 -90 ~ 90")
    @DecimalMax(value = "90.0", groups = {Create.class, Update.class}, message = "纬度范围应为 -90 ~ 90")
    private BigDecimal latitude;

    @Schema(description = "最近上线时间", example = "2026-01-01 08:00:00")
    private LocalDateTime lastOnlineAt;

    @Schema(description = "电台信息描述", example = "一号指挥所主力电台")
    @Size(max = 255, groups = {Create.class, Update.class}, message = "电台信息长度不能超过 255")
    private String content;
}
