package com.sincgars.console.module.message.controller;

import com.sincgars.console.common.api.R;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.module.message.service.StationTransfers;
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
    private final CommMessageMapper messages;
    private final Path storage;
    private final StationTransfers transfers;

    public AttachmentController(StationTransfers transfers, CommMessageMapper messages,
            @Value("${app.attachment-dir:./data/attachments}") String directory) {
        this.messages = messages;
        this.transfers = transfers;
        storage = Paths.get(directory).toAbsolutePath().normalize();
    }

    @PostMapping(consumes = "application/octet-stream")
    public R<CommMessage> upload(@RequestParam String type, @RequestParam String name,
                                 @RequestParam(defaultValue = "") String duration,
                                 HttpServletRequest request) throws IOException {
        StationTransfers.Meta meta = new StationTransfers.Meta();
        meta.type = type;
        meta.name = name;
        meta.duration = duration;
        meta.length = request.getContentLengthLong();
        return R.ok(transfers.upload(meta,request.getInputStream()));
    }

    @PostMapping("/{id}/cancel")
    public R<Boolean> cancel(@PathVariable String id) {
        transfers.cancel(id);
        return R.ok(true);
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
