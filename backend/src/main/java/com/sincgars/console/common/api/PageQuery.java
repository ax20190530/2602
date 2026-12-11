package com.sincgars.console.common.api;

import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import lombok.Data;

/**
 * 通用分页查询入参。
 */
@Data
@Schema(description = "通用分页查询入参")
public class PageQuery {

    @Schema(description = "页码，从 1 开始", example = "1")
    @Min(value = 1, message = "页码不能小于 1")
    private long pageNum = 1;

    @Schema(description = "每页条数，范围 1-100", example = "10")
    @Min(value = 1, message = "每页条数不能小于 1")
    @Max(value = 100, message = "每页条数不能大于 100")
    private long pageSize = 10;

    /** 通用模糊关键字，由各业务查询自行决定匹配字段 */
    @Schema(description = "通用模糊关键字，由各业务查询自行决定匹配字段", example = "指挥")
    private String keyword;

    public <T> Page<T> toPage() {
        return new Page<>(pageNum, pageSize);
    }
}
