package com.sincgars.console.module.auth.controller;

import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import com.sincgars.console.module.device.service.DeviceConfigService;
import com.sincgars.console.common.api.R;
import com.sincgars.console.module.auth.dto.LoginRequest;
import com.sincgars.console.module.auth.dto.LoginResponse;
import com.sincgars.console.module.auth.service.AuthService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.tags.Tag;
import javax.validation.Valid;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * 认证接口。
 */
@Tag(name = "认证登录", description = "用户登录、当前登录用户信息与退出登录")
@RestController
@RequestMapping("/auth")
public class AuthController {

    private final RadioBridgeClient bridge;
    private final DeviceConfigService configs;
    private final AuthService authService;

    public AuthController(AuthService authService, RadioBridgeClient bridge, DeviceConfigService configs) {
        this.bridge = bridge;
        this.configs = configs;
        this.authService = authService;
    }

    @Operation(summary = "用户登录", description = "校验用户名与密码，成功返回 JWT 令牌与用户信息")
    @PostMapping("/login")
    public R<LoginResponse> login(@Valid @RequestBody LoginRequest request) {
        LoginResponse result = authService.login(request);
        bridge.login(configs::getWorkConfig);
        return R.ok(result);
    }

    @Operation(summary = "获取当前登录用户", description = "根据请求头中的令牌返回当前登录用户的基本信息")
    @GetMapping("/me")
    public R<LoginResponse.UserInfo> me() {
        return R.ok(authService.currentUser());
    }

    @Operation(summary = "退出登录", description = "前端清除本地令牌，服务端不做状态保存")
    @PostMapping("/logout")
    public R<Void> logout() {
        return R.ok();
    }
}
