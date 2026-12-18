package com.sincgars.console.config;

import com.sincgars.console.interceptor.RequestLogInterceptor;
import com.sincgars.console.security.AuthInterceptor;
import org.springframework.context.annotation.Configuration;
import org.springframework.web.servlet.config.annotation.InterceptorRegistry;
import org.springframework.web.servlet.config.annotation.WebMvcConfigurer;

/**
 * Web MVC 配置：注册请求日志与鉴权拦截器。
 */
@Configuration
public class WebMvcConfig implements WebMvcConfigurer {

    private final RequestLogInterceptor requestLogInterceptor;
    private final AuthInterceptor authInterceptor;

    public WebMvcConfig(RequestLogInterceptor requestLogInterceptor, AuthInterceptor authInterceptor) {
        this.requestLogInterceptor = requestLogInterceptor;
        this.authInterceptor = authInterceptor;
    }

    @Override
    public void addInterceptors(InterceptorRegistry registry) {
        registry.addInterceptor(requestLogInterceptor)
                .addPathPatterns("/**")
                .order(0);

        registry.addInterceptor(authInterceptor)
                .addPathPatterns("/**")
                .excludePathPatterns("/auth/login", "/error", "/actuator/**", "/socket", "/spectrum", "/demo/**",
                        "/manuals/preview", "/manuals/preview/page-image", "/manuals/preview/ask",
                        "/manuals/preview/retrieve", "/manuals/preview/ask-auto",
                        "/doc.html", "/webjars/**", "/v3/api-docs/**", "/swagger-ui/**",
                        "/swagger-resources/**", "/favicon.ico")
                .order(1);
    }
}
