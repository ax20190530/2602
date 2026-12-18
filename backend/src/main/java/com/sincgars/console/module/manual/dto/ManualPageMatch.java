package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

/** 页级检索命中及用于人工检查的原文片段。 */
@Data
@AllArgsConstructor
public class ManualPageMatch {
    private int pageNumber;
    private int score;
    private String excerpt;
}
