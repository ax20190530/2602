package com.sincgars.console.module.message.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.ws.RadioCommSocketHandler;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.module.message.service.VoiceArchive;
import com.sincgars.console.module.radio.bridge.RadioBridgeClient;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.core.io.FileSystemResource;
import org.springframework.http.ResponseEntity;
import org.springframework.jdbc.core.JdbcTemplate;
import org.springframework.transaction.support.TransactionTemplate;
import org.springframework.web.bind.annotation.*;
import org.springframework.web.socket.WebSocketSession;

import javax.servlet.http.HttpServletRequest;
import java.io.*;
import java.nio.file.*;
import java.time.LocalDateTime;
import java.util.*;

@RestController
@RequestMapping("/messages/attachments")
public class AttachmentController {
    private static final Logger log = LoggerFactory.getLogger(AttachmentController.class);
    private final RadioBridgeClient bridge;
    private final RadioCommSocketHandler sockets;
    private final CommMessageMapper messages;
    private final JdbcTemplate db;
    private final TransactionTemplate transaction;
    private final Path storage;

    public AttachmentController(RadioBridgeClient bridge, RadioCommSocketHandler sockets, CommMessageMapper messages,
                                JdbcTemplate db, TransactionTemplate transaction,
                                @Value("${app.attachment-dir:./data/attachments}") String directory) {
        this.bridge = bridge;
        this.sockets = sockets;
        this.messages = messages;
        this.db = db;
        this.transaction = transaction;
        storage = Paths.get(directory).toAbsolutePath().normalize();
    }

    @PostMapping(consumes = "application/octet-stream")
    public R<CommMessage> upload(@RequestParam String type, @RequestParam String name,
                                  @RequestParam(defaultValue = "") String duration,
                                  HttpServletRequest request) throws IOException {
        String sender = VoiceArchive.current();
        if (sender == null) throw BusinessException.unauthorized("缺少终端标识");
        int limit;
        switch (type) {
            case "image": limit = 20; break;
            case "video": limit = 500; break;
            case "file": limit = 200; break;
            default: throw BusinessException.badRequest("附件类型不支持");
        }
        long length = request.getContentLengthLong();
        if (length <= 0 || length > limit * 1024L * 1024)
            throw BusinessException.badRequest("附件不能为空且不能超过 " + limit + " MB");
        if (name.trim().isEmpty() || name.length() > 255 || name.contains("/") || name.contains("\\")
                || name.chars().anyMatch(Character::isISOControl) || !duration.matches("([0-9]{1,5}:[0-9]{2})?"))
            throw BusinessException.badRequest("文件名或时长不合法");
        String id = UUID.randomUUID().toString();
        Files.createDirectories(storage);
        Path target = storage.resolve(id);
        Path temp = Files.createTempFile(storage, "upload-", ".part");
        boolean committed = false;
        try {
            try (OutputStream out = Files.newOutputStream(temp)) {
                DataInputStream in = new DataInputStream(request.getInputStream());
                long remaining = length;
                int seq = 0;
                while (remaining > 0) {
                    byte[] part = new byte[(int)Math.min(65536, remaining)];
                    in.readFully(part);
                    remaining -= part.length;
                    out.write(bridge.relayAttachment(id, seq++, part, remaining == 0));
                }
                log.info("附件 {} 已经 C++ 回传校验 {} 片 {} 字节", id, seq, length);
            }
            Files.move(temp, target);
            Map<WebSocketSession,String> recipients = sockets.recipients();
            Set<String> owners = new HashSet<>(recipients.values());
            owners.add(sender);
            Map<String,String> ids = new HashMap<>();
            CommMessage sent = transaction.execute(status -> {
                CommMessage own = null;
                LocalDateTime now = LocalDateTime.now();
                for (String owner : owners) {
                    boolean self = owner.equals(sender);
                    CommMessage m = new CommMessage();
                    m.setMsgNo("ATT-" + UUID.randomUUID());
                    m.setDirection(self ? "send" : "receive");
                    m.setSenderType(self ? "self" : "radio");
                    m.setRadioName("公共组");
                    m.setMsgType(type);
                    m.setContent(name);
                    m.setMediaUrl("/messages/attachments/" + id);
                    m.setFileSize(length < 1024 ? length + " B" : length < 1048576
                            ? String.format(Locale.ROOT, "%.1f KB", length / 1024.0)
                            : String.format(Locale.ROOT, "%.1f MB", length / 1048576.0));
                    m.setDuration(duration);
                    m.setIsRead(self ? 1 : 0);
                    m.setIsFavorite(0);
                    m.setSentAt(now);
                    messages.insert(m);
                    // 复用公共组现有的消息与终端关联表，附件 UUID 不与 ptt- 通话编号重叠。
                    db.update("INSERT INTO ptt_participant(message_id,call_id,terminal) VALUES (?,?,?)", m.getId(), id, owner);
                    ids.put(owner, m.getId().toString());
                    if (self) own = m;
                }
                return own;
            });
            committed = true;
            sockets.deliver(recipients, ids);
            return R.ok(sent);
        } catch (IOException failure) {
            log.warn("附件 {} 传输失败 {}", id, failure.getMessage());
            throw BusinessException.conflict("附件传输中断，请检查 C++ 桥接、网络与存储空间");
        } finally {
            Files.deleteIfExists(temp);
            if (!committed) Files.deleteIfExists(target);
        }
    }

    @GetMapping("/{id}")
    public ResponseEntity<FileSystemResource> download(@PathVariable String id) {
        if (!id.matches("[0-9a-f-]{36}") || VoiceArchive.current() == null
                || messages.selectCount(VoiceArchive.visible().likeRight(CommMessage::getMsgNo, "ATT-")
                    .eq(CommMessage::getMediaUrl, "/messages/attachments/" + id)) == 0
                || !Files.isRegularFile(storage.resolve(id)))
            throw BusinessException.notFound("附件不存在或无权访问");
        return ResponseEntity.ok().header("Cache-Control", "private, no-store")
                .header("X-Content-Type-Options", "nosniff").header("Content-Disposition", "attachment")
                .header("Content-Type", "application/octet-stream").body(new FileSystemResource(storage.resolve(id)));
    }
}
