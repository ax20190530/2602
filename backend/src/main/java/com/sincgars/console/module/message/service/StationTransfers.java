package com.sincgars.console.module.message.service;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.ws.RadioCommSocketHandler;
import com.sincgars.console.module.message.dto.MessageSendRequest;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.module.message.service.impl.CommMessageServiceImpl;
import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import com.sincgars.console.module.radio.bridge.RadioPacket;
import static com.sincgars.console.module.radio.bridge.RadioPacket.*;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Service;
import org.springframework.transaction.support.TransactionTemplate;
import org.springframework.web.socket.WebSocketSession;

import javax.annotation.PreDestroy;
import javax.validation.Validator;
import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.time.LocalDateTime;
import java.util.*;

@Service
public class StationTransfers {
    private static final Logger log = LoggerFactory.getLogger(StationTransfers.class);
    private final RadioBridgeClient bridge;
    private final RadioCommSocketHandler sockets;
    private final CommMessageMapper messages;
    private final JdbcTemplate db;
    private final TransactionTemplate transaction;
    private final ObjectMapper json;
    private final Validator validator;
    private final Path storage;

    public StationTransfers(RadioBridgeClient bridge, RadioCommSocketHandler sockets, CommMessageMapper messages,
            JdbcTemplate db, TransactionTemplate transaction, ObjectMapper json, Validator validator,
            @Value("${app.attachment-dir:./data/attachments}") String directory) {
        this.bridge = bridge;
        this.sockets = sockets;
        this.messages = messages;
        this.db = db;
        this.transaction = transaction;
        this.json = json;
        this.validator = validator;
        storage = Paths.get(directory).toAbsolutePath().normalize();
        bridge.onPacket(this::receive);
    }

    public static class Meta {
        public String type, name, duration;
        public long length;
        void validate() {
            int limit = "image".equals(type) ? 20 : "video".equals(type) ? 500 :
                    ("file".equals(type) || "audio".equals(type)) ? 200 : 0;
            if (length <= 0 || length > limit * 1048576L)
                throw BusinessException.badRequest("附件类型或大小不合法，上限 " + limit + " MB");
            if (name == null || name.trim().isEmpty() || name.length()>255 || name.contains("/") ||
                    name.contains("\\") || name.chars().anyMatch(Character::isISOControl) ||
                    duration == null || !duration.matches("([0-9]{1,5}:[0-9]{2})?"))
                throw BusinessException.badRequest("文件名或时长不合法");
        }
    }

    private static class Transfer {
        final Meta meta;
        final String id, source, owner;
        final MessageDigest digest;
        final Path temp;
        long bytes, last = System.nanoTime();
        int seq;
        volatile boolean cancel, finishing;

        Transfer(Meta meta, String id, String source, String owner, Path dir) throws IOException {
            this.meta = meta;
            this.id = id;
            this.source = source;
            this.owner = owner;
            try { digest = MessageDigest.getInstance("SHA-256"); }
            catch (NoSuchAlgorithmException e) { throw new IllegalStateException(e); }
            Files.createDirectories(dir);
            temp = Files.createTempFile(dir, "transfer-", ".part");
        }
    }

    private volatile Transfer tx;
    private Transfer rx;

    private void progress(Transfer t, String status) {
        Map<String,Object> p = new LinkedHashMap<>();
        p.put("id", t.id);
        p.put("name", t.meta.name);
        p.put("direction", t.owner == null ? "receive" : "send");
        p.put("bytes", t.bytes);
        p.put("total", t.meta.length);
        p.put("status", status);
        sockets.notifyInboxes("transfer", p);
    }

    public void cancel(String id) {
        Transfer t = tx;
        if (t == null || !t.id.equals(id) || !t.owner.equals(VoiceArchive.current()))
            throw BusinessException.conflict("当前终端没有此发送任务");
        synchronized (t) {
            if (t.finishing) throw BusinessException.conflict("传输已在收尾");
            t.cancel = true;
        }
    }

    private void send(Transfer t, int kind, byte[] payload) throws IOException {
        bridge.transmit(t.id, new RadioPacket(kind,t.source,t.id,t.seq++,payload).encode());
    }

    // 每次只向 C++ 提交一个分片，收到本地发送完成回执后才能继续。
    public CommMessage upload(Meta meta, InputStream input) throws IOException {
        meta.validate();
        String owner = VoiceArchive.current();
        if (owner == null) throw BusinessException.unauthorized("缺少终端标识");
        String id = UUID.randomUUID().toString();
        bridge.claim("data", id);
        Transfer t = null;
        try {
            t = new Transfer(meta, id, bridge.networkId(), owner, storage);
            tx = t;
            progress(t, "upload");
            try (OutputStream out = new BufferedOutputStream(Files.newOutputStream(t.temp))) {
                byte[] buf = new byte[65536];
                long left = meta.length;
                while (left > 0 && !t.cancel) {
                    int n = input.read(buf, 0, (int)Math.min(left,buf.length));
                    if (n < 0) throw new EOFException("上传不完整");
                    out.write(buf,0,n);
                    left -= n;
                }
            }
            if (!t.cancel) {
                send(t, START, json.writeValueAsBytes(meta));
                progress(t, "running");
                try (DataInputStream in = new DataInputStream(new BufferedInputStream(Files.newInputStream(t.temp)))) {
                    while (t.bytes < meta.length && !t.cancel) {
                        byte[] part = new byte[(int)Math.min(BLOCK,meta.length-t.bytes)];
                        in.readFully(part);
                        send(t, PART, part);
                        t.digest.update(part);
                        t.bytes += part.length;
                        progress(t, "running");
                    }
                }
            }
            synchronized (t) { t.finishing = true; }
            if (t.cancel) {
                if (t.seq > 0) send(t, CANCEL, new byte[0]);
                progress(t, "cancelled");
                throw BusinessException.conflict("已取消发送");
            }
            send(t, END, t.digest.digest());
            CommMessage own = saveFile(t);
            progress(t, "done");
            return own;
        } catch (IOException e) {
            if (t != null) progress(t, "failed");
            throw BusinessException.conflict("发送中断：" + e.getMessage());
        } finally {
            tx = null;
            bridge.release(id);
            if (t != null) Files.deleteIfExists(t.temp);
        }
    }

