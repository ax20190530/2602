package com.sincgars.console.module.manual.service;

import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.manual.dto.ManualPageMatch;
import com.sincgars.console.module.manual.dto.ManualSearchResult;
import com.sincgars.console.module.manual.dto.PdfPageText;
import com.sincgars.console.module.manual.dto.PdfPreview;
import org.springframework.stereotype.Service;
import org.springframework.web.multipart.MultipartFile;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.regex.Pattern;
import java.util.stream.Collectors;

/** 使用可检查的字符二元组进行首版页级检索。 */
@Service
public class ManualPageRetriever {

    private static final Pattern NON_WORD = Pattern.compile("[\\p{Punct}\\p{IsPunctuation}\\s]");
    private static final int MAX_MATCHES = 5;
    private static final int EXCERPT_LENGTH = 240;

    private final PdfTextExtractor extractor;

    public ManualPageRetriever(PdfTextExtractor extractor) {
        this.extractor = extractor;
    }

    public ManualSearchResult search(MultipartFile file, String question) {
        try {
            return search(file.getBytes(), file.getOriginalFilename(), question);
        } catch (java.io.IOException ex) {
            throw BusinessException.badRequest("无法读取 PDF 文件");
        }
    }

    public ManualSearchResult search(byte[] pdfBytes, String fileName, String question) {
        if (question == null || question.trim().isEmpty() || question.length() > 1000) {
            throw BusinessException.badRequest("问题不能为空且不能超过 1000 个字符");
        }
        Set<String> queryPairs = characterPairs(question);
        if (queryPairs.isEmpty()) {
            throw BusinessException.badRequest("问题太短，无法检索");
        }

        PdfPreview preview = extractor.preview(pdfBytes, fileName);
        List<ManualPageMatch> matches = new ArrayList<>();
        for (PdfPageText page : preview.getPages()) {
            String normalizedText = normalize(page.getText());
            int score = (int) queryPairs.stream().filter(normalizedText::contains).count();
            score += phraseScore(normalize(question), normalizedText);
            if (score > 0) {
                int start = findExcerptStart(page.getText(), question);
                String excerpt = page.getText().substring(start, Math.min(page.getText().length(), start + EXCERPT_LENGTH));
                matches.add(new ManualPageMatch(page.getPageNumber(), score, excerpt));
            }
        }
        matches.sort(Comparator.comparingInt(ManualPageMatch::getScore).reversed());
        return new ManualSearchResult(question, matches.stream().limit(MAX_MATCHES).collect(Collectors.toList()));
    }

    private Set<String> characterPairs(String value) {
        String normalized = normalize(value);
        Set<String> pairs = new LinkedHashSet<>();
        for (int index = 0; index + 1 < normalized.length(); index++) {
            pairs.add(normalized.substring(index, index + 2));
        }
        return pairs;
    }

    private int phraseScore(String normalizedQuestion, String normalizedText) {
        int score = 0;
        for (int length = 3; length <= 6; length++) {
            for (int index = 0; index + length <= normalizedQuestion.length(); index++) {
                String phrase = normalizedQuestion.substring(index, index + length);
                if (normalizedText.contains(phrase)) {
                    score += length * length;
                }
            }
        }
        return score;
    }

    private String normalize(String value) {
        return NON_WORD.matcher(value).replaceAll("").toLowerCase();
    }

    private int findExcerptStart(String text, String question) {
        String normalizedQuestion = normalize(question);
        for (int index = 0; index + 1 < normalizedQuestion.length(); index++) {
            String pair = normalizedQuestion.substring(index, index + 2);
            int textIndex = text.indexOf(pair);
            if (textIndex >= 0) {
                return Math.max(0, textIndex - 40);
            }
        }
        return 0;
    }
}
