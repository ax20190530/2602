package com.sincgars.console.module.transfer.service.impl;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.util.PageUtils;
import com.sincgars.console.module.transfer.dto.TransferQuery;
import com.sincgars.console.module.transfer.entity.FileTransfer;
import com.sincgars.console.module.transfer.mapper.FileTransferMapper;
import com.sincgars.console.module.transfer.service.FileTransferService;
import org.springframework.stereotype.Service;
import org.springframework.util.StringUtils;

/**
 * 文件传输服务实现。
 */
@Service
public class FileTransferServiceImpl extends ServiceImpl<FileTransferMapper, FileTransfer>
        implements FileTransferService {

    @Override
    public PageResult<FileTransfer> pageTransfers(TransferQuery query) {
        LambdaQueryWrapper<FileTransfer> wrapper = Wrappers.lambdaQuery();
        if (StringUtils.hasText(query.getKeyword())) {
            String keyword = query.getKeyword().trim();
            wrapper.and(w -> w.like(FileTransfer::getTransferNo, keyword)
                    .or().like(FileTransfer::getFileName, keyword));
        }
        wrapper.eq(StringUtils.hasText(query.getState()), FileTransfer::getState, query.getState())
                .eq(StringUtils.hasText(query.getDirection()), FileTransfer::getDirection, query.getDirection())
                .eq(StringUtils.hasText(query.getMode()), FileTransfer::getMode, query.getMode())
                .orderByDesc(FileTransfer::getCreatedAt);

        Page<FileTransfer> page = this.page(query.toPage(), wrapper);
        return PageUtils.toPageResult(page);
    }

    @Override
    public FileTransfer getByIdOrThrow(Long id) {
        FileTransfer transfer = getById(id);
        if (transfer == null) {
            throw BusinessException.notFound("传输记录不存在");
        }
        return transfer;
    }
}
