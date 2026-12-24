package com.sincgars.console.module.message.service.impl;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.core.toolkit.Wrappers;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.exception.BusinessException;
import com.sincgars.console.common.util.PageUtils;
import com.sincgars.console.common.ws.SocketSessionRegistry;
import com.sincgars.console.module.message.dto.CallRecordRequest;
import com.sincgars.console.module.message.dto.MessageQuery;
import com.sincgars.console.module.message.dto.MessageSendRequest;
import com.sincgars.console.module.message.entity.CommMessage;
import com.sincgars.console.module.message.service.VoiceArchive;
import com.sincgars.console.module.message.mapper.CommMessageMapper;
import com.sincgars.console.module.message.service.CommMessageService;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.util.StringUtils;

import java.time.LocalDateTime;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ThreadLocalRandom;

/**
 * 通信消息服务实现。
 */
@Service
public class CommMessageServiceImpl extends ServiceImpl<CommMessageMapper, CommMessage>
        implements CommMessageService {

    private final SocketSessionRegistry socketSessionRegistry;

    public CommMessageServiceImpl(SocketSessionRegistry socketSessionRegistry) {
        this.socketSessionRegistry = socketSessionRegistry;
    }

    @Override
    public PageResult<CommMessage> pageMessages(MessageQuery query) {
        LambdaQueryWrapper<CommMessage> wrapper = VoiceArchive.visible();
        if (StringUtils.hasText(query.getKeyword())) {
            String keyword = query.getKeyword().trim();
            wrapper.and(w -> w.like(CommMessage::getContent, keyword)
                    .or().like(CommMessage::getRadioName, keyword));
        }
        wrapper.eq(StringUtils.hasText(query.getMsgType()), CommMessage::getMsgType, query.getMsgType())
                .eq(StringUtils.hasText(query.getRadioCode()), CommMessage::getRadioCode, query.getRadioCode())
                .eq(StringUtils.hasText(query.getDirection()), CommMessage::getDirection, query.getDirection())
                .and(StringUtils.hasText(query.getPeerName()), w -> w
                        .like(CommMessage::getRadioName, query.getPeerName().trim())
                        .or().like(CommMessage::getMentions, query.getPeerName().trim()))
                .eq(query.getFavorite() != null, CommMessage::getIsFavorite,
                        Boolean.TRUE.equals(query.getFavorite()) ? 1 : 0)
                .eq(query.getReadFlag() != null, CommMessage::getIsRead,
                        Boolean.TRUE.equals(query.getReadFlag()) ? 1 : 0)
                .ge(query.getStartTime() != null, CommMessage::getSentAt, query.getStartTime())
                .le(query.getEndTime() != null, CommMessage::getSentAt, query.getEndTime())
                .orderByDesc(CommMessage::getSentAt);

        Page<CommMessage> page = this.page(query.toPage(), wrapper);
        return PageUtils.toPageResult(page);
    }

    @Override
    public CommMessage getByIdOrThrow(Long id) {
        CommMessage message = getOne(VoiceArchive.visible().eq(CommMessage::getId, id));
        if (message == null) {
            throw BusinessException.notFound("消息不存在");
        }
        return message;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public CommMessage sendMessage(MessageSendRequest request) {
        validatePayload(request);
        CommMessage message = new CommMessage();
        message.setMsgNo(generateMsgNo());
        message.setDirection("send");
        message.setSenderType("self");
        message.setMsgType(request.getMsgType());
        message.setContent(request.getContent());
        message.setDuration(request.getDuration());
        message.setFileSize(request.getFileSize());
        message.setMediaUrl(request.getMediaUrl());
        message.setMimeType(request.getMimeType());
        message.setSampleRate(request.getSampleRate());
        message.setArea(request.getArea());
        message.setLongitude(request.getLongitude());
        message.setLatitude(request.getLatitude());
        message.setAccuracy(request.getAccuracy());
        message.setMentions(StringUtils.hasText(request.getMentions()) ? request.getMentions() : "");
        message.setQuoteContent(request.getQuoteContent());
        message.setIsRead(1);
        message.setIsFavorite(0);
        message.setSentAt(LocalDateTime.now());
        save(message);
        return message;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public CommMessage recordCall(CallRecordRequest request) {
        CommMessage message = new CommMessage();
        message.setMsgNo(generateMsgNo());
        message.setDirection("receive");
        message.setSenderType("radio");
        message.setRadioCode(request.getRadioCode());
        message.setRadioName(request.getRadioName());
        message.setMsgType("audio");
        message.setContent(StringUtils.hasText(request.getContent())
                ? request.getContent() : "PCM 话音 · 对方发起呼叫");
        message.setDuration(request.getDuration());
        message.setFileSize(request.getFileSize());
        message.setMimeType(StringUtils.hasText(request.getMimeType())
                ? request.getMimeType() : "audio/wav");
        message.setSampleRate(StringUtils.hasText(request.getSampleRate())
                ? request.getSampleRate() : "16 kHz");
        message.setMentions("");
        message.setIsRead(0);
        message.setIsFavorite(0);
        message.setSentAt(LocalDateTime.now());
        save(message);
        socketSessionRegistry.broadcast("radioComm", callPayload(message));
        return message;
    }

    private Map<String, Object> callPayload(CommMessage message) {
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("id", message.getId());
        payload.put("code", message.getRadioCode());
        payload.put("name", message.getRadioName());
        payload.put("type", message.getMsgType());
        payload.put("direction", message.getDirection());
        payload.put("content", message.getContent());
        payload.put("duration", message.getDuration());
        payload.put("size", message.getFileSize());
        payload.put("mime", message.getMimeType());
        payload.put("sentAt", message.getSentAt() == null ? null : message.getSentAt().toString());
        return payload;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void markRead(Long id) {
        getByIdOrThrow(id);
        update(Wrappers.<CommMessage>lambdaUpdate()
                .eq(CommMessage::getId, id)
                .set(CommMessage::getIsRead, 1));
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void favorite(Long id, boolean value) {
        getByIdOrThrow(id);
        update(Wrappers.<CommMessage>lambdaUpdate()
                .eq(CommMessage::getId, id)
                .set(CommMessage::getIsFavorite, value ? 1 : 0));
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public void deleteMessage(Long id) {
        getByIdOrThrow(id);
        removeById(id);
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public int deleteBatch(List<Long> ids) {
        if (ids == null || ids.isEmpty()) {
            return 0;
        }
        if (count(VoiceArchive.visible().in(CommMessage::getId, ids)) != ids.stream().distinct().count())
            throw BusinessException.notFound("消息不存在");
        removeByIds(ids);
        return ids.size();
    }

    @Override
    public long countUnread() {
        return count(VoiceArchive.visible().eq(CommMessage::getIsRead, 0));
    }

    private void validatePayload(MessageSendRequest request) {
        String type = request.getMsgType();
        if ("text".equals(type) && !StringUtils.hasText(request.getContent())) {
            throw BusinessException.badRequest("文本消息内容不能为空");
        }
        if ("location".equals(type) && (request.getLongitude() == null || request.getLatitude() == null)) {
            throw BusinessException.badRequest("位置消息必须包含经纬度");
        }
        if (("audio".equals(type) || "image".equals(type) || "video".equals(type))
                && !StringUtils.hasText(request.getMediaUrl())) {
            throw BusinessException.badRequest("媒体消息必须包含资源地址");
        }
    }

    private String generateMsgNo() {
        return "M" + System.currentTimeMillis() + ThreadLocalRandom.current().nextInt(1000, 9999);
    }
}
