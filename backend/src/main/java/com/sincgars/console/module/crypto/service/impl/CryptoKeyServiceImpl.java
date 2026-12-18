package com.sincgars.console.module.crypto.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.module.crypto.dto.KeyStoreView;
import com.sincgars.console.module.crypto.entity.CryptoKey;
import com.sincgars.console.module.crypto.mapper.CryptoKeyMapper;
import com.sincgars.console.module.crypto.service.CryptoKeyService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.util.StringUtils;

import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Arrays;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * 密钥库管理服务实现：只操作元数据，密钥文件内容与密码均不落库。
 */
@Service
public class CryptoKeyServiceImpl implements CryptoKeyService {

    private static final DateTimeFormatter DATE_FORMATTER = DateTimeFormatter.ofPattern("yyyy-MM-dd");
    private static final Pattern VERSION_PATTERN = Pattern.compile("(\\d+)");

    private static final String TYPE_TSK = "TSK";
    private static final String TYPE_TEK = "TEK";
    private static final String STATUS_ACTIVE = "active";
    private static final int DEFAULT_VERSION = 6;

    private final CryptoKeyMapper cryptoKeyMapper;

    public CryptoKeyServiceImpl(CryptoKeyMapper cryptoKeyMapper) {
        this.cryptoKeyMapper = cryptoKeyMapper;
    }

    @Override
    public KeyStoreView getStore() {
        List<CryptoKey> keys = loadKeys();
        CryptoKey tsk = find(keys, TYPE_TSK);
        CryptoKey tek = find(keys, TYPE_TEK);

        int version = Math.max(versionOf(tsk), versionOf(tek));
        if (version <= 0) {
            version = DEFAULT_VERSION;
        }

        KeyStoreView view = new KeyStoreView();
        view.setVersion(version);
        view.setFileName(firstText(tsk == null ? null : tsk.getFileName(),
                tek == null ? null : tek.getFileName()));
        view.setStatus(STATUS_ACTIVE);

        LocalDateTime updatedAt = latestUpdatedAt(tsk, tek);
        view.setUpdatedAt(updatedAt == null ? "" : updatedAt.format(DATE_FORMATTER));
        view.setSyncDate(view.getUpdatedAt());
        view.getRows().add(row(TYPE_TSK, "传输加密密钥", version, tsk));
        view.getRows().add(row(TYPE_TEK, "流量加密密钥", version, tek));
        return view;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public KeyStoreView upload(String fileName) {
        List<CryptoKey> keys = loadKeys();
        int nextVersion = Math.max(versionOf(find(keys, TYPE_TSK)), versionOf(find(keys, TYPE_TEK)));
        if (nextVersion <= 0) {
            nextVersion = DEFAULT_VERSION;
        }
        nextVersion += 1;

        upsert(keys, TYPE_TSK, nextVersion, fileName);
        upsert(keys, TYPE_TEK, nextVersion, fileName);
        return getStore();
    }

    private List<CryptoKey> loadKeys() {
        return cryptoKeyMapper.selectList(Wrappers.<CryptoKey>lambdaQuery()
                .in(CryptoKey::getKeyType, Arrays.asList(TYPE_TSK, TYPE_TEK))
                .orderByAsc(CryptoKey::getKeyType));
    }

    private CryptoKey find(List<CryptoKey> keys, String type) {
        return keys.stream()
                .filter(item -> type.equalsIgnoreCase(item.getKeyType()))
                .findFirst()
                .orElse(null);
    }

    private void upsert(List<CryptoKey> keys, String type, int version, String fileName) {
        CryptoKey entity = find(keys, type);
        if (entity == null) {
            entity = new CryptoKey();
            entity.setKeyType(type);
            entity.setKeyVersion(String.valueOf(version));
            entity.setFileName(fileName);
            entity.setStatus(STATUS_ACTIVE);
            cryptoKeyMapper.insert(entity);
            keys.add(entity);
            return;
        }
        entity.setKeyVersion(String.valueOf(version));
        entity.setFileName(fileName);
        entity.setStatus(STATUS_ACTIVE);
        entity.setUpdatedAt(LocalDateTime.now());
        cryptoKeyMapper.updateById(entity);
    }

    private KeyStoreView.KeyRow row(String code, String desc, int version, CryptoKey entity) {
        KeyStoreView.KeyRow row = new KeyStoreView.KeyRow();
        row.setCode(code);
        row.setDesc(desc);
        row.setValue(code + version);
        row.setStatus(entity == null || entity.getStatus() == null ? STATUS_ACTIVE : entity.getStatus());
        return row;
    }

    private int versionOf(CryptoKey entity) {
        if (entity == null || !StringUtils.hasText(entity.getKeyVersion())) {
            return 0;
        }
        Matcher matcher = VERSION_PATTERN.matcher(entity.getKeyVersion());
        if (!matcher.find()) {
            return 0;
        }
        try {
            return Integer.parseInt(matcher.group(1));
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    private LocalDateTime latestUpdatedAt(CryptoKey tsk, CryptoKey tek) {
        LocalDateTime result = null;
        for (CryptoKey entity : new CryptoKey[]{tsk, tek}) {
            if (entity == null || entity.getUpdatedAt() == null) {
                continue;
            }
            if (result == null || entity.getUpdatedAt().isAfter(result)) {
                result = entity.getUpdatedAt();
            }
        }
        return result;
    }

    private String firstText(String first, String second) {
        if (StringUtils.hasText(first)) {
            return first;
        }
        return StringUtils.hasText(second) ? second : "";
    }
}
