package com.sincgars.console.module.radio.controller;

import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.api.R;
import com.sincgars.console.common.validation.ValidGroups;
import com.sincgars.console.module.radio.dto.RadioQuery;
import com.sincgars.console.module.radio.dto.RadioSaveRequest;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.service.RadioStationService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import jakarta.validation.Valid;
import org.springframework.validation.annotation.Validated;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.util.List;

/**
 * 电台台站接口。
 */
@Tag(name = "电台管理", description = "电台台站的分页查询、明细维护与在线状态查询")
@RestController
@RequestMapping("/radios")
public class RadioStationController {

    private final RadioStationService radioStationService;

    public RadioStationController(RadioStationService radioStationService) {
        this.radioStationService = radioStationService;
    }

    @Operation(summary = "分页查询电台", description = "按状态、网络编号与关键字分页检索电台台站")
    @GetMapping
    public R<PageResult<RadioStation>> page(@Valid RadioQuery query) {
        return R.ok(radioStationService.pageRadios(query));
    }

    @Operation(summary = "查询全部电台", description = "返回不分页的电台台站列表，供下拉选择使用")
    @GetMapping("/list")
    public R<List<RadioStation>> list() {
        return R.ok(radioStationService.listAll());
    }

    @Operation(summary = "查询在线电台", description = "仅返回状态为在线的电台台站")
    @GetMapping("/online")
    public R<List<RadioStation>> online() {
        return R.ok(radioStationService.listOnline());
    }

    @Operation(summary = "获取电台详情", description = "根据主键查询单个电台台站信息")
    @GetMapping("/{id}")
    public R<RadioStation> detail(@Parameter(description = "电台主键 ID") @PathVariable Long id) {
        return R.ok(radioStationService.getByIdOrThrow(id));
    }

    @Operation(summary = "新增电台", description = "创建一台电台台站记录")
    @PostMapping
    public R<RadioStation> create(@Validated(ValidGroups.Create.class) @RequestBody RadioSaveRequest request) {
        return R.ok(radioStationService.createRadio(request));
    }

    @Operation(summary = "修改电台", description = "根据主键更新电台台站信息")
    @PutMapping("/{id}")
    public R<RadioStation> update(@Parameter(description = "电台主键 ID") @PathVariable Long id,
                                  @Validated(ValidGroups.Update.class) @RequestBody RadioSaveRequest request) {
        return R.ok(radioStationService.updateRadio(id, request));
    }

    @Operation(summary = "删除电台", description = "根据主键逻辑删除电台台站")
    @DeleteMapping("/{id}")
    public R<Void> delete(@Parameter(description = "电台主键 ID") @PathVariable Long id) {
        radioStationService.deleteRadio(id);
        return R.ok();
    }
}
