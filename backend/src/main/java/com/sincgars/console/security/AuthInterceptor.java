package com.sincgars.console.security;

import com.sincgars.console.common.exception.BusinessException;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;
import org.springframework.http.HttpMethod;
import org.springframework.stereotype.Component;
import org.springframework.util.StringUtils;
import org.springframework.web.servlet.HandlerInterceptor;

/**
 * JWT 鉴权拦截器：解析 Bearer Token 并写入用户上下文。
 */
@Component
public class AuthInterceptor implements HandlerInterceptor {

    private final JwtProperties properties;
    private final JwtUtils jwtUtils;

    public AuthInterceptor(JwtProperties properties, JwtUtils jwtUtils) {
        this.properties = properties;
        this.jwtUtils = jwtUtils;
    }

    @Override
    public boolean preHandle(HttpServletRequest request, HttpServletResponse response, Object handler) {
        if (HttpMethod.OPTIONS.matches(request.getMethod())) {
            return true;
        }
        String header = request.getHeader(properties.getHeader());
        String prefix = properties.getPrefix();
        String token = StringUtils.hasText(header) && header.startsWith(prefix)
                ? header.substring(prefix.length()).trim()
                : null;
        if (!StringUtils.hasText(token)) {
            throw BusinessException.unauthorized("未登录或登录已失效");
        }
        try {
            UserContext.set(jwtUtils.parse(token));
        } catch (Exception ex) {
            throw BusinessException.unauthorized("登录凭证无效或已过期");
        }
        return true;
    }

    @Override
    public void afterCompletion(HttpServletRequest request, HttpServletResponse response, Object handler, Exception ex) {
        UserContext.clear();
    }
}