    private synchronized void receive(byte[] bytes) {
        try {
            RadioPacket p = RadioPacket.decode(bytes);
            if (p.source.equals(bridge.networkId())) return;
            if (p.kind == MESSAGE) {
                if (p.seq != 0 || seen("MSG-"+p.id)) return;
                MessageSendRequest req = json.readValue(p.payload,MessageSendRequest.class);
                if (!validator.validate(req).isEmpty()) return;
                CommMessage m = CommMessageServiceImpl.build(req,p.source,p.id,false);
                messages.insert(m);
                sockets.notifyInboxes("attachmentSaved", Collections.singletonMap("id",m.getId().toString()));
                return;
            }
            if (p.kind == START) {
                if (p.seq != 0 || rx != null || seen("ATT-"+p.id)) return;
                Meta meta = json.readValue(p.payload,Meta.class);
                meta.validate();
                bridge.claim("data",p.id);
                try { rx = new Transfer(meta,p.id,p.source,null,storage); }
                catch (Exception failure) { bridge.release(p.id); throw failure; }
                rx.seq = 1;
                progress(rx,"running");
                return;
            }
            if (rx == null || !rx.id.equals(p.id) || !rx.source.equals(p.source) || p.seq < rx.seq) return;
            if (p.kind == CANCEL) { closeRx("cancelled"); return; }
            if (p.seq != rx.seq++) { closeRx("failed"); return; }
            rx.last = System.nanoTime();
            if (p.kind == PART && p.payload.length > 0 && rx.bytes + p.payload.length <= rx.meta.length) {
                Files.write(rx.temp,p.payload,StandardOpenOption.APPEND);
                rx.digest.update(p.payload);
                rx.bytes += p.payload.length;
                progress(rx,"running");
            } else if (p.kind == END && rx.bytes == rx.meta.length && MessageDigest.isEqual(rx.digest.digest(),p.payload)) {
                saveFile(rx);
                closeRx("done");
            } else closeRx("failed");
        } catch (Exception e) {
            log.warn("丢弃无效接收数据 {}", e.getMessage());
            if (rx != null) closeRx("failed");
        }
    }

    private boolean seen(String no) {
        return db.queryForObject("SELECT COUNT(*) FROM comm_message WHERE msg_no=?", Integer.class, no)>0;
    }

    @Scheduled(fixedDelay=1000)
    public synchronized void expire() {
        if (rx != null && (!bridge.ready("data") || System.nanoTime()-rx.last>30000000000L)) closeRx("failed");
    }

    @PreDestroy
    public synchronized void stop() { if (rx != null) closeRx("failed"); }

    private void closeRx(String state) {
        Transfer t = rx;
        rx = null;
        bridge.release(t.id);
        progress(t,state);
        try { Files.deleteIfExists(t.temp); }
        catch (IOException e) { log.warn("清理接收临时文件失败", e); }
    }

    private CommMessage saveFile(Transfer t) throws IOException {
        boolean sent = t.owner != null;
        Path target = storage.resolve(t.id);
        Files.move(t.temp,target);
        try {
            CommMessage m = transaction.execute(status -> {
                CommMessage row = new CommMessage();
                row.setMsgNo("ATT-" + t.id);
                row.setDirection(sent ? "send" : "receive");
                row.setSenderType(sent ? "self" : "radio");
                row.setRadioCode(t.source);
                row.setRadioName("电台" + t.source);
                row.setMsgType(t.meta.type);
                row.setContent(t.meta.name);
                row.setMediaUrl("/messages/attachments/"+t.id);
                row.setFileSize(String.format(Locale.ROOT,"%.1f KB",t.meta.length/1024.0));
                row.setDuration(t.meta.duration);
                row.setIsRead(sent ? 1 : 0);
                row.setIsFavorite(0);
                row.setSentAt(LocalDateTime.now());
                messages.insert(row);
                Set<String> owners = sent ? Collections.singleton(t.owner) : new HashSet<>(sockets.recipients().values());
                boolean first = true;
                for (String owner : owners) {
                    if (!first) {
                        row.setId(null);
                        row.setMsgNo("ATT-"+UUID.randomUUID());
                        messages.insert(row);
                    }
                    first = false;
                    db.update("INSERT INTO ptt_participant(message_id,call_id,terminal) VALUES (?,?,?)",row.getId(),t.id,owner);
                }
                return row;
            });
            if (!sent) {
                Map<String,String> ids = new HashMap<>();
                db.query("SELECT terminal,message_id FROM ptt_participant WHERE call_id=?",
                    rs -> { ids.put(rs.getString(1),rs.getString(2)); }, t.id);
                sockets.deliver(sockets.recipients(),ids);
            }
            return m;
        } catch (RuntimeException ex) {
            Files.deleteIfExists(target);
            throw ex;
        }
    }
}

