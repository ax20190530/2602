package com.sincgars.console.module.radio.service.impl;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.util.PageUtils;
import com.sincgars.console.module.radio.dto.RadioQuery;
import com.sincgars.console.module.radio.dto.RadioSaveRequest;
import com.sincgars.console.module.radio.entity.RadioStation;
import com.sincgars.console.module.radio.mapper.RadioStationMapper;
import com.sincgars.console.module.radio.service.RadioStationService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.util.StringUtils;

import java.util.List;

/**
 * 电台台站服务实现。
 */
@Service
public class RadioStationServiceImpl extends ServiceImpl<RadioStationMapper, RadioStation>
        implements RadioStationService {

    @Override
    public PageResult<RadioStation> pageRadios(RadioQuery query) {
        LambdaQueryWrapper<RadioStation> wrapper = Wrappers.lambdaQuery();
        if (StringUtils.hasText(query.getKeyword())) {
            String keyword = query.getKeyword().trim();
            wrapper.and(w -> w.like(RadioStation::getCode, keyword)
                    .or().like(RadioStation::getName, keyword)
                    .or().like(RadioStation::getModel, keyword));
        }
        wrapper.eq(StringUtils.hasText(query.getStatus()), RadioStation::getStatus, query.getStatus())
                .eq(StringUtils.hasText(query.getNetworkId()), RadioStation::getNetworkId, query.getNetworkId())
                .orderByAsc(RadioStation::getCode);

        Page<RadioStation> page = this.page(query.toPage(), wrapper);
        return PageUtils.toPageResult(page);
    }

    @Override
    public List<RadioStation> listAll() {
        return lambdaQuery().orderByAsc(RadioStation::getCode).list();
    }

    @Override
    public List<RadioStation> listOnline() {
        return lambdaQuery().eq(RadioStation::getStatus, "online").orderByAsc(RadioStation::getCode).list();
    }

    @Override
    public RadioStation getByIdOrThrow(Long id) {
        RadioStation radio = getById(id);
        if (radio == null) {
            throw BusinessException.notFound("电台不存在");
        }
        return radio;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public RadioStation createRadio(RadioSaveRequest request) {
        String code = request.getCode().trim();
        if (lambdaQuery().eq(RadioStation::getCode, code).count() > 0) {
            throw BusinessException.conflict("电台编号已存在");
        }
        RadioStation radio = new RadioStation();
        radio.setCode(code);
        applyFields(radio, request);
        save(radio);
        return radio;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public RadioStation updateRadio(Long id, RadioSaveRequest request) {
        RadioStation radio = getByIdOrThrow(id);
        String code = request.getCode().trim();
        if (!code.equals(radio.getCode()) && lambdaQuery().eq(RadioStation::getCode, code).count() > 0) {
            throw BusinessException.conflict("电台编号已存在");
        }
        radio.setCode(code);
        applyFields(radio, request);
        updateById(radio);
        return radio;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void deleteRadio(Long id) {
        getByIdOrThrow(id);
        removeById(id);
    }

    private void applyFields(RadioStation radio, RadioSaveRequest request) {
        radio.setName(request.getName());
        radio.setModel(request.getModel());
        radio.setStatus(StringUtils.hasText(request.getStatus()) ? request.getStatus() : "offline");
        radio.setIp(request.getIp());
        radio.setNetworkId(request.getNetworkId());
        radio.setNodeId(request.getNodeId());
        radio.setFreqBand(request.getBand());
        radio.setFreq(request.getFreq());
        radio.setRate(request.getRate());
        radio.setModulation(request.getModulation());
        radio.setHopset(request.getHopset());
        radio.setBer(request.getBer());
        radio.setKeyMode(request.getKeyMode());
        radio.setSignal(request.getSignal() == null ? 0 : request.getSignal());
        radio.setLongitude(request.getLongitude());
        radio.setLatitude(request.getLatitude());
        radio.setLastOnlineAt(request.getLastOnlineAt());
        radio.setContent(request.getContent());
    }
}
