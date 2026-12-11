package com.sincgars.console.module.radio.entity;

import com.baomidou.mybatisplus.annotation.TableField;
import com.baomidou.mybatisplus.annotation.TableName;
import com.fasterxml.jackson.annotation.JsonProperty;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

import java.math.BigDecimal;
import java.time.LocalDateTime;

/**
 * 电台台站。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("radio_station")
@Schema(description = "电台台站")
public class RadioStation extends BaseEntity {

    /** 电台编号，如 01 / R-0637-A */
    @Schema(description = "电台编号", example = "01")
    private String code;

    @Schema(description = "电台名称", example = "指挥电台")
    private String name;

    @Schema(description = "电台型号", example = "SINCGARS RT-1523")
    private String model;

    /** online / offline */
    @Schema(description = "在线状态：online 在线 / offline 离线", example = "online")
    private String status;

    @Schema(description = "IP 地址", example = "192.168.1.11")
    private String ip;

    @Schema(description = "网络编号", example = "NET-01")
    private String networkId;

    @Schema(description = "节点编号", example = "N01")
    private String nodeId;

    /** 频段；band 是 OGNL 运算符，Java 属性名改用 freqBand，列名与 JSON 键保持 band */
    @Schema(description = "工作频段", example = "30-88 MHz")
    @JsonProperty("band")
    @TableField("band")
    private String freqBand;

    @Schema(description = "工作频率", example = "45.000 MHz")
    private String freq;

    @Schema(description = "传输速率", example = "16 kbps")
    private String rate;

    @Schema(description = "调制方式", example = "FSK")
    private String modulation;

    @Schema(description = "跳频集名称", example = "CH-01")
    private String hopset;

    @Schema(description = "误码率", example = "1e-5")
    private String ber;

    @Schema(description = "密钥模式", example = "CT")
    private String keyMode;

    /** 信号强度 0-100；signal 为 MySQL 保留字，需显式加反引号 */
    @Schema(description = "信号强度，范围 0-100", example = "86")
    @TableField("`signal`")
    private Integer signal;

    @Schema(description = "经度", example = "116.397128")
    private BigDecimal longitude;

    @Schema(description = "纬度", example = "39.916527")
    private BigDecimal latitude;

    @Schema(description = "最近上线时间", example = "2026-01-01 08:00:00")
    private LocalDateTime lastOnlineAt;

    /** 电台信息描述 */
    @Schema(description = "电台信息描述", example = "一号指挥所主力电台")
    private String content;
}
