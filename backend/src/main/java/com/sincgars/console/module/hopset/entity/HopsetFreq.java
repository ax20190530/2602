package com.sincgars.console.module.hopset.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 自定义跳频集频点（信道 07）。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("hopset_freq")
@Schema(description = "自定义跳频集频点（信道 07）")
public class HopsetFreq extends BaseEntity {

    @Schema(description = "所属跳频集 ID", example = "1")
    private Long hopsetId;

    /** 频点 kHz */
    @Schema(description = "频点（kHz）", example = "45000")
    private Integer freqKhz;

    /** 序号，从 1 开始 */
    @Schema(description = "序号，从 1 开始", example = "1")
    private Integer seq;
}
