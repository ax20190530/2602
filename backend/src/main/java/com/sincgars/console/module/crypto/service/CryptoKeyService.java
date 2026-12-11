package com.sincgars.console.module.crypto.service;

import com.sincgars.console.module.crypto.dto.KeyStoreView;

/**
 * 密钥库管理服务。
 */
public interface CryptoKeyService {

    /** 读取当前密钥库状态 */
    KeyStoreView getStore();

    /** 上传密钥文件：TSK / TEK 版本递增并记录文件名 */
    KeyStoreView upload(String fileName);
}
