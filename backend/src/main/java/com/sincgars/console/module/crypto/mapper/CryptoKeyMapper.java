package com.sincgars.console.module.crypto.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.crypto.entity.CryptoKey;
import org.apache.ibatis.annotations.Mapper;

@Mapper
public interface CryptoKeyMapper extends BaseMapper<CryptoKey> {
}
