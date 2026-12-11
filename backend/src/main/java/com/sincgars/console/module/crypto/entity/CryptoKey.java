package com.sincgars.console.module.crypto.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;
import lombok.EqualsAndHashCode;

/**
 * 密钥库条目（TSK / TEK），仅保存版本与文件元数据，不保存密钥内容。
 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("crypto_key")
@Schema(description = "密钥库条目（TSK / TEK），仅保存版本与文件元数据，不保存密钥内容")
public class CryptoKey extends BaseEntity {

    /** TSK / TEK */
    @Schema(description = "密钥类型：TSK 任务密钥 / TEK 传输加密密钥", example = "TSK")
    private String keyType;

    @Schema(description = "密钥版本号", example = "6")
    private String keyVersion;

    @Schema(description = "密钥文件名", example = "keystore_v6.dat")
    private String fileName;

    /** active / empty */
    @Schema(description = "状态：active 有效 / empty 未配置", example = "active")
    private String status;
}
