package com.sincgars.console.module.manual.entity;

import com.baomidou.mybatisplus.annotation.TableName;
import com.sincgars.console.common.entity.BaseEntity;
import lombok.Data;
import lombok.EqualsAndHashCode;

/** 已持久化的设备手册元数据。 */
@Data
@EqualsAndHashCode(callSuper = true)
@TableName("manual_document")
public class ManualDocument extends BaseEntity {
    private String originalName;
    private String storedName;
    private String storagePath;
    private Integer pageCount;
    private String uploadedBy;
}
