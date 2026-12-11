package com.sincgars.console.module.crypto.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.crypto.dto.KeyStoreView;
import com.sincgars.console.module.crypto.dto.KeyUploadRequest;
import com.sincgars.console.module.crypto.service.CryptoKeyService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.tags.Tag;
import jakarta.validation.Valid;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * 密钥管理接口。
 */
@Tag(name = "密钥管理", description = "TSK / TEK 密钥库版本查询与密钥文件上传登记")
@RestController
@RequestMapping("/keys")
public class CryptoKeyController {

    private final CryptoKeyService cryptoKeyService;

    public CryptoKeyController(CryptoKeyService cryptoKeyService) {
        this.cryptoKeyService = cryptoKeyService;
    }

    /** 当前 TSK / TEK 版本与密钥库文件 */
    @Operation(summary = "查询密钥库", description = "返回当前 TSK / TEK 版本与密钥库文件信息")
    @GetMapping
    public R<KeyStoreView> store() {
        return R.ok(cryptoKeyService.getStore());
    }

    /** 上传密钥文件：只登记文件名并递增版本 */
    @Operation(summary = "上传密钥文件", description = "登记密钥文件名并递增密钥库版本，不保存密钥内容")
    @PostMapping("/upload")
    public R<KeyStoreView> upload(@Valid @RequestBody KeyUploadRequest request) {
        return R.ok(cryptoKeyService.upload(request.getFileName()));
    }
}
