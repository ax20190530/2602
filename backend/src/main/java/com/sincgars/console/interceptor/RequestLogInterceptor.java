package com.sincgars.console.interceptor;

import com.sincgars.console.common.util.IpUtils;
import com.sincgars.console.security.LoginUser;
import com.sincgars.console.security.UserContext;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.slf4j.MDC;
import org.springframework.stereotype.Component;
import org.springframework.web.servlet.HandlerInterceptor;

import java.util.UUID;
import java.util.regex.Pattern;

/**
 * 统一请求日志拦截器：为每次请求生成 traceId，记录方法、路径、客户端 IP、用户、状态码与耗时。
 */
@Component
public class RequestLogInterceptor implements HandlerInterceptor {

    private static final Logger log = LoggerFactory.getLogger(RequestLogInterceptor.class);
    private static final String START_ATTR = RequestLogInterceptor.class.getName() + ".START";

    /** 敏感参数脱敏 */
    private static final Pattern SENSITIVE = Pattern.compile("(?i)(password|passwd|pwd|token|apiKey|api_key)=([^&\\s]*)");

    @Override
    public boolean preHandle(HttpServletRequest request, HttpServletResponse response, Object handler) {
        String traceId = UUID.randomUUID().toString().replace("-", "").substring(0, 16);
        MDC.put("traceId", traceId);
        request.setAttribute(START_ATTR, System.currentTimeMillis());

        String query = mask(request.getQueryString());
        log.info("--> {} {}{} clientIp={}", request.getMethod(), request.getRequestURI(),
                query == null ? "" : "?" + query, IpUtils.getClientIp(request));
        return true;
    }

    @Override
    public void afterCompletion(HttpServletRequest request, HttpServletResponse response, Object handler, Exception ex) {
        Object start = request.getAttribute(START_ATTR);
        long cost = start instanceof Long startedAt ? System.currentTimeMillis() - startedAt : -1L;
        LoginUser user = UserContext.get();
        log.info("<-- {} {} status={} cost={}ms user={}", request.getMethod(), request.getRequestURI(),
                response.getStatus(), cost, user == null ? "anonymous" : user.getUsername());
        MDC.remove("traceId");
    }

    private static String mask(String text) {
        return text == null ? null : SENSITIVE.matcher(text).replaceAll("$1=***");
    }
}
