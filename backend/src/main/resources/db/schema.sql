-- ============================================================
-- SINCGARS 指挥终端 · MySQL 数据库结构
-- 约定：InnoDB / utf8mb4 / 逻辑删除 deleted / 雪花主键 BIGINT
-- 注意：脚本幂等（IF NOT EXISTS），dev 环境由 spring.sql.init 自动执行
-- ============================================================

-- 1. 系统用户
CREATE TABLE IF NOT EXISTS `sys_user`
(
    `id`            BIGINT       NOT NULL COMMENT '主键（雪花 ID）',
    `username`      VARCHAR(64)  NOT NULL COMMENT '登录名',
    `password`      VARCHAR(100) NOT NULL COMMENT 'BCrypt 密文',
    `real_name`     VARCHAR(64)           DEFAULT NULL COMMENT '姓名',
    `role`          VARCHAR(32)  NOT NULL DEFAULT 'operator' COMMENT '角色：admin/operator',
    `radio_code`    VARCHAR(16)           DEFAULT NULL COMMENT '绑定电台编号',
    `status`        TINYINT      NOT NULL DEFAULT 1 COMMENT '1 启用 / 0 禁用',
    `last_login_at` DATETIME              DEFAULT NULL COMMENT '最近登录时间',
    `created_at`    DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`    DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`       TINYINT      NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_username` (`username`),
    KEY `idx_role` (`role`),
    KEY `idx_radio_code` (`radio_code`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='系统用户';

-- 2. 电台台站
CREATE TABLE IF NOT EXISTS `radio_station`
(
    `id`             BIGINT        NOT NULL COMMENT '主键（雪花 ID）',
    `code`           VARCHAR(16)   NOT NULL COMMENT '电台编号',
    `name`           VARCHAR(64)   NOT NULL COMMENT '电台名称',
    `model`          VARCHAR(64)            DEFAULT NULL COMMENT '型号',
    `status`         VARCHAR(16)   NOT NULL DEFAULT 'offline' COMMENT 'online/offline',
    `ip`             VARCHAR(45)            DEFAULT NULL COMMENT 'IP 地址',
    `network_id`     VARCHAR(32)            DEFAULT NULL COMMENT '网络编号',
    `node_id`        VARCHAR(32)            DEFAULT NULL COMMENT '节点编号',
    `band`           VARCHAR(32)            DEFAULT NULL COMMENT '频段',
    `freq`           VARCHAR(32)            DEFAULT NULL COMMENT '频率',
    `rate`           VARCHAR(16)            DEFAULT NULL COMMENT '速率',
    `modulation`     VARCHAR(16)            DEFAULT NULL COMMENT '调制方式',
    `hopset`         VARCHAR(32)            DEFAULT NULL COMMENT '跳频集',
    `ber`            VARCHAR(32)            DEFAULT NULL COMMENT '误码率',
    `key_mode`       VARCHAR(16)            DEFAULT NULL COMMENT '密钥模式',
    `signal`         TINYINT       NOT NULL DEFAULT 0 COMMENT '信号强度 0-100',
    `longitude`      DECIMAL(10, 6)         DEFAULT NULL COMMENT '经度',
    `latitude`       DECIMAL(10, 6)         DEFAULT NULL COMMENT '纬度',
    `last_online_at` DATETIME               DEFAULT NULL COMMENT '最近在线时间',
    `content`        VARCHAR(255)           DEFAULT NULL COMMENT '电台信息描述',
    `created_at`     DATETIME(3)   NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`     DATETIME(3)   NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`        TINYINT       NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_code` (`code`),
    KEY `idx_status` (`status`),
    KEY `idx_network_id` (`network_id`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='电台台站';

-- 3. 通信消息
CREATE TABLE IF NOT EXISTS `comm_message`
(
    `id`            BIGINT         NOT NULL COMMENT '主键（雪花 ID）',
    `msg_no`        VARCHAR(48)    NOT NULL COMMENT '业务消息编号',
    `direction`     VARCHAR(8)     NOT NULL DEFAULT 'receive' COMMENT 'send/receive',
    `sender_type`   VARCHAR(8)     NOT NULL DEFAULT 'radio' COMMENT 'self/radio/system',
    `radio_code`    VARCHAR(16)             DEFAULT NULL COMMENT '电台编号',
    `radio_name`    VARCHAR(64)             DEFAULT NULL COMMENT '电台名称',
    `msg_type`      VARCHAR(16)    NOT NULL COMMENT 'text/audio/image/video/location/system',
    `content`       TEXT                    DEFAULT NULL COMMENT '文本内容',
    `duration`      VARCHAR(16)             DEFAULT NULL COMMENT '语音时长',
    `file_size`     VARCHAR(16)             DEFAULT NULL COMMENT '文件大小',
    `media_url`     VARCHAR(512)            DEFAULT NULL COMMENT '媒体资源地址',
    `mime_type`     VARCHAR(64)             DEFAULT NULL COMMENT 'MIME 类型',
    `sample_rate`   VARCHAR(16)             DEFAULT NULL COMMENT '采样率',
    `area`          VARCHAR(128)            DEFAULT NULL COMMENT '位置名称',
    `longitude`     DECIMAL(10, 6)          DEFAULT NULL COMMENT '经度',
    `latitude`      DECIMAL(10, 6)          DEFAULT NULL COMMENT '纬度',
    `accuracy`      VARCHAR(32)             DEFAULT NULL COMMENT '定位精度',
    `mentions`      VARCHAR(255)            DEFAULT NULL COMMENT '@提及列表，逗号分隔',
    `quote_content` VARCHAR(500)            DEFAULT NULL COMMENT '引用内容',
    `is_read`       TINYINT        NOT NULL DEFAULT 0 COMMENT '1 已读 / 0 未读',
    `is_favorite`   TINYINT        NOT NULL DEFAULT 0 COMMENT '1 已收藏 / 0 未收藏',
    `sent_at`       DATETIME(3)             DEFAULT NULL COMMENT '发送时间',
    `created_at`    DATETIME(3)    NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`    DATETIME(3)    NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`       TINYINT        NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_msg_no` (`msg_no`),
    KEY `idx_sent_at` (`sent_at`),
    KEY `idx_radio_code` (`radio_code`),
    KEY `idx_msg_type` (`msg_type`),
    KEY `idx_is_read` (`is_read`),
    KEY `idx_is_favorite` (`is_favorite`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='通信消息';

-- 4. 工作配置（单行，id = 1）
CREATE TABLE IF NOT EXISTS `work_config`
(
    `id`                  BIGINT      NOT NULL COMMENT '主键，固定为 1',
    `network_id`          VARCHAR(16) NOT NULL DEFAULT '0' COMMENT '本站唯一编号',
    `waveform`            VARCHAR(16)          DEFAULT NULL COMMENT '波形',
    `message_mode`        VARCHAR(8)           DEFAULT NULL COMMENT 'voice/data',
    `rate_bps`            INT                  DEFAULT NULL COMMENT '速率（bps）',
    `radio_version`       VARCHAR(16)          DEFAULT NULL COMMENT '电台版本',
    `fsk_deviation_khz`   TINYINT              DEFAULT NULL COMMENT 'FSK 频偏（kHz）',
    `join_mode`           VARCHAR(16)          DEFAULT NULL COMMENT '入网模式',
    `channel`             TINYINT              DEFAULT NULL COMMENT '信道 0-7',
    `created_at`          DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`          DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`             TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='电台工作配置';

-- 已有库保留工作参数
SET @station_sql = IF(EXISTS(SELECT 1 FROM information_schema.columns WHERE table_schema=DATABASE()
    AND table_name='work_config' AND column_name='network_id'), 'SELECT 1',
    'ALTER TABLE work_config ADD COLUMN network_id VARCHAR(16) NOT NULL DEFAULT ''0''');
PREPARE station_migration FROM @station_sql;
EXECUTE station_migration;
DEALLOCATE PREPARE station_migration;

-- 5. 网络配置（单行，id = 1）
CREATE TABLE IF NOT EXISTS `network_config`
(
    `id`         BIGINT      NOT NULL COMMENT '主键，固定为 1',
    `ip`         VARCHAR(45)          DEFAULT NULL COMMENT 'IP 地址',
    `netmask`    VARCHAR(45)          DEFAULT NULL COMMENT '子网掩码',
    `gateway`    VARCHAR(45)          DEFAULT NULL COMMENT '网关',
    `mac`        VARCHAR(32)          DEFAULT NULL COMMENT 'MAC 地址',
    `created_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`    TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='电台网络配置';

-- 6. 文件传输
CREATE TABLE IF NOT EXISTS `file_transfer`
(
    `id`           BIGINT       NOT NULL COMMENT '主键（雪花 ID）',
    `transfer_no`  VARCHAR(48)  NOT NULL COMMENT '业务传输编号',
    `direction`    VARCHAR(8)            DEFAULT NULL COMMENT 'send/receive',
    `mode`         VARCHAR(8)            DEFAULT NULL COMMENT 'voice/data',
    `node_id`      INT                   DEFAULT NULL COMMENT '节点编号',
    `file_name`    VARCHAR(255)          DEFAULT NULL COMMENT '文件名',
    `file_path`    VARCHAR(512)          DEFAULT NULL COMMENT '文件路径',
    `total_bytes`  BIGINT                DEFAULT NULL COMMENT '总字节数',
    `chunks`       INT                   DEFAULT NULL COMMENT '总分片数',
    `sent_chunks`  INT                   DEFAULT NULL COMMENT '已发送分片数',
    `state`        VARCHAR(16)           DEFAULT NULL COMMENT 'pending/running/done/failed',
    `error_msg`    VARCHAR(500)          DEFAULT NULL COMMENT '失败原因',
    `finished_at`  DATETIME              DEFAULT NULL COMMENT '完成时间',
    `created_at`   DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`   DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`      TINYINT      NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_transfer_no` (`transfer_no`),
    KEY `idx_state` (`state`),
    KEY `idx_created_at` (`created_at`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='文件传输记录';

-- 7. 跳频集（本期仅建表，后续管理端扩展）
CREATE TABLE IF NOT EXISTS `hopset`
(
    `id`         BIGINT      NOT NULL COMMENT '主键（雪花 ID）',
    `name`       VARCHAR(64)          DEFAULT NULL COMMENT '跳频集名称',
    `channel_no` TINYINT              DEFAULT NULL COMMENT '信道号 1-7',
    `type`       VARCHAR(16)          DEFAULT NULL COMMENT 'standard/custom',
    `file_name`  VARCHAR(255)         DEFAULT NULL COMMENT '文件名',
    `freq_count` INT                  DEFAULT NULL COMMENT '频率数量',
    `status`     VARCHAR(16)          DEFAULT NULL COMMENT '状态',
    `created_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`    TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    KEY `idx_channel_no` (`channel_no`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='跳频集';

-- 8. 密钥库（本期仅建表，不存明文密钥）
CREATE TABLE IF NOT EXISTS `crypto_key`
(
    `id`          BIGINT      NOT NULL COMMENT '主键（雪花 ID）',
    `key_type`    VARCHAR(8)           DEFAULT NULL COMMENT 'TSK/TEK',
    `key_version` VARCHAR(32)          DEFAULT NULL COMMENT '密钥版本',
    `file_name`   VARCHAR(255)         DEFAULT NULL COMMENT '密钥文件名',
    `status`      VARCHAR(16)          DEFAULT NULL COMMENT '状态',
    `created_at`  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`     TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    KEY `idx_key_type` (`key_type`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='密钥库';

-- 9. 自定义跳频集频点（信道 07 的可编辑频点明细）
CREATE TABLE IF NOT EXISTS `hopset_freq`
(
    `id`         BIGINT      NOT NULL COMMENT '主键（雪花 ID）',
    `hopset_id`  BIGINT      NOT NULL COMMENT '所属跳频集 ID',
    `freq_khz`   INT         NOT NULL COMMENT '频点（kHz）',
    `seq`        INT         NOT NULL DEFAULT 0 COMMENT '序号，从 1 开始',
    `created_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at` DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`    TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    KEY `idx_hopset_id` (`hopset_id`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='跳频集频点';

-- 10. 系统告警记录（顶部铃铛与“系统状态与告警”弹窗的数据源）
CREATE TABLE IF NOT EXISTS `system_alarm`
(
    `id`          BIGINT      NOT NULL COMMENT '主键（雪花 ID）',
    `code`        VARCHAR(32) NOT NULL COMMENT '错误码',
    `level`       VARCHAR(16) NOT NULL DEFAULT 'error' COMMENT '级别：error/warn/info',
    `module`      VARCHAR(32)          DEFAULT NULL COMMENT '所属模块',
    `message`     VARCHAR(255) NOT NULL COMMENT '告警描述',
    `occurred_at` DATETIME(3) NOT NULL COMMENT '发生时间',
    `created_at`  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`  DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`     TINYINT     NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    KEY `idx_occurred_at` (`occurred_at`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='系统告警记录';

-- 11. AI 手册元数据（PDF 文件保存在后端本地持久目录）
CREATE TABLE IF NOT EXISTS `manual_document`
(
    `id`             BIGINT       NOT NULL COMMENT '主键（雪花 ID）',
    `original_name`  VARCHAR(255) NOT NULL COMMENT '上传时的文件名',
    `stored_name`    VARCHAR(64)  NOT NULL COMMENT '服务端生成的存储文件名',
    `storage_path`   VARCHAR(512) NOT NULL COMMENT '后端持久目录中的文件路径',
    `page_count`     INT          NOT NULL COMMENT 'PDF 页数',
    `uploaded_by`    VARCHAR(64)  NOT NULL COMMENT '上传用户名',
    `created_at`     DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) COMMENT '创建时间',
    `updated_at`     DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3) COMMENT '更新时间',
    `deleted`        TINYINT      NOT NULL DEFAULT 0 COMMENT '逻辑删除：0 正常 / 1 已删除',
    PRIMARY KEY (`id`),
    UNIQUE KEY `uk_stored_name` (`stored_name`),
    KEY `idx_uploaded_by` (`uploaded_by`),
    KEY `idx_created_at` (`created_at`)
) ENGINE = InnoDB
  DEFAULT CHARSET = utf8mb4
  COLLATE = utf8mb4_general_ci COMMENT ='AI 设备手册';

-- 公共对讲，单份 WAV + 每个参与终端一条独立方向的通讯记录。
CREATE TABLE IF NOT EXISTS ptt_recording (
    call_id VARCHAR(48) PRIMARY KEY,
    wav MEDIUMBLOB NOT NULL
) ENGINE=InnoDB;
CREATE TABLE IF NOT EXISTS ptt_participant (
    message_id BIGINT PRIMARY KEY,
    call_id VARCHAR(48) NOT NULL,
    terminal CHAR(64) NOT NULL,
    UNIQUE KEY uk_call_terminal (call_id, terminal),
    KEY idx_terminal (terminal, message_id)
) ENGINE=InnoDB;
