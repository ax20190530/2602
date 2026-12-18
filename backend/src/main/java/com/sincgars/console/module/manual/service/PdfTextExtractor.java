package com.sincgars.console.module.manual.service;

import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.manual.dto.PdfPageText;
import com.sincgars.console.module.manual.dto.PdfPreview;
import org.apache.pdfbox.Loader;
import org.apache.pdfbox.pdmodel.PDDocument;
import org.apache.pdfbox.text.PDFTextStripper;
import org.springframework.stereotype.Service;
import org.springframework.web.multipart.MultipartFile;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** 逐页提取 PDF 文本并保留来源页码。 */
@Service
public class PdfTextExtractor {

    public PdfPreview preview(MultipartFile file) {
        if (file == null || file.isEmpty()) {
            throw BusinessException.badRequest("请选择非空 PDF 文件");
        }
        if (!file.getOriginalFilename().toLowerCase().endsWith(".pdf")) {
            throw BusinessException.badRequest("当前只支持 PDF 文件");
        }

        try {
            return preview(file.getBytes(), file.getOriginalFilename());
        } catch (IOException ex) {
            throw BusinessException.badRequest("无法读取 PDF，请检查文件是否损坏或加密");
        }
    }

    public PdfPreview preview(byte[] bytes, String fileName) {
        if (bytes == null || bytes.length == 0 || fileName == null || !fileName.toLowerCase().endsWith(".pdf")) {
            throw BusinessException.badRequest("请选择非空 PDF 文件");
        }
        try (PDDocument document = Loader.loadPDF(bytes)) {
            PDFTextStripper stripper = new PDFTextStripper();
            stripper.setSortByPosition(true);
            List<PdfPageText> pages = new ArrayList<>();
            for (int pageNumber = 1; pageNumber <= document.getNumberOfPages(); pageNumber++) {
                stripper.setStartPage(pageNumber);
                stripper.setEndPage(pageNumber);
                pages.add(new PdfPageText(pageNumber, stripper.getText(document).trim()));
            }
            if (pages.stream().allMatch(page -> page.getText().trim().isEmpty())) {
                throw BusinessException.badRequest("PDF 中没有可提取的文字，扫描件暂不支持");
            }
            return new PdfPreview(fileName, document.getNumberOfPages(), Collections.unmodifiableList(pages));
        } catch (IOException ex) {
            throw BusinessException.badRequest("无法读取 PDF，请检查文件是否损坏或加密");
        }
    }
}
