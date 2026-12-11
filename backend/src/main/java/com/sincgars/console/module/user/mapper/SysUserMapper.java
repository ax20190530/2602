package com.sincgars.console.module.user.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.user.entity.SysUser;
import org.apache.ibatis.annotations.Mapper;

/**
 * 用户 Mapper。
 */
@Mapper
public interface SysUserMapper extends BaseMapper<SysUser> {
}
