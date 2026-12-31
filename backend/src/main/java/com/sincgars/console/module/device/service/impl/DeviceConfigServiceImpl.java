package com.sincgars.console.module.device.service.impl;

import com.sincgars.console.module.device.dto.NetworkConfigRequest;
import com.sincgars.console.module.device.dto.WorkConfigRequest;
import com.sincgars.console.module.device.entity.NetworkConfig;
import com.sincgars.console.module.device.RadioConfigCodes;
import com.sincgars.console.module.device.entity.WorkConfig;
import com.sincgars.console.module.device.mapper.NetworkConfigMapper;
import com.sincgars.console.module.device.mapper.WorkConfigMapper;
import com.sincgars.console.module.device.service.DeviceConfigService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

/**
 * 电台设备配置服务实现：工作配置与网络配置均为单行记录，固定主键为 1。
 */
@Service
public class DeviceConfigServiceImpl implements DeviceConfigService {

    private static final Long CONFIG_ID = 1L;

    private final WorkConfigMapper workConfigMapper;
    private final NetworkConfigMapper networkConfigMapper;

    public DeviceConfigServiceImpl(WorkConfigMapper workConfigMapper, NetworkConfigMapper networkConfigMapper) {
        this.workConfigMapper = workConfigMapper;
        this.networkConfigMapper = networkConfigMapper;
    }

    @Override
    public WorkConfig getWorkConfig() {
        WorkConfig config = workConfigMapper.selectById(CONFIG_ID);
        if (config == null) {
            config = new WorkConfig();
            config.setId(CONFIG_ID);
            config.setNetworkId("0");
            config.setWaveform("数据模式-定频-密文");
            config.setMessageMode("voice");
            config.setRateBps(16000);
            config.setRadioVersion("domestic");
            config.setFskDeviationKhz(5);
            config.setJoinMode("in_network");
            config.setChannel(1);
            workConfigMapper.insert(config);
        }
        return config;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public WorkConfig updateWorkConfig(WorkConfigRequest request) {
        WorkConfig config = workConfigMapper.selectById(CONFIG_ID);
        boolean insert = config == null;
        if (insert) {
            config = new WorkConfig();
            config.setId(CONFIG_ID);
        }
        if (request.getNetworkId() != null) config.setNetworkId(request.getNetworkId());
        else if (insert) config.setNetworkId("0");
        config.setWaveform(request.getWaveform());
        config.setMessageMode(request.getMessageMode());
        config.setRateBps(request.getRateBps());
        config.setRadioVersion(request.getRadioVersion());
        config.setFskDeviationKhz(request.getFskDeviationKhz());
        config.setJoinMode(request.getJoinMode());
        config.setChannel(request.getChannel());
        RadioConfigCodes.encode(config);
        if (insert) {
            workConfigMapper.insert(config);
        } else {
            workConfigMapper.updateById(config);
        }
        return config;
    }

    @Override
    public NetworkConfig getNetworkConfig() {
        NetworkConfig config = networkConfigMapper.selectById(CONFIG_ID);
        if (config == null) {
            config = new NetworkConfig();
            config.setId(CONFIG_ID);
            config.setIp("192.168.1.36");
            config.setNetmask("255.255.255.0");
            config.setGateway("192.168.1.1");
            config.setMac("00:1A:2B:3C:4D:5E");
            networkConfigMapper.insert(config);
        }
        return config;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public NetworkConfig updateNetworkConfig(NetworkConfigRequest request) {
        NetworkConfig config = networkConfigMapper.selectById(CONFIG_ID);
        boolean insert = config == null;
        if (insert) {
            config = new NetworkConfig();
            config.setId(CONFIG_ID);
        }
        config.setIp(request.getIp());
        config.setNetmask(request.getNetmask());
        config.setGateway(request.getGateway());
        config.setMac(request.getMac());
        if (insert) {
            networkConfigMapper.insert(config);
        } else {
            networkConfigMapper.updateById(config);
        }
        return config;
    }
}
