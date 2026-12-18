package com.sincgars.console.module.hopset.service.impl;

import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.hopset.dto.CustomHopsetRequest;
import com.sincgars.console.module.hopset.dto.HopsetChannelView;
import com.sincgars.console.module.hopset.dto.StandardHopsetRequest;
import com.sincgars.console.module.hopset.entity.Hopset;
import com.sincgars.console.module.hopset.entity.HopsetFreq;
import com.sincgars.console.module.hopset.mapper.HopsetFreqMapper;
import com.sincgars.console.module.hopset.mapper.HopsetMapper;
import com.sincgars.console.module.hopset.service.HopsetService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.stream.Collectors;

/**
 * 跳频集管理服务实现。
 */
@Service
public class HopsetServiceImpl implements HopsetService {

    private static final DateTimeFormatter DATE_FORMATTER = DateTimeFormatter.ofPattern("yyyy-MM-dd");
    private static final int CUSTOM_CHANNEL = 7;
    private static final int MAX_FREQ_KHZ = 88000;

    private final HopsetMapper hopsetMapper;
    private final HopsetFreqMapper hopsetFreqMapper;

    public HopsetServiceImpl(HopsetMapper hopsetMapper, HopsetFreqMapper hopsetFreqMapper) {
        this.hopsetMapper = hopsetMapper;
        this.hopsetFreqMapper = hopsetFreqMapper;
    }

    @Override
    public List<HopsetChannelView> listChannels() {
        Map<Integer, Hopset> byChannel = new HashMap<>();
        hopsetMapper.selectList(Wrappers.<Hopset>lambdaQuery().orderByAsc(Hopset::getChannelNo))
                .forEach(item -> {
                    if (item.getChannelNo() != null) {
                        byChannel.putIfAbsent(item.getChannelNo(), item);
                    }
                });

        Hopset custom = byChannel.get(CUSTOM_CHANNEL);
        List<Integer> customFreqs = loadFreqs(custom);

        List<HopsetChannelView> channels = new ArrayList<>(7);
        for (int channel = 1; channel <= 7; channel++) {
            Hopset hopset = byChannel.get(channel);
            channels.add(toView(channel, hopset, channel == CUSTOM_CHANNEL ? customFreqs : Collections.<Integer>emptyList()));
        }
        return channels;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public HopsetChannelView importStandard(int channelNo, StandardHopsetRequest request) {
        if (channelNo < 1 || channelNo > 6) {
            throw BusinessException.badRequest("标准信道仅支持 01-06，自定义信道请使用保存接口");
        }
        Hopset hopset = findFirst(channelNo);
        boolean created = hopset == null;
        if (created) {
            hopset = new Hopset();
            hopset.setChannelNo(channelNo);
        }
        hopset.setName("HOP-" + String.format("%02d", channelNo));
        hopset.setType("standard");
        hopset.setFileName(request.getFileName());
        hopset.setFreqCount(request.getFreqCount() == null ? 0 : Math.max(0, request.getFreqCount()));
        hopset.setStatus("active");
        hopset.setUpdatedAt(LocalDateTime.now());
        if (created) {
            hopsetMapper.insert(hopset);
        } else {
            hopsetMapper.updateById(hopset);
        }
        return toView(channelNo, hopset, Collections.<Integer>emptyList());
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public HopsetChannelView saveCustom(CustomHopsetRequest request) {
        List<Integer> freqs = request.getFreqs() == null ? Collections.<Integer>emptyList() : request.getFreqs().stream()
                .filter(Objects::nonNull)
                .filter(freq -> freq > 0 && freq <= MAX_FREQ_KHZ)
                .distinct()
                .sorted()
                .collect(Collectors.toList());
        if (freqs.isEmpty()) {
            throw BusinessException.badRequest("请至少选择一个有效频点");
        }

        Hopset hopset = findFirst(CUSTOM_CHANNEL);
        boolean created = hopset == null;
        if (created) {
            hopset = new Hopset();
            hopset.setChannelNo(CUSTOM_CHANNEL);
        }
        hopset.setName("HOP-CUSTOM");
        hopset.setType("custom");
        hopset.setFileName(request.getFileName());
        hopset.setFreqCount(freqs.size());
        hopset.setStatus("active");
        hopset.setUpdatedAt(LocalDateTime.now());
        if (created) {
            hopsetMapper.insert(hopset);
        } else {
            hopsetMapper.updateById(hopset);
        }

        hopsetFreqMapper.delete(Wrappers.<HopsetFreq>lambdaQuery()
                .eq(HopsetFreq::getHopsetId, hopset.getId()));
        for (int index = 0; index < freqs.size(); index++) {
            HopsetFreq entity = new HopsetFreq();
            entity.setHopsetId(hopset.getId());
            entity.setFreqKhz(freqs.get(index));
            entity.setSeq(index + 1);
            hopsetFreqMapper.insert(entity);
        }
        return toView(CUSTOM_CHANNEL, hopset, freqs);
    }

    private Hopset findFirst(int channelNo) {
        return hopsetMapper.selectOne(Wrappers.<Hopset>lambdaQuery()
                .eq(Hopset::getChannelNo, channelNo)
                .orderByDesc(Hopset::getUpdatedAt)
                .last("LIMIT 1"));
    }

    private List<Integer> loadFreqs(Hopset hopset) {
        if (hopset == null) {
            return Collections.emptyList();
        }
        return hopsetFreqMapper.selectList(Wrappers.<HopsetFreq>lambdaQuery()
                        .eq(HopsetFreq::getHopsetId, hopset.getId())
                        .orderByAsc(HopsetFreq::getSeq))
                .stream()
                .map(HopsetFreq::getFreqKhz)
                .filter(Objects::nonNull)
                .collect(Collectors.toList());
    }

    private HopsetChannelView toView(int channelNo, Hopset hopset, List<Integer> freqs) {
        boolean custom = channelNo == CUSTOM_CHANNEL;
        HopsetChannelView view = new HopsetChannelView();
        view.setChannelNo(channelNo);
        view.setType(custom ? "custom" : "standard");
        if (hopset == null) {
            view.setName(custom ? "HOP-CUSTOM" : "HOP-" + String.format("%02d", channelNo));
            view.setFileName("");
            view.setFreqCount(freqs.size());
            view.setStatus("empty");
            view.setUpdatedAt("");
            view.setFreqs(freqs);
            return view;
        }
        view.setName(hopset.getName());
        view.setFileName(hopset.getFileName() == null ? "" : hopset.getFileName());
        view.setFreqCount(hopset.getFreqCount() == null ? freqs.size() : hopset.getFreqCount());
        view.setStatus(hopset.getStatus() == null ? "active" : hopset.getStatus());
        view.setUpdatedAt(hopset.getUpdatedAt() == null ? "" : hopset.getUpdatedAt().format(DATE_FORMATTER));
        view.setFreqs(freqs);
        return view;
    }
}
