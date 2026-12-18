package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

import java.util.List;

/** PDF 解析预览，不持久化上传文件。 */
@Data
@AllArgsConstructor
public class PdfPreview {
    private String fileName;
    private int pageCount;
    private List<PdfPageText> pages;
}
