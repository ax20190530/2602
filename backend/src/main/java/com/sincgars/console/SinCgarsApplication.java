package com.sincgars.console;

import org.apache.ibatis.annotations.Mapper;
import org.mybatis.spring.annotation.MapperScan;
import org.springframework.boot.SpringApplication;
import org.springframework.boot.autoconfigure.SpringBootApplication;
import org.springframework.scheduling.annotation.EnableScheduling;

/**
 * SINCGARS 指挥终端后端服务启动类。
 *
 * <p>服务默认监听 8080 端口，接口无上下文前缀，与前端 API 契约保持一致。</p>
 */
@SpringBootApplication
@EnableScheduling
@MapperScan(basePackages = "com.sincgars.console.module", annotationClass = Mapper.class)
public class SinCgarsApplication {

    public static void main(String[] args) {
        SpringApplication.run(SinCgarsApplication.class, args);
    }
}
