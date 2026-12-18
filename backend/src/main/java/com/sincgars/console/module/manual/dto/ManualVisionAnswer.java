package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

/** 单页视觉问答结果，页码由服务端固定为实际输入页。 */
@Data
@AllArgsConstructor
public class ManualVisionAnswer {
    private String answer;
    private boolean sufficient;
    private int pageNumber;
}
