package com.sincgars.console.module.manual.dto;

import lombok.AllArgsConstructor;
import lombok.Data;

import java.util.List;

/** 手册检索诊断结果。 */
@Data
@AllArgsConstructor
public class ManualSearchResult {
    private String question;
    private List<ManualPageMatch> matches;
}
