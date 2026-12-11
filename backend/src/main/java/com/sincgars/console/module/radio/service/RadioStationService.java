package com.sincgars.console.module.radio.service;

import com.baomidou.mybatisplus.extension.service.IService;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.module.radio.dto.RadioQuery;
import com.sincgars.console.module.radio.dto.RadioSaveRequest;
import com.sincgars.console.module.radio.entity.RadioStation;

import java.util.List;

/**
 * 电台台站服务。
 */
public interface RadioStationService extends IService<RadioStation> {

    PageResult<RadioStation> pageRadios(RadioQuery query);

    List<RadioStation> listAll();

    List<RadioStation> listOnline();

    RadioStation getByIdOrThrow(Long id);

    RadioStation createRadio(RadioSaveRequest request);

    RadioStation updateRadio(Long id, RadioSaveRequest request);

    void deleteRadio(Long id);
}
