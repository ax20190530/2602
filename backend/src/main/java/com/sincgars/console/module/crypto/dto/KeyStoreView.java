package com.sincgars.console.module.crypto.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import java.util.ArrayList;
import java.util.List;

/**
 * 密钥库视图：版本、文件与 TSK / TEK 行。
 */
@Data
@Schema(description = "密钥库视图：版本、文件与 TSK / TEK 行")
public class KeyStoreView {

    @Schema(description = "密钥库版本号", example = "6")
    private int version;

    @Schema(description = "密钥库文件名", example = "keystore_v6.dat")
    private String fileName;

    @Schema(description = "密钥库状态", example = "active")
    private String status;

    /** 同步日期 yyyy-MM-dd */
    @Schema(description = "同步日期，格式 yyyy-MM-dd", example = "2026-01-01")
    private String syncDate;

    /** 更新日期 yyyy-MM-dd */
    @Schema(description = "更新日期，格式 yyyy-MM-dd", example = "2026-01-01")
    private String updatedAt;

    @Schema(description = "TSK / TEK 密钥行列表")
    private List<KeyRow> rows = new ArrayList<>();

    @Data
    @Schema(description = "密钥行（TSK / TEK）")
    public static class KeyRow {

        /** TSK / TEK */
        @Schema(description = "密钥类型：TSK 任务密钥 / TEK 传输加密密钥", example = "TSK")
        private String code;

        @Schema(description = "密钥说明", example = "任务密钥")
        private String desc;

        /** 展示值，如 TSK6 */
        @Schema(description = "展示值", example = "TSK6")
        private String value;

        @Schema(description = "状态", example = "active")
        private String status;
    }
}
