package com.sincgars.console.module.radio.controller;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.sincgars.console.common.api.R;
import com.sincgars.console.common.api.ResultCode;
import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import com.sincgars.console.module.radio.bridge.RadioBridgeProperties;
import com.sincgars.console.module.radio.dto.RadioDataRequest;
import com.sincgars.console.module.radio.dto.RadioDataResult;
import com.sincgars.console.module.radio.dto.RadioVoiceFileRequest;
import com.sincgars.console.module.radio.dto.RadioVoiceFileResult;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.tags.Tag;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.util.StringUtils;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import javax.validation.Valid;
import java.io.IOException;
import java.util.Base64;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * 电台硬件桥接接口：业务数据与话音经 C++ radio_bridge（127.0.0.1:9100）下发 FPGA。
 */
@Tag(name = "电台桥接", description = "业务数据经 C++ 桥接下发电台、查询桥接连接与 FPGA 状态")
@RestController
@RequestMapping("/radio")
public class RadioBridgeController {

    private static final Logger log = LoggerFactory.getLogger(RadioBridgeController.class);

    private final RadioBridgeClient radioBridge;
    private final RadioBridgeProperties properties;
    private final ObjectMapper objectMapper = new ObjectMapper();

    public RadioBridgeController(RadioBridgeClient radioBridge, RadioBridgeProperties properties) {
        this.radioBridge = radioBridge;
        this.properties = properties;
    }

    @Operation(summary = "下发电台业务数据",
            description = "将文本（text/content）或 Base64 二进制负载（payload）经桥接转为 FPGA 发送帧下发")
    @PostMapping("/data")
    public R<RadioDataResult> sendData(@Valid @RequestBody RadioDataRequest request) {
        String payload = StringUtils.hasText(request.getPayload()) ? request.getPayload().trim() : null;
        String text = StringUtils.hasText(request.getText()) ? request.getText() : request.getContent();
        if (payload == null && !StringUtils.hasText(text)) {
            return R.fail(ResultCode.BAD_REQUEST, "text/content 与 payload 至少提供一个");
        }
        if (payload != null) {
            try {
                Base64.getDecoder().decode(payload);
            } catch (IllegalArgumentException ex) {
                return R.fail(ResultCode.BAD_REQUEST, "payload 不是合法的 Base64 字符串");
            }
        }
        try {
            JsonNode response = radioBridge.sendData(text, payload);
            RadioDataResult result = new RadioDataResult();
            result.setForwarded(true);
            result.setBytes(response.path("bytes").asInt(0));
            result.setFrames(response.path("frames").asInt(0));
            return R.ok(result);
        } catch (IOException ex) {
            log.warn("电台数据下发失败: {}", ex.getMessage());
            return R.fail(ResultCode.SERVER_ERROR, "电台数据下发失败：" + ex.getMessage());
        }
    }

    @Operation(summary = "上传前台话音文件到桥接",
            description = "把前台选择的话音文件（Base64）转发给 C++ 桥接，桥接端打印前 100 字节并按原格式保存")
    @PostMapping("/voice-file")
    public R<RadioVoiceFileResult> sendVoiceFile(@Valid @RequestBody RadioVoiceFileRequest request) {
        String payload = request.getPayload().trim();
        byte[] bytes;
        try {
            bytes = Base64.getDecoder().decode(payload);
        } catch (IllegalArgumentException ex) {
            return R.fail(ResultCode.BAD_REQUEST, "payload 不是合法的 Base64 字符串");
        }
        if (bytes.length == 0) {
            return R.fail(ResultCode.BAD_REQUEST, "话音文件内容为空");
        }
        try {
            JsonNode response = radioBridge.sendVoiceFile(request.getFileName().trim(), payload);
            RadioVoiceFileResult result = new RadioVoiceFileResult();
            result.setForwarded(true);
            result.setFileName(response.path("fileName").asText(request.getFileName().trim()));
            result.setBytes(response.path("bytes").asInt(bytes.length));
            result.setFirst100Hex(response.path("first100Hex").asText(""));
            result.setFirst100Ascii(response.path("first100Ascii").asText(""));
            result.setSavedPath(response.path("savedPath").asText(""));
            return R.ok(result);
        } catch (IOException ex) {
            log.warn("电台话音文件下发失败: {}", ex.getMessage());
            return R.fail(ResultCode.SERVER_ERROR, "电台话音文件下发失败：" + ex.getMessage());
        }
    }

    @Operation(summary = "查询电台桥接状态",
            description = "返回桥接开关、TCP 连接状态以及桥接端上报的 FPGA 连接、编解码器与话音会话状态")
    @GetMapping("/status")
    public R<Map<String, Object>> status() {
        Map<String, Object> data = new LinkedHashMap<>();
        data.put("enabled", radioBridge.isEnabled());
        data.put("connected", radioBridge.isConnected());
        data.put("host", properties.getHost());
        data.put("port", properties.getPort());
        if (radioBridge.isEnabled()) {
            try {
                JsonNode response = radioBridge.queryStatus();
                JsonNode payload = response.path("payload");
                data.put("bridge", payload.isMissingNode() || payload.isNull()
                        ? null : objectMapper.convertValue(payload, Map.class));
            } catch (IOException ex) {
                data.put("bridge", null);
                data.put("error", ex.getMessage());
            }
        }
        return R.ok(data);
    }
}
