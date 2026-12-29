package com.sincgars.console.module.message.service;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.security.UserContext;
import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.web.context.request.RequestContextHolder;
import org.springframework.web.context.request.ServletRequestAttributes;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.time.LocalDateTime;
import java.util.*;

@Service
public class VoiceArchive {
    private final JdbcTemplate db;
    private final CommMessageMapper messages;

    public VoiceArchive(JdbcTemplate db, CommMessageMapper messages) {
        this.db = db;
        this.messages = messages;
    }

    // 浏览器随机标识只在请求中使用，库内保存与登录用户绑定的摘要。
    public static String owner(Long user, String device) {
        if (user == null || device == null || !device.matches("[a-f0-9]{64}")) return null;
        try {
            byte[] bytes = MessageDigest.getInstance("SHA-256")
                    .digest((user + ":" + device).getBytes(StandardCharsets.UTF_8));
            StringBuilder out = new StringBuilder();
            for (byte b : bytes) out.append(String.format("%02x", b));
            return out.toString();
        } catch (NoSuchAlgorithmException e) { throw new IllegalStateException(e); }
    }

    public static String current() {
        ServletRequestAttributes a = (ServletRequestAttributes) RequestContextHolder.getRequestAttributes();
        if (a == null || UserContext.get() == null) return null;
        return owner(UserContext.get().getId(), a.getRequest().getHeader("X-Voice-Device"));
    }

    public static LambdaQueryWrapper<CommMessage> visible() {
        String terminal = current();
        return Wrappers.<CommMessage>lambdaQuery().and(q -> {
            q.notLikeRight(CommMessage::getMsgNo, "PTT-").notLikeRight(CommMessage::getMsgNo, "ATT-");
            if (terminal != null) q.or().apply("id IN (SELECT message_id FROM ptt_participant WHERE terminal={0})", terminal);
        });
    }

    public byte[] read(String call) {
        String terminal = current();
        if (terminal != null) {
            List<byte[]> rows = db.query("SELECT r.wav FROM ptt_recording r JOIN ptt_participant p ON p.call_id=r.call_id " +
                    "JOIN comm_message m ON m.id=p.message_id WHERE m.deleted=0 AND r.call_id=? AND p.terminal=?",
                    (rs, i) -> rs.getBytes(1), call, terminal);
            if (!rows.isEmpty()) return rows.get(0);
        }
        throw BusinessException.notFound("录音不存在或无权访问");
    }

    @Transactional
    public Map<String, String> save(String call, byte[] frames, String sender, Set<String> participants, boolean interrupted, String source) {
        Map<String, String> ids = new HashMap<>();
        byte[] wav = toWav(frames);
        db.update("INSERT INTO ptt_recording(call_id,wav) VALUES (?,?)", call, wav);
        LocalDateTime time = LocalDateTime.now();
        int seconds = (frames.length + 7999) / 8000;
        for (String terminal : participants) {
            boolean sent = sender.equals(terminal);
            CommMessage m = new CommMessage();
            m.setMsgNo("PTT-" + UUID.randomUUID());
            m.setMsgType("audio");
            m.setDirection(sent ? "send" : "receive");
            m.setSenderType(sent ? "self" : "radio");
            m.setRadioCode(source);
            m.setRadioName(source.isEmpty() ? "来源未上报" : "电台"+source);
            m.setContent(interrupted ? "实时话音（中断）" : "实时话音");
            m.setSentAt(time);
            m.setDuration(String.format(Locale.ROOT, "%02d:%02d", seconds / 60, seconds % 60));
            m.setFileSize(String.format(Locale.ROOT, "%.1f KB", wav.length / 1024.0));
            m.setMediaUrl("/messages/voice/" + call);
            m.setMimeType("audio/wav");
            m.setSampleRate("8 kHz");
            m.setIsRead(sent ? 1 : 0);
            m.setIsFavorite(0);
            messages.insert(m);
            ids.put(terminal, m.getId().toString());
            db.update("INSERT INTO ptt_participant(message_id,call_id,terminal) VALUES (?,?,?)", m.getId(), call, terminal);
        }
        return ids;
    }

    // 与 alaw-codec.js 的 decodeSample 保持相同极性，写入单声道 PCM16 LE。
    static byte[] toWav(byte[] data) {
        int size = data.length * 2;
        ByteBuffer b = ByteBuffer.allocate(44 + size).order(ByteOrder.LITTLE_ENDIAN);
        b.put("RIFF".getBytes(StandardCharsets.US_ASCII)).putInt(size + 36)
                .put("WAVEfmt ".getBytes(StandardCharsets.US_ASCII)).putInt(16)
                .putShort((short)1).putShort((short)1).putInt(8000).putInt(16000)
                .putShort((short)2).putShort((short)16).put("data".getBytes(StandardCharsets.US_ASCII)).putInt(size);
        for (byte v : data) {
            int a = (v & 255) ^ 0x55;
            int exp = (a >> 4) & 7;
            int sample = ((a & 15) << 4) + 8;
            if (exp > 0) sample = (sample + 256) << (exp - 1);
            b.putShort((short)((a & 128) == 0 ? sample : -sample));
        }
        return b.array();
    }
}
