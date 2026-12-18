package com.sincgars.console.module.manual.service;

import com.sincgars.console.common.exception.BusinessException;
import org.apache.pdfbox.Loader;
import org.apache.pdfbox.pdmodel.PDDocument;
import org.apache.pdfbox.rendering.ImageType;
import org.apache.pdfbox.rendering.PDFRenderer;
import org.springframework.stereotype.Service;
import org.springframework.web.multipart.MultipartFile;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.ByteArrayOutputStream;
import java.io.IOException;

/** 将单个 PDF 页面渲染为 PNG，供人工预览或视觉模型分析。 */
@Service
public class PdfPageRenderer {

    public byte[] render(MultipartFile file, int pageNumber) {
        if (file == null || file.isEmpty()) {
            throw BusinessException.badRequest("请选择非空 PDF 文件");
        }
        if (pageNumber < 1) {
            throw BusinessException.badRequest("页码必须从 1 开始");
        }
        String fileName = file.getOriginalFilename();
        if (fileName == null || !fileName.toLowerCase().endsWith(".pdf")) {
            throw BusinessException.badRequest("当前只支持 PDF 文件");
        }

        try {
            return render(file.getBytes(), pageNumber);
        } catch (IOException ex) {
            throw BusinessException.badRequest("无法读取 PDF，请检查文件是否损坏或加密");
        }
    }

    public byte[] render(byte[] bytes, int pageNumber) {
        if (bytes == null || bytes.length == 0 || pageNumber < 1) {
            throw BusinessException.badRequest("PDF 文件不能为空，且页码必须从 1 开始");
        }
        try (PDDocument document = Loader.loadPDF(bytes)) {
            if (pageNumber > document.getNumberOfPages()) {
                throw BusinessException.badRequest("请求页码超出 PDF 总页数");
            }
            BufferedImage image = new PDFRenderer(document).renderImageWithDPI(pageNumber - 1, 144, ImageType.RGB);
            try (ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                ImageIO.write(image, "png", output);
                return output.toByteArray();
            }
        } catch (IOException ex) {
            throw BusinessException.badRequest("无法读取 PDF，请检查文件是否损坏或加密");
        }
    }
}
