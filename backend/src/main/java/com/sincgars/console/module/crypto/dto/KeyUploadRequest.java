package com.sincgars.console.module.crypto.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.Size;
import lombok.Data;

/**
 * 上传密钥文件：只登记文件名，密码由前端本地校验、不传输、不落库。
 */
@Data
@Schema(description = "上传密钥文件请求：只登记文件名，密码由前端本地校验、不传输、不落库")
public class KeyUploadRequest {

    @Schema(description = "密钥文件名", example = "keystore_v7.dat", requiredMode = Schema.RequiredMode.REQUIRED)
    @NotBlank(message = "文件名不能为空")
    @Size(max = 255, message = "文件名长度不能超过 255")
    private String fileName;
}
