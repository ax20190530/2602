package com.sincgars.console.module.hopset.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.module.hopset.dto.CustomHopsetRequest;
import com.sincgars.console.module.hopset.dto.HopsetChannelView;
import com.sincgars.console.module.hopset.dto.StandardHopsetRequest;
import com.sincgars.console.module.hopset.service.HopsetService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import jakarta.validation.Valid;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.util.List;

/**
 * 跳频集管理接口。
 */
@Tag(name = "跳频集管理", description = "标准信道与自定义信道跳频集的查询、导入与保存")
@RestController
@RequestMapping("/hopsets")
public class HopsetController {

    private final HopsetService hopsetService;

    public HopsetController(HopsetService hopsetService) {
        this.hopsetService = hopsetService;
    }

    /** 信道 01-07 跳频集状态 */
    @Operation(summary = "查询跳频集信道列表", description = "返回信道 01-07 的跳频集状态与频点数量")
    @GetMapping("/channels")
    public R<List<HopsetChannelView>> channels() {
        return R.ok(hopsetService.listChannels());
    }

    /** 导入标准信道 01-06 加密跳频集文件（只记录元数据） */
    @Operation(summary = "导入标准信道跳频集", description = "导入标准信道 01-06 的加密跳频集文件，仅登记文件元数据")
    @PostMapping("/standard/{channelNo}")
    public R<HopsetChannelView> importStandard(
            @Parameter(description = "信道号，取值为 1-6") @PathVariable int channelNo,
            @Valid @RequestBody StandardHopsetRequest request) {
        return R.ok(hopsetService.importStandard(channelNo, request));
    }

    /** 保存信道 07 自定义跳频集 */
    @Operation(summary = "保存自定义跳频集", description = "保存信道 07 的自定义跳频集及其频点明细")
    @PutMapping("/custom")
    public R<HopsetChannelView> saveCustom(@Valid @RequestBody CustomHopsetRequest request) {
        return R.ok(hopsetService.saveCustom(request));
    }
}
