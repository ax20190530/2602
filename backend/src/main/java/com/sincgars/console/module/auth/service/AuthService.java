package com.sincgars.console.module.auth.service;

import com.sincgars.console.module.auth.dto.LoginRequest;
import com.sincgars.console.module.auth.dto.LoginResponse;

/**
 * 认证服务。
 */
public interface AuthService {

    LoginResponse login(LoginRequest request);

    LoginResponse.UserInfo currentUser();
}
