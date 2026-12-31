-- ============================================================
-- SINCGARS 指挥终端 · 种子数据（幂等：INSERT IGNORE）
-- 演示账号：admin / 123456      operator / 123456
-- 密码均为 BCrypt 密文（成本因子 10）
-- ============================================================

-- 系统用户
INSERT IGNORE INTO `sys_user` (`id`, `username`, `password`, `real_name`, `role`, `radio_code`, `status`,
                               `created_at`, `updated_at`, `deleted`)
VALUES (1, 'admin', '$2a$10$jpDxRLrWRwNiuDSUDM5pAOgsu8Z2XvXbolmjT6lKMb68IVrqfeZuS', '系统管理员', 'admin', NULL, 1,
        NOW(3), NOW(3), 0),
       (2, 'operator', '$2a$10$NUzE1B480IwrYMItMno1deHlKLU6IdrwBHh0g9kkt68wo0Wm6vJz2', '值班操作员', 'operator',
        'R-0637-A', 1, NOW(3), NOW(3), 0);

-- 电台台站（与前端 RADIO_SEED 对齐）
INSERT IGNORE INTO `radio_station` (`id`, `code`, `name`, `model`, `status`, `ip`, `network_id`, `node_id`, `band`,
                                    `freq`, `rate`, `modulation`, `hopset`, `ber`, `key_mode`, `signal`, `longitude`,
                                    `latitude`, `last_online_at`, `content`, `created_at`, `updated_at`, `deleted`)
VALUES (101, '01', '电台1', 'R-0637-A', 'online', '192.168.1.101', 'NET-001', 'NODE-0101', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '1.2×10⁻⁵', 'CT 模式', 92, 121.600000, 39.300000, NOW(),
        '链路稳定 · 信噪比 21 dB', NOW(3), NOW(3), 0),
       (102, '02', '电台2', 'R-0637-A', 'online', '192.168.1.102', 'NET-001', 'NODE-0102', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '2.7×10⁻⁵', 'CT 模式', 76, 121.720000, 39.360000, NOW(),
        '链路正常 · 信噪比 17 dB', NOW(3), NOW(3), 0),
       (103, '03', '电台3', 'R-0637-A', 'online', '192.168.1.103', 'NET-001', 'NODE-0103', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '3.4×10⁻⁵', 'CT 模式', 58, 121.650000, 39.400000, NOW(),
        '中继节点 · 信噪比 12 dB', NOW(3), NOW(3), 0),
       (104, '04', '电台4', 'R-0637-A', 'offline', '192.168.1.104', 'NET-002', 'NODE-0201', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '—', 'CT 模式', 0, 121.780000, 39.280000, NULL, '已离线',
        NOW(3), NOW(3), 0),
       (105, '05', '电台5', 'R-0637-A', 'online', '192.168.1.105', 'NET-002', 'NODE-0202', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '4.1×10⁻⁵', 'CT 模式', 64, 121.550000, 39.420000, NOW(),
        '链路正常 · 信噪比 14 dB', NOW(3), NOW(3), 0),
       (106, '06', '本台', 'R-0637-A', 'online', '192.168.1.36', 'NET-003', 'NODE-0000', 'VHF 30-88 MHz',
        '56.000 MHz', '16 kbps', 'FSK', 'HOP-06', '1.0×10⁻⁵', 'CT 模式', 100, 121.666000, 39.330000, NOW(),
        '指挥终端本机', NOW(3), NOW(3), 0);

-- 工作配置
INSERT IGNORE INTO `work_config` (`id`, `waveform`, `message_mode`, `rate_bps`, `radio_version`,
                                  `fsk_deviation_khz`, `join_mode`, `channel`, `created_at`, `updated_at`, `deleted`)
VALUES (1, '数据模式-定频-密文', 'voice', 16000, 'domestic', 5, 'in_network', 1, NOW(3), NOW(3), 0);

-- 网络配置
INSERT IGNORE INTO `network_config` (`id`, `ip`, `netmask`, `gateway`, `mac`, `created_at`, `updated_at`, `deleted`)
VALUES (1, '192.168.1.36', '255.255.255.0', '192.168.1.1', '00:1A:2B:3C:4D:5E', NOW(3), NOW(3), 0);

-- 通信消息示例
INSERT IGNORE INTO `comm_message` (`id`, `msg_no`, `direction`, `sender_type`, `radio_code`, `radio_name`, `msg_type`,
                                   `content`, `duration`, `file_size`, `media_url`, `mime_type`, `sample_rate`, `area`,
                                   `longitude`, `latitude`, `accuracy`, `mentions`, `quote_content`, `is_read`,
                                   `is_favorite`, `sent_at`, `created_at`, `updated_at`, `deleted`)
VALUES (1001, 'M-SEED-0001', 'receive', 'radio', '03', '电台3', 'text', '本台中继链路已就绪，可转发话音。', NULL, NULL,
        NULL, NULL, NULL, NULL, NULL, NULL, NULL, '@电台1', NULL, 0, 0, '2026-12-01 09:36:00', NOW(3), NOW(3), 0),
       (1002, 'M-SEED-0002', 'receive', 'radio', '03', '电台3', 'audio', 'PCM 话音 · 中继链路测试', '00:12', '96 KB',
        '', 'audio/wav', '8 kHz', NULL, NULL, NULL, NULL, '', NULL, 0, 0, '2026-12-01 09:38:00', NOW(3), NOW(3), 0),
       (1003, 'M-SEED-0003', 'receive', 'radio', '05', '电台5', 'location', NULL, NULL, NULL, NULL, NULL, NULL,
        '东海 5 号海域', 122.100000, 30.600000, '±15 m', '', NULL, 0, 0, '2026-12-01 09:54:00', NOW(3), NOW(3), 0);

-- 密钥库（仅元数据，不存明文密钥）
INSERT IGNORE INTO `crypto_key` (`id`, `key_type`, `key_version`, `file_name`, `status`, `created_at`, `updated_at`, `deleted`)
VALUES (201, 'TSK', '6', NULL, 'active', NOW(3), NOW(3), 0),
       (202, 'TEK', '6', NULL, 'active', NOW(3), NOW(3), 0);

-- 系统告警示例（顶部铃铛 / 告警弹窗）
INSERT IGNORE INTO `system_alarm` (`id`, `code`, `level`, `module`, `message`, `occurred_at`, `created_at`, `updated_at`,
                                   `deleted`)
VALUES (301, 'ERR_CONN', 'error', '网络通信', '目标电台 192.168.1.100 连接超时，请检查物理链路。',
        DATE_SUB(NOW(3), INTERVAL 20 MINUTE), NOW(3), NOW(3), 0),
       (302, 'ERR_AUTH', 'error', '安全认证', '传输保密密钥 TSK6 校验失败，重试次数达到上限。',
        DATE_SUB(NOW(3), INTERVAL 35 MINUTE), NOW(3), NOW(3), 0),
       (303, 'ERR_SYS', 'warn', '系统核心', '内存占用超过 85%，建议清理缓存或重启设备。',
        DATE_SUB(NOW(3), INTERVAL 45 MINUTE), NOW(3), NOW(3), 0);
