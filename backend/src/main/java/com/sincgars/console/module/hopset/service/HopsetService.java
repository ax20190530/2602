package com.sincgars.console.module.hopset.service;

import com.sincgars.console.module.hopset.dto.CustomHopsetRequest;
import com.sincgars.console.module.hopset.dto.HopsetChannelView;
import com.sincgars.console.module.hopset.dto.StandardHopsetRequest;

import java.util.List;

/**
 * 跳频集管理服务（仅元数据与自定义频点）。
 */
public interface HopsetService {

    /** 列出信道 01-07 的跳频集状态 */
    List<HopsetChannelView> listChannels();

    /** 导入标准信道 01-06 的加密跳频集文件（只登记文件名） */
    HopsetChannelView importStandard(int channelNo, StandardHopsetRequest request);

    /** 保存信道 07 自定义频点 */
    HopsetChannelView saveCustom(CustomHopsetRequest request);
}
