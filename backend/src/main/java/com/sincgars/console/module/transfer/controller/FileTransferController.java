package com.sincgars.console.module.transfer.controller;

import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.api.R;
import com.sincgars.console.module.transfer.dto.TransferQuery;
import com.sincgars.console.module.transfer.entity.FileTransfer;
import com.sincgars.console.module.transfer.service.FileTransferService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import jakarta.validation.Valid;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * 文件传输记录接口。
 */
@Tag(name = "文件传输", description = "文件传输记录的分页查询与明细查看")
@RestController
@RequestMapping("/file-transfers")
public class FileTransferController {

    private final FileTransferService fileTransferService;

    public FileTransferController(FileTransferService fileTransferService) {
        this.fileTransferService = fileTransferService;
    }

    @Operation(summary = "分页查询文件传输记录", description = "按传输状态、方向、模式与关键字分页检索文件传输记录")
    @GetMapping
    public R<PageResult<FileTransfer>> page(@Valid TransferQuery query) {
        return R.ok(fileTransferService.pageTransfers(query));
    }

    @Operation(summary = "获取文件传输详情", description = "根据主键查询单条文件传输记录")
    @GetMapping("/{id}")
    public R<FileTransfer> detail(@Parameter(description = "文件传输记录主键 ID") @PathVariable Long id) {
        return R.ok(fileTransferService.getByIdOrThrow(id));
    }
}
