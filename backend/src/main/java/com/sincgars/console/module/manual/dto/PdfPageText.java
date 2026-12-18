package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

/** 单页 PDF 的提取结果，页码从 1 开始，与 PDF 阅读器一致。 */
@Data
@AllArgsConstructor
public class PdfPageText {
    private int pageNumber;
    private String text;
}
