package com.sincgars.console.module.hopset.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 跳频集（仅保存文件元数据，不保存加密内容）。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("hopset")
@Schema(description = "跳频集（仅保存文件元数据，不保存加密内容）")
public class Hopset extends BaseEntity {

    @Schema(description = "跳频集名称", example = "标准信道 01")
    private String name;

    /** 信道号 1-7 */
    @Schema(description = "信道号，范围 1-7", example = "1")
    private Integer channelNo;

    /** standard / custom */
    @Schema(description = "跳频集类型：standard 标准 / custom 自定义", example = "standard")
    private String type;

    @Schema(description = "跳频集文件名", example = "hopset_ch01.dat")
    private String fileName;

    @Schema(description = "频点数量", example = "232")
    private Integer freqCount;

    /** active / empty */
    @Schema(description = "状态：active 已配置 / empty 未配置", example = "active")
    private String status;
}
