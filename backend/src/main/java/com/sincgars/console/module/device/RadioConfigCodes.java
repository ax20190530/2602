package com.sincgars.console.module.device;

import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.device.entity.WorkConfig;
import java.util.LinkedHashMap;
import java.util.Map;

/** Java -> C 的八个整数。原始 networkId 字符串仍用于显示和消息来源。 */
public final class RadioConfigCodes {
    private RadioConfigCodes() {}

    private static int index(String name, Object value, Object... values) {
        for (int i = 0; i < values.length; i++) {
            if (values[i].equals(value)) return i;
        }
        throw BusinessException.badRequest(name + "无效，请在系统管理中重新选择并保存");
    }

    public static Map<String,Integer> encode(WorkConfig w) {
        String id = w.getNetworkId();
        if (id == null || !id.matches("[0-9]{1,3}"))
            throw BusinessException.badRequest("网络 ID 应为 0–999");
        if (w.getChannel() == null || w.getChannel() < 0 || w.getChannel() > 7)
            throw BusinessException.badRequest("信道应为 0–7");
        String wave = w.getWaveform();
        if (wave == null) throw BusinessException.badRequest("请选择工作波形");
        wave = wave.replaceFirst("^增强型数据模式-", "EDM-").replaceFirst("^数据模式-", "SDM-");
        Map<String,Integer> codes = new LinkedHashMap<>();
        codes.put("ChannelIndex", w.getChannel());
        codes.put("Waveform", 1 + index("工作波形", wave,
                "SDM-定频-明文", "SDM-定频-密文", "SDM-跳频-明文", "SDM-跳频-密文",
                "EDM-定频-明文", "EDM-定频-密文", "EDM-跳频-明文", "EDM-跳频-密文"));
        codes.put("Dataformat", index("报文类型", w.getMessageMode(), "voice", "data") == 0 ? 0x01 : 0x10);
        codes.put("Rate", 1 << index("速率", w.getRateBps(), 600, 1200, 2400, 4800, 9600, 16000));
        codes.put("Version", 1 + index("电台版本", w.getRadioVersion(), "export", "domestic"));
        codes.put("FskWidth", 1 + index("移频宽度", w.getFskDeviationKhz(), 5, 10));
        codes.put("NetMode", 1 + index("入网模式", w.getJoinMode(), "late", "in_network"));
        codes.put("Netid", Integer.parseInt(id));
        return codes;
    }
}
