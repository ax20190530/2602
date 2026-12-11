package com.sincgars.console.config;

import com.sincgars.console.common.ws.RadioCommSocketHandler;
import com.sincgars.console.common.ws.SpectrumSocketHandler;
import org.springframework.context.annotation.Configuration;
import org.springframework.web.socket.config.annotation.EnableWebSocket;
import org.springframework.web.socket.config.annotation.WebSocketConfigurer;
import org.springframework.web.socket.config.annotation.WebSocketHandlerRegistry;

/**
 * WebSocket 配置：
 * <ul>
 *   <li>ws://host:8080/socket 电台通讯实时通道</li>
 *   <li>ws://host:8080/spectrum 实时频谱通道</li>
 * </ul>
 */
@Configuration
@EnableWebSocket
public class WebSocketConfig implements WebSocketConfigurer {

    private final RadioCommSocketHandler radioCommSocketHandler;
    private final SpectrumSocketHandler spectrumSocketHandler;

    public WebSocketConfig(RadioCommSocketHandler radioCommSocketHandler,
                           SpectrumSocketHandler spectrumSocketHandler) {
        this.radioCommSocketHandler = radioCommSocketHandler;
        this.spectrumSocketHandler = spectrumSocketHandler;
    }

    @Override
    public void registerWebSocketHandlers(WebSocketHandlerRegistry registry) {
        registry.addHandler(radioCommSocketHandler, "/socket")
                .setAllowedOriginPatterns("*");
        registry.addHandler(spectrumSocketHandler, "/spectrum")
                .setAllowedOriginPatterns("*");
    }
}
