package com.sincgars.console.module.message.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.message.entity.CommMessage;
import org.apache.ibatis.annotations.Mapper;

/**
 * 通信消息 Mapper。
 */
@Mapper
public interface CommMessageMapper extends BaseMapper<CommMessage> {
}
