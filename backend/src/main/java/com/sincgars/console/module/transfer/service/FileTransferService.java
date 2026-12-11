package com.sincgars.console.module.transfer.service;

import com.baomidou.mybatisplus.extension.service.IService;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.module.transfer.dto.TransferQuery;
import com.sincgars.console.module.transfer.entity.FileTransfer;

/**
 * 文件传输服务。
 */
public interface FileTransferService extends IService<FileTransfer> {

    PageResult<FileTransfer> pageTransfers(TransferQuery query);

    FileTransfer getByIdOrThrow(Long id);
}
