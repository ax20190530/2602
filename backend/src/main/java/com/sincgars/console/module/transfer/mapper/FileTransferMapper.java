package com.sincgars.console.module.transfer.mapper;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.sincgars.console.module.transfer.entity.FileTransfer;
import org.apache.ibatis.annotations.Mapper;

/**
 * 文件传输 Mapper。
 */
@Mapper
public interface FileTransferMapper extends BaseMapper<FileTransfer> {
}
