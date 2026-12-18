package com.sincgars.console.module.manual.service;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.manual.dto.ManualDocumentView;
import com.sincgars.console.module.manual.dto.ManualSearchResult;
import com.sincgars.console.module.manual.dto.ManualVisionAnswer;
import com.sincgars.console.module.manual.dto.PdfPreview;
import com.sincgars.console.module.manual.entity.ManualDocument;
import com.sincgars.console.module.manual.mapper.ManualDocumentMapper;
import com.sincgars.console.security.LoginUser;
import com.sincgars.console.security.UserContext;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Service;
import org.springframework.web.multipart.MultipartFile;

import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.nio.file.StandardCopyOption;
import java.util.List;
import java.util.UUID;
import java.util.stream.Collectors;

/** 持久化手册并支持反复检索提问。 */
@Service
public class ManualDocumentService {

    private final ManualDocumentMapper mapper;
    private final PdfTextExtractor extractor;
    private final ManualPageRetriever retriever;
    private final DeepSeekVisionService visionService;
    private final Path storageDirectory;

    public ManualDocumentService(
            ManualDocumentMapper mapper,
            PdfTextExtractor extractor,
            ManualPageRetriever retriever,
            DeepSeekVisionService visionService,
            @Value("${manual.storage-dir:./data/manuals}") String storageDirectory) {
        this.mapper = mapper;
        this.extractor = extractor;
        this.retriever = retriever;
        this.visionService = visionService;
        this.storageDirectory = Paths.get(storageDirectory).toAbsolutePath().normalize();
    }

    public ManualDocumentView upload(MultipartFile file) {
        PdfPreview preview = extractor.preview(file);
        String storedName = UUID.randomUUID() + ".pdf";
        Path target = storageDirectory.resolve(storedName).normalize();
        if (!target.startsWith(storageDirectory)) {
            throw BusinessException.badRequest("无效的文件名");
        }
        try {
            Files.createDirectories(storageDirectory);
            Path temporary = Files.createTempFile(storageDirectory, "manual-", ".upload");
            try {
                try (InputStream input = file.getInputStream()) {
                    Files.copy(input, temporary, StandardCopyOption.REPLACE_EXISTING);
                }
                try {
                    Files.move(temporary, target, StandardCopyOption.ATOMIC_MOVE);
                } catch (java.nio.file.AtomicMoveNotSupportedException ex) {
                    Files.move(temporary, target, StandardCopyOption.REPLACE_EXISTING);
                }
            } finally {
                Files.deleteIfExists(temporary);
            }
        } catch (IOException ex) {
            throw new BusinessException(50001, "保存手册文件失败");
        }

        LoginUser user = UserContext.get();
        ManualDocument document = new ManualDocument();
        document.setOriginalName(file.getOriginalFilename());
        document.setStoredName(storedName);
        document.setStoragePath(target.toString());
        document.setPageCount(preview.getPageCount());
        document.setUploadedBy(user == null ? "unknown" : user.getUsername());
        try {
            mapper.insert(document);
        } catch (RuntimeException ex) {
            try {
                Files.deleteIfExists(target);
            } catch (IOException ignored) {
                // Keep the original database error. The UUID file can be identified for cleanup.
            }
            throw ex;
        }
        return view(document);
    }

    public List<ManualDocumentView> list() {
        return mapper.selectList(Wrappers.<ManualDocument>lambdaQuery()
                        .orderByDesc(ManualDocument::getCreatedAt))
                .stream().map(this::view).collect(Collectors.toList());
    }

    public ManualSearchResult search(Long id, String question) {
        ManualDocument document = find(id);
        return retriever.search(readFile(document), document.getOriginalName(), question);
    }

    public ManualVisionAnswer ask(Long id, String question) {
        ManualDocument document = find(id);
        byte[] pdfBytes = readFile(document);
        ManualSearchResult result = retriever.search(pdfBytes, document.getOriginalName(), question);
        if (result.getMatches().isEmpty()) {
            return new ManualVisionAnswer("资料不足，手册中没有找到相关内容。", false, 0);
        }
        List<Integer> candidatePages = result.getMatches().stream()
                .map(match -> match.getPageNumber())
                .collect(Collectors.toList());
        return visionService.answer(pdfBytes, document.getOriginalName(), candidatePages, question);
    }

    private ManualDocument find(Long id) {
        ManualDocument document = mapper.selectById(id);
        if (document == null) {
            throw BusinessException.notFound("手册不存在");
        }
        return document;
    }

    private byte[] readFile(ManualDocument document) {
        Path path = Paths.get(document.getStoragePath()).toAbsolutePath().normalize();
        if (!path.startsWith(storageDirectory) || !Files.isRegularFile(path)) {
            throw BusinessException.notFound("手册文件不存在，请重新上传");
        }
        try {
            return Files.readAllBytes(path);
        } catch (IOException ex) {
            throw new BusinessException(50001, "读取手册文件失败");
        }
    }

    private ManualDocumentView view(ManualDocument document) {
        return new ManualDocumentView(document.getId(), document.getOriginalName(), document.getPageCount(),
                document.getUploadedBy(), document.getCreatedAt());
    }
}
