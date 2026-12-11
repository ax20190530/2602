package com.sincgars.console.common.entity;

import com.baomidou.mybatisplus.annotation.FieldFill;
import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableField;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableLogic;
import com.fasterxml.jackson.annotation.JsonIgnore;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import java.io.Serializable;
import java.time.LocalDateTime;

/**
 * 实体基类：主键、审计时间、逻辑删除。
 */
@Data
public abstract class BaseEntity implements Serializable {

    /** 雪花 ID */
    @Schema(description = "主键 ID（雪花算法生成）", example = "1")
    @TableId(type = IdType.ASSIGN_ID)
    private Long id;

    @Schema(description = "创建时间", example = "2026-01-01 08:00:00")
    @TableField(fill = FieldFill.INSERT)
    private LocalDateTime createdAt;

    @Schema(description = "更新时间", example = "2026-01-01 09:00:00")
    @TableField(fill = FieldFill.INSERT_UPDATE)
    private LocalDateTime updatedAt;

    /** 逻辑删除：0 正常 / 1 已删除，不参与查询与响应序列化 */
    @Schema(description = "逻辑删除标记：0 正常 / 1 已删除", example = "0", hidden = true)
    @TableLogic
    @JsonIgnore
    @TableField(select = false)
    private Integer deleted;
}
