package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

import java.time.LocalDateTime;

/** 前端可见的手册元数据，不包含服务器存储路径。 */
@Data
@AllArgsConstructor
public class ManualDocumentView {
    private Long id;
    private String fileName;
    private int pageCount;
    private String uploadedBy;
    private LocalDateTime createdAt;
}
