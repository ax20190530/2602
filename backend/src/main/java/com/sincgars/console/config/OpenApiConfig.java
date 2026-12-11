package com.sincgars.console.config;

import io.swagger.v3.oas.models.Components;
import io.swagger.v3.oas.models.OpenAPI;
import io.swagger.v3.oas.models.info.Contact;
import io.swagger.v3.oas.models.info.Info;
import io.swagger.v3.oas.models.security.SecurityRequirement;
import io.swagger.v3.oas.models.security.SecurityScheme;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;

/**
 * 接口文档配置：中文标题、说明与 Bearer Token 鉴权方式。
 */
@Configuration
public class OpenApiConfig {

    @Bean
    public OpenAPI sincgarsOpenApi() {
        return new OpenAPI()
                .info(new Info()
                        .title("SINCGARS 电台软件系统接口文档")
                        .description("包含登录认证、电台管理、通讯记录、工作与网络配置、用户管理、文件传输、"
                                + "统计信息、跳频集、密钥库与演示控制等后台接口。除登录接口外，均需携带 Bearer Token。")
                        .version("1.0.0")
                        .contact(new Contact().name("SINCGARS 项目组")))
                .components(new Components().addSecuritySchemes("BearerAuth",
                        new SecurityScheme()
                                .type(SecurityScheme.Type.HTTP)
                                .scheme("bearer")
                                .bearerFormat("JWT")
                                .description("登录接口返回的 token，填写时无需再加 Bearer 前缀")))
                .addSecurityItem(new SecurityRequirement().addList("BearerAuth"));
    }
}
