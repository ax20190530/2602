package com.sincgars.console.module.manual.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.manual.dto.PdfPreview;
import com.sincgars.console.module.manual.dto.ManualVisionAnswer;
import com.sincgars.console.module.manual.dto.ManualPageMatch;
import com.sincgars.console.module.manual.dto.ManualSearchResult;
import com.sincgars.console.module.manual.dto.ManualDocumentView;
import com.sincgars.console.module.manual.service.ManualDocumentService;
import com.sincgars.console.module.manual.service.DeepSeekVisionService;
import com.sincgars.console.module.manual.service.ManualPageRetriever;
import com.sincgars.console.module.manual.service.PdfPageRenderer;
import com.sincgars.console.module.manual.service.PdfTextExtractor;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.tags.Tag;
import org.springframework.http.MediaType;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.RequestPart;
import org.springframework.web.bind.annotation.RestController;
import org.springframework.web.multipart.MultipartFile;

import java.util.List;

/** 手册处理接口。 */
@Tag(name = "AI 手册问答", description = "手册文件解析与问答")
@RestController
@RequestMapping("/manuals")
public class ManualController {

    private final PdfTextExtractor pdfTextExtractor;
    private final PdfPageRenderer pdfPageRenderer;
    private final DeepSeekVisionService deepSeekVisionService;
    private final ManualPageRetriever manualPageRetriever;
    private final ManualDocumentService manualDocumentService;

    public ManualController(PdfTextExtractor pdfTextExtractor, PdfPageRenderer pdfPageRenderer,
                            DeepSeekVisionService deepSeekVisionService,
                            ManualPageRetriever manualPageRetriever,
                            ManualDocumentService manualDocumentService) {
        this.pdfTextExtractor = pdfTextExtractor;
        this.pdfPageRenderer = pdfPageRenderer;
        this.deepSeekVisionService = deepSeekVisionService;
        this.manualPageRetriever = manualPageRetriever;
        this.manualDocumentService = manualDocumentService;
    }

    @Operation(summary = "上传并保存设备手册", description = "保存文字型 PDF 到后端持久目录并登记元数据")
    @PostMapping(consumes = MediaType.MULTIPART_FORM_DATA_VALUE)
    public R<ManualDocumentView> upload(@RequestPart("file") MultipartFile file) {
        return R.ok(manualDocumentService.upload(file));
    }

    @Operation(summary = "查询已保存手册")
    @GetMapping
    public R<List<ManualDocumentView>> list() {
        return R.ok(manualDocumentService.list());
    }

    @Operation(summary = "检索已保存手册")
    @PostMapping("/{id}/retrieve")
    public R<ManualSearchResult> retrieveSaved(
            @PathVariable Long id,
            @RequestParam("question") String question) {
        return R.ok(manualDocumentService.search(id, question));
    }

    @Operation(summary = "自动检索并提问已保存手册")
    @PostMapping("/{id}/ask")
    public R<ManualVisionAnswer> askSaved(
            @PathVariable Long id,
            @RequestParam("question") String question) {
        return R.ok(manualDocumentService.ask(id, question));
    }

    @Operation(summary = "预览 PDF 文字提取结果", description = "按页返回提取文本和原始 PDF 页码，不保存上传文件")
    @PostMapping("/preview")
    public R<PdfPreview> preview(@RequestPart("file") MultipartFile file) {
        return R.ok(pdfTextExtractor.preview(file));
    }

    @Operation(summary = "预览 PDF 页面图像", description = "按指定页码将 PDF 页面渲染为 PNG，不保存上传文件")
    @PostMapping(value = "/preview/page-image", produces = MediaType.IMAGE_PNG_VALUE)
    public ResponseEntity<byte[]> renderPage(
            @RequestPart("file") MultipartFile file,
            @RequestParam("pageNumber") int pageNumber) {
        return ResponseEntity.ok()
                .contentType(MediaType.IMAGE_PNG)
                .body(pdfPageRenderer.render(file, pageNumber));
    }

    @Operation(summary = "单页视觉问答试验", description = "将指定 PDF 页图像和提取文字发送到 DeepSeek 视觉模型，不保存上传文件")
    @PostMapping("/preview/ask")
    public R<ManualVisionAnswer> askPage(
            @RequestPart("file") MultipartFile file,
            @RequestParam("pageNumber") int pageNumber,
            @RequestParam("question") String question) {
        return R.ok(deepSeekVisionService.answer(file, pageNumber, question));
    }

    @Operation(summary = "检索手册相关页", description = "返回页级匹配分数和原文片段，用于检查检索过程")
    @PostMapping("/preview/retrieve")
    public R<ManualSearchResult> retrieve(
            @RequestPart("file") MultipartFile file,
            @RequestParam("question") String question) {
        return R.ok(manualPageRetriever.search(file, question));
    }

    @Operation(summary = "自动检索并视觉问答", description = "检索最多 5 个候选页，再将页图像和文字发送给 DeepSeek 比较")
    @PostMapping("/preview/ask-auto")
    public R<ManualVisionAnswer> askAutomatically(
            @RequestPart("file") MultipartFile file,
            @RequestParam("question") String question) {
        ManualSearchResult result = manualPageRetriever.search(file, question);
        if (result.getMatches().isEmpty()) {
            return R.ok(new ManualVisionAnswer("资料不足，手册中没有找到相关内容。", false, 0));
        }
        List<Integer> candidatePages = result.getMatches().stream()
                .map(ManualPageMatch::getPageNumber)
                .collect(java.util.stream.Collectors.toList());
        return R.ok(deepSeekVisionService.answer(file, candidatePages, question));
    }
}
