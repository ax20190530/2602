package com.sincgars.console.module.message.controller;

import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.api.R;
import com.sincgars.console.module.message.dto.BatchIdsRequest;
import com.sincgars.console.module.message.dto.CallRecordRequest;
import com.sincgars.console.module.message.dto.MessageQuery;
import com.sincgars.console.module.message.dto.MessageSendRequest;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.service.VoiceArchive;
import com.sincgars.console.module.message.service.CommMessageService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import javax.validation.Valid;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

/**
 * 通信消息接口。
 */
@Tag(name = "通讯记录", description = "报文、话音等通信记录的分页查询、发送、收藏与删除")
@RestController
@RequestMapping("/messages")
public class CommMessageController {

    private final CommMessageService commMessageService;

    private final VoiceArchive archive;

    @GetMapping(value = "/voice/{call}", produces = "audio/wav")
    public org.springframework.http.ResponseEntity<byte[]> recording(@PathVariable String call) {
        return org.springframework.http.ResponseEntity.ok().header("Cache-Control", "private, no-store").body(archive.read(call));
    }

    public CommMessageController(CommMessageService commMessageService, VoiceArchive archive) {
        this.archive = archive;
        this.commMessageService = commMessageService;
    }

    @Operation(summary = "分页查询通信记录", description = "按消息类型、电台编号、收藏与已读状态、时间范围分页检索通信记录")
    @GetMapping
    public R<PageResult<CommMessage>> page(@Valid MessageQuery query) {
        return R.ok(commMessageService.pageMessages(query));
    }

    @Operation(summary = "查询未读条数", description = "返回当前用户的未读通信记录总数")
    @GetMapping("/unread-count")
    public R<Long> unreadCount() {
        return R.ok(commMessageService.countUnread());
    }

    @Operation(summary = "获取通信记录详情", description = "根据主键查询单条通信记录")
    @GetMapping("/{id}")
    public R<CommMessage> detail(@Parameter(description = "通信记录主键 ID") @PathVariable Long id) {
        return R.ok(commMessageService.getByIdOrThrow(id));
    }

    @Operation(summary = "发送报文", description = "发送文本、语音、图片、视频、位置或系统消息，并实时广播")
    @PostMapping
    public R<CommMessage> send(@Valid @RequestBody MessageSendRequest request) {
        return R.ok(commMessageService.sendMessage(request));
    }

    /** 话音通话结束：落库一条接收方向的话音记录并实时广播 */
    @Operation(summary = "记录话音通话", description = "话音通话结束后落库一条接收方向的话音记录，不保存音频内容")
    @PostMapping("/call-record")
    public R<CommMessage> recordCall(@Valid @RequestBody CallRecordRequest request) {
        return R.ok(commMessageService.recordCall(request));
    }

    @Operation(summary = "标记为已读", description = "将指定通信记录标记为已读")
    @PutMapping("/{id}/read")
    public R<Void> markRead(@Parameter(description = "通信记录主键 ID") @PathVariable Long id) {
        commMessageService.markRead(id);
        return R.ok();
    }

    @Operation(summary = "设置收藏状态", description = "收藏或取消收藏指定通信记录")
    @PutMapping("/{id}/favorite")
    public R<Void> favorite(@Parameter(description = "通信记录主键 ID") @PathVariable Long id,
                            @Parameter(description = "是否收藏：true 收藏 / false 取消收藏") @RequestParam boolean value) {
        commMessageService.favorite(id, value);
        return R.ok();
    }

    @Operation(summary = "批量删除通信记录", description = "按 ID 列表批量删除通信记录，返回实际删除条数")
    @DeleteMapping("/batch")
    public R<Integer> deleteBatch(@Valid @RequestBody BatchIdsRequest request) {
        return R.ok(commMessageService.deleteBatch(request.getIds()));
    }

    @Operation(summary = "删除通信记录", description = "根据主键删除单条通信记录")
    @DeleteMapping("/{id}")
    public R<Void> delete(@Parameter(description = "通信记录主键 ID") @PathVariable Long id) {
        commMessageService.deleteMessage(id);
        return R.ok();
    }
}
