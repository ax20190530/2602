package com.sincgars.console.module.message.service;

import com.baomidou.mybatisplus.extension.service.IService;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.module.message.dto.CallRecordRequest;
import com.sincgars.console.module.message.dto.MessageQuery;
import com.sincgars.console.module.message.dto.MessageSendRequest;
import com.sincgars.console.module.message.entity.CommMessage;

import java.util.List;

/**
 * 通信消息服务。
 */
public interface CommMessageService extends IService<CommMessage> {

    PageResult<CommMessage> pageMessages(MessageQuery query);

    CommMessage getByIdOrThrow(Long id);

    CommMessage sendMessage(MessageSendRequest request);

    /** 记录一次话音通话（接收方向），落库后通过 WebSocket 广播 */
    CommMessage recordCall(CallRecordRequest request);

    void markRead(Long id);

    void favorite(Long id, boolean value);

    void deleteMessage(Long id);

    int deleteBatch(List<Long> ids);

    long countUnread();
}
