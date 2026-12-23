package com.sincgars.console.module.radio.dto;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

/**
 * 前台话音文件下发回执。
 */
@Data
@Schema(description = "前台话音文件下发回执")
public class RadioVoiceFileResult {

    @Schema(description = "是否已下发到电台桥接", example = "true")
    private boolean forwarded;

    @Schema(description = "桥接端保存的文件名", example = "261119_testvoice_bak_ALaw.wav")
    private String fileName;

    @Schema(description = "文件字节数", example = "59506")
    private int bytes;

    @Schema(description = "文件前 100 字节十六进制", example = "52 49 46 46 04 E8 00 00")
    private String first100Hex;

    @Schema(description = "文件前 100 字节可打印 ASCII 预览")
    private String first100Ascii;

    @Schema(description = "C++ 桥接端保存的完整路径")
    private String savedPath;
}
