package com.sincgars.console.module.user.service.impl;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.util.PageUtils;
import com.sincgars.console.module.user.dto.UserQuery;
import com.sincgars.console.module.user.dto.UserSaveRequest;
import com.sincgars.console.module.user.entity.SysUser;
import com.sincgars.console.module.user.mapper.SysUserMapper;
import com.sincgars.console.module.user.service.SysUserService;
import com.sincgars.console.security.LoginUser;
import com.sincgars.console.security.UserContext;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.util.StringUtils;

/**
 * 用户服务实现。
 */
@Service
public class SysUserServiceImpl extends ServiceImpl<SysUserMapper, SysUser> implements SysUserService {

    private final PasswordEncoder passwordEncoder;

    public SysUserServiceImpl(PasswordEncoder passwordEncoder) {
        this.passwordEncoder = passwordEncoder;
    }

    @Override
    public PageResult<SysUser> pageUsers(UserQuery query) {
        LambdaQueryWrapper<SysUser> wrapper = Wrappers.lambdaQuery();
        if (StringUtils.hasText(query.getKeyword())) {
            String keyword = query.getKeyword().trim();
            wrapper.and(w -> w.like(SysUser::getUsername, keyword).or().like(SysUser::getRealName, keyword));
        }
        wrapper.eq(StringUtils.hasText(query.getRole()), SysUser::getRole, query.getRole())
                .eq(query.getStatus() != null, SysUser::getStatus, query.getStatus())
                .orderByDesc(SysUser::getCreatedAt);

        Page<SysUser> page = this.page(query.toPage(), wrapper);
        return PageUtils.toPageResult(page);
    }

    @Override
    public SysUser getByIdOrThrow(Long id) {
        SysUser user = getById(id);
        if (user == null) {
            throw BusinessException.notFound("用户不存在");
        }
        return user;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public SysUser createUser(UserSaveRequest request) {
        String username = request.getUsername().trim();
        if (lambdaQuery().eq(SysUser::getUsername, username).count() > 0) {
            throw BusinessException.conflict("用户名已存在");
        }
        SysUser user = new SysUser();
        user.setUsername(username);
        user.setPassword(passwordEncoder.encode(request.getPassword()));
        user.setRealName(request.getRealName());
        user.setRole(request.getRole());
        user.setRadioCode(request.getRadioCode());
        user.setStatus(request.getStatus() == null ? 1 : request.getStatus());
        save(user);
        return user;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public SysUser updateUser(Long id, UserSaveRequest request) {
        SysUser user = getByIdOrThrow(id);
        String username = request.getUsername().trim();
        if (!username.equals(user.getUsername())
                && lambdaQuery().eq(SysUser::getUsername, username).count() > 0) {
            throw BusinessException.conflict("用户名已存在");
        }
        user.setUsername(username);
        user.setRealName(request.getRealName());
        user.setRole(request.getRole());
        user.setRadioCode(request.getRadioCode());
        if (request.getStatus() != null) {
            user.setStatus(request.getStatus());
        }
        updateById(user);
        return user;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void resetPassword(Long id, String rawPassword) {
        getByIdOrThrow(id);
        SysUser update = new SysUser();
        update.setId(id);
        update.setPassword(passwordEncoder.encode(rawPassword));
        updateById(update);
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void deleteUser(Long id) {
        LoginUser current = UserContext.get();
        if (current != null && current.getId() != null && current.getId().equals(id)) {
            throw BusinessException.badRequest("不能删除当前登录账号");
        }
        getByIdOrThrow(id);
        removeById(id);
    }
}
