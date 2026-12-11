package com.sincgars.console.module.user.service;

import com.baomidou.mybatisplus.extension.service.IService;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.module.user.dto.UserQuery;
import com.sincgars.console.module.user.dto.UserSaveRequest;
import com.sincgars.console.module.user.entity.SysUser;

/**
 * 用户服务。
 */
public interface SysUserService extends IService<SysUser> {

    PageResult<SysUser> pageUsers(UserQuery query);

    SysUser getByIdOrThrow(Long id);

    SysUser createUser(UserSaveRequest request);

    SysUser updateUser(Long id, UserSaveRequest request);

    void resetPassword(Long id, String rawPassword);

    void deleteUser(Long id);
}
