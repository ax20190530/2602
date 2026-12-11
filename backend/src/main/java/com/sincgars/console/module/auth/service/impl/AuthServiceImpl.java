package com.sincgars.console.module.auth.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.auth.dto.LoginRequest;
import com.sincgars.console.module.auth.dto.LoginResponse;
import com.sincgars.console.module.auth.service.AuthService;
import com.sincgars.console.module.user.entity.SysUser;
import com.sincgars.console.module.user.mapper.SysUserMapper;
import com.sincgars.console.security.JwtProperties;
import com.sincgars.console.security.JwtUtils;
import com.sincgars.console.security.LoginUser;
import com.sincgars.console.security.UserContext;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;

/**
 * 认证服务实现。
 */
@Service
public class AuthServiceImpl implements AuthService {

    private final SysUserMapper sysUserMapper;
    private final PasswordEncoder passwordEncoder;
    private final JwtUtils jwtUtils;
    private final JwtProperties jwtProperties;

    public AuthServiceImpl(SysUserMapper sysUserMapper,
                           PasswordEncoder passwordEncoder,
                           JwtUtils jwtUtils,
                           JwtProperties jwtProperties) {
        this.sysUserMapper = sysUserMapper;
        this.passwordEncoder = passwordEncoder;
        this.jwtUtils = jwtUtils;
        this.jwtProperties = jwtProperties;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public LoginResponse login(LoginRequest request) {
        SysUser user = sysUserMapper.selectOne(Wrappers.<SysUser>lambdaQuery()
                .eq(SysUser::getUsername, request.getUsername().trim())
                .last("limit 1"));

        if (user == null || !passwordEncoder.matches(request.getPassword(), user.getPassword())) {
            throw BusinessException.unauthorized("账号或密码不正确");
        }
        if (!Integer.valueOf(1).equals(user.getStatus())) {
            throw BusinessException.badRequest("账号已被禁用，请联系管理员");
        }

        sysUserMapper.update(null, Wrappers.<SysUser>lambdaUpdate()
                .eq(SysUser::getId, user.getId())
                .set(SysUser::getLastLoginAt, LocalDateTime.now()));

        LoginUser loginUser = new LoginUser();
        loginUser.setId(user.getId());
        loginUser.setUsername(user.getUsername());
        loginUser.setRealName(user.getRealName());
        loginUser.setRole(user.getRole());
        loginUser.setRadioCode(user.getRadioCode());

        return LoginResponse.builder()
                .token(jwtUtils.generate(loginUser))
                .tokenType("Bearer")
                .expiresIn(jwtProperties.getExpireSeconds())
                .user(toUserInfo(user))
                .build();
    }

    @Override
    public LoginResponse.UserInfo currentUser() {
        LoginUser loginUser = UserContext.get();
        if (loginUser == null) {
            throw BusinessException.unauthorized("未登录或登录已失效");
        }
        return LoginResponse.UserInfo.builder()
                .id(loginUser.getId())
                .username(loginUser.getUsername())
                .realName(loginUser.getRealName())
                .role(loginUser.getRole())
                .radioCode(loginUser.getRadioCode())
                .build();
    }

    private LoginResponse.UserInfo toUserInfo(SysUser user) {
        return LoginResponse.UserInfo.builder()
                .id(user.getId())
                .username(user.getUsername())
                .realName(user.getRealName())
                .role(user.getRole())
                .radioCode(user.getRadioCode())
                .build();
    }
}
