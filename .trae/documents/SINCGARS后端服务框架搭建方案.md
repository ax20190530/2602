# SINCGARS 指挥终端 · 后端服务框架搭建方案

> 目标：在 `backend/` 下交付一套**可直接启动运行**的 Spring Boot 3.2 + MyBatis-Plus + MySQL 生产级骨架，严格 Controller / Service / Mapper / Entity 分层，并预置统一响应、全局异常、参数校验、跨域、请求日志、通用分页、多环境配置与 HikariCP。

***

## 一、方案摘要

| 维度   | 决策                                                                                      |
| ---- | --------------------------------------------------------------------------------------- |
| 技术栈  | Spring Boot 3.2.x + JDK 17（jakarta.\*）+ Maven                                           |
| 工程位置 | 与前端同级：`backend/`                                                                        |
| 持久层  | MyBatis-Plus 3.5.5（`mybatis-plus-spring-boot3-starter`）                                 |
| 数据库  | MySQL 8.0（DDL 兼容 5.7：不使用 CHECK / 函数索引）                                                  |
| 鉴权   | 预留 JWT 骨架（jjwt 0.12.x + 拦截器，不引入完整 Spring Security，仅用 `spring-security-crypto` 做 BCrypt） |
| 服务端口 | `8000`，`server.servlet.context-path=/api/v1`（与前端默认 `apiBaseUrl` 完全对齐）                   |
| 分层   | `controller → service(接口) → service.impl → mapper → entity` 单向依赖                        |
| 交付形态 | 8 张业务表 DDL + 种子数据 + 核心模块 CRUD + 通用能力，`mvn spring-boot:run` 一键启动                         |

***

## 二、现状分析（前端契约，方案据此对齐）

1. **接口前缀与端口**：[config.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/api/config.js) 默认 `http://127.0.0.1:8000/api/v1`；运行期可被 `public/config/web.json` 覆盖。
2. **响应信封**：[http.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/api/http.js) 的 `unwrap()` 判定 `body.code` 为数字且含 `data`，**`code !== 0` 即抛业务异常**；错误码语义已在前端定义：`40001 内容不完整 / 40101 鉴权失败 / 40401 不存在 / 40901 冲突 / 42201 参数校验失败 / 50001 服务端异常`。→ 后端统一响应码必须 `0 = 成功`，业务错误码沿用同一套数字。
3. **登录字段**：[auth.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/store/auth.js) 账号 `admin / JTRS@2026`（角色 admin）、`operator / OP@2026`（角色 operator，绑定 `R-0637-A`）。
4. **电台实体**：[useRadioChat.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/composables/useRadioChat.js) 的 `RADIO_SEED` 含 code/name/model/status/band/freq/rate/modulation/hopset/ber/keyMode/signal/lastOnline；[NetworkMap.vue](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/components/panels/NetworkMap.vue) 补充 ip/networkId/nodeId/longitude/latitude/content。
5. **消息实体**：[useRadioChat.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/composables/useRadioChat.js) 消息类型 `text/audio/image/video/location/system/date`，字段含 from(self/radio)、content、duration、size、src、mime、mentions、quote、favorited、isNew、timestamp；语音为 `8kHz/16kHz · 16bit · 单声道 · PCM`。
6. **管理端实体**：[AdminView.vue](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/views/AdminView.vue) 含跳频集（标准/自定义、信道 01–07）与密钥库（TSK/TEK，密钥内容不回显）；[radio.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/api/radio.js) 含工作配置、网络配置、文件传输、配置请求。
7. **目录现状**：根目录无任何后端工程（仅有 `src/dist/public/docs/scripts`）。

***

## 三、目录结构（交付物全景）

```
backend/
├── pom.xml
├── .gitignore
└── src/main/
    ├── java/com/sincgars/console/
    │   ├── SinCgarsApplication.java              # @SpringBootApplication + @MapperScan
    │   ├── common/
    │   │   ├── api/R.java                        # 统一响应 {code,message,data}
    │   │   ├── api/PageQuery.java                # 通用分页入参（pageNum/pageSize/keyword）
    │   │   ├── api/PageResult.java               # 通用分页出参
    │   │   ├── api/ResultCode.java               # 结果码枚举（0/40001/.../50001）
    │   │   ├── entity/BaseEntity.java            # id/createdAt/updatedAt/deleted
    │   │   ├── exception/BusinessException.java
    │   │   ├── exception/GlobalExceptionHandler.java
    │   │   ├── util/PageUtils.java               # IPage -> PageResult（含转换重载）
    │   │   ├── util/IpUtils.java                 # 多级代理头取真实 IP
    │   │   └── validation/ValidGroups.java       # Create / Update 校验分组
    │   ├── config/
    │   │   ├── MybatisPlusConfig.java            # 分页插件 + 乐观锁 + 防全表更新
    │   │   ├── MyMetaObjectHandler.java          # createdAt/updatedAt 自动填充
    │   │   ├── CorsConfig.java                   # CorsFilter（配置化白名单）
    │   │   └── WebMvcConfig.java                 # 注册日志/鉴权拦截器
    │   ├── interceptor/RequestLogInterceptor.java# 统一请求日志 + traceId(MDC)
    │   ├── security/
    │   │   ├── JwtProperties.java                # @ConfigurationProperties(prefix="jwt")
    │   │   ├── JwtUtils.java                     # 签发/解析/校验
    │   │   ├── LoginUser.java                    # 当前登录用户快照
    │   │   ├── UserContext.java                  # ThreadLocal 持有 LoginUser
    │   │   └── AuthInterceptor.java              # Bearer 校验 + 白名单
    │   └── module/
    │       ├── auth/controller/AuthController.java
    │       ├── auth/service/AuthService.java
    │       ├── auth/service/impl/AuthServiceImpl.java
    │       ├── auth/dto/LoginRequest.java
    │       ├── auth/dto/LoginResponse.java
    │       ├── user/entity/SysUser.java
    │       ├── user/mapper/SysUserMapper.java
    │       ├── user/service/SysUserService.java
    │       ├── user/service/impl/SysUserServiceImpl.java
    │       ├── user/controller/UserController.java
    │       ├── user/dto/UserQuery.java
    │       ├── user/dto/UserSaveRequest.java
    │       ├── radio/entity/RadioStation.java
    │       ├── radio/mapper/RadioStationMapper.java
    │       ├── radio/service/RadioStationService.java
    │       ├── radio/service/impl/RadioStationServiceImpl.java
    │       ├── radio/controller/RadioStationController.java
    │       ├── radio/dto/RadioQuery.java
    │       ├── radio/dto/RadioSaveRequest.java
    │       ├── message/entity/CommMessage.java
    │       ├── message/mapper/CommMessageMapper.java
    │       ├── message/service/CommMessageService.java
    │       ├── message/service/impl/CommMessageServiceImpl.java
    │       ├── message/controller/CommMessageController.java
    │       ├── message/dto/MessageQuery.java
    │       ├── message/dto/MessageSendRequest.java
    │       ├── device/entity/WorkConfig.java
    │       ├── device/entity/NetworkConfig.java
    │       ├── device/mapper/WorkConfigMapper.java
    │       ├── device/mapper/NetworkConfigMapper.java
    │       ├── device/service/DeviceConfigService.java
    │       ├── device/service/impl/DeviceConfigServiceImpl.java
    │       ├── device/controller/DeviceConfigController.java
    │       ├── transfer/entity/FileTransfer.java
    │       ├── transfer/mapper/FileTransferMapper.java
    │       ├── transfer/service/FileTransferService.java
    │       ├── transfer/service/impl/FileTransferServiceImpl.java
    │       ├── transfer/controller/FileTransferController.java
    │       ├── transfer/dto/TransferQuery.java
    │       └── device/dto/WorkConfigRequest.java / NetworkConfigRequest.java
    └── resources/
        ├── application.yml                       # 公共配置 + 默认激活 dev
        ├── application-dev.yml                   # 本地库 + SQL 日志 + 自动建表
        ├── application-test.yml                  # 测试库，日志 info
        ├── application-pro.yml                   # 环境变量注入 + 生产连接池
        ├── logback-spring.xml                    # 控制台 + 滚动文件 + 错误单独文件
        └── db/
            ├── schema.sql                        # 8 张表 DDL（IF NOT EXISTS）
            └── data.sql                          # 幂等种子数据（INSERT ... ON DUPLICATE KEY UPDATE）
```

> 说明：`hopset`（跳频集）与 `crypto_key`（密钥库）本期只交付 **建表 DDL**，不建 Java 类，留作后续管理端扩展；避免骨架期过度设计。

***

## 四、技术选型与关键决策

### 4.1 依赖（pom.xml）

* `spring-boot-starter-web`、`spring-boot-starter-validation`、`spring-boot-starter-aop`
* `mybatis-plus-spring-boot3-starter:3.5.5`
* `mysql-connector-j`（runtime）
* `lombok`（provided）
* `jjwt-api / jjwt-impl / jjwt-jackson : 0.12.5`
* `spring-security-crypto`（仅 BCryptPasswordEncoder，不引入 Security 过滤链）
* `spring-boot-starter-test`（test）
* `spring-boot-maven-plugin` + `maven-compiler-plugin`（Java 17）

### 4.2 统一响应与错误码（对齐前端 `unwrap()`）

```java
R.ok(data)            -> { "code": 0, "message": "成功", "data": ... }
R.fail(code, msg)     -> { "code": 42201, "message": "参数校验失败", "data": null }
```

* `ResultCode`：`SUCCESS(0)`、`BAD_REQUEST(40001)`、`UNAUTHORIZED(40101)`、`NOT_FOUND(40401)`、`CONFLICT(40901)`、`PARAM_ERROR(42201)`、`SERVER_ERROR(50001)`。
* **HTTP 状态策略**：业务错误与参数校验返回 **HTTP 200 + code 信封**（前端 `unwrap` 直接识别）；未登录/Token 失效返回 **HTTP 401 + code=40101**（前端已专门处理 401）；未捕获异常返回 **HTTP 500 + code=50001**。该策略在 `GlobalExceptionHandler` 内用 `ResponseEntity` 精确控制。
* 不引入 `ResponseBodyAdvice` 自动包信封，Controller 显式返回 `R<T>`，避免二次包装歧义。

### 4.3 分层与依赖约束

* Controller 只做参数接收/校验/调用 Service/返回 `R`，**不写业务逻辑、不注入 Mapper**。
* Service 接口继承 `IService<T>`，实现类继承 `ServiceImpl<Mapper, Entity>`；跨实体事务加 `@Transactional(rollbackFor = Exception.class)`。
* Mapper 继承 `BaseMapper<T>`，仅复杂查询写注解 `@Select` 或 XML（本期先用 QueryWrapper，无需 XML 目录）。
* Entity 继承 `BaseEntity`；DTO 与 Entity 分离，禁止 Controller 直接暴露 Entity 的写操作。

### 4.4 鉴权骨架（预留）

* `POST /auth/login` 校验 `sys_user` + BCrypt，签发 JWT（HS256，`jwt.secret ≥ 32 字节`，默认 120 分钟）。
* `AuthInterceptor` 解析 `Authorization: Bearer <token>`，写入 `UserContext`（`ThreadLocal`），`afterCompletion` 清理。
* 白名单：`/auth/login`、`/actuator/health`、`/error`，以及所有 `OPTIONS` 预检请求；其余 `/api/v1/**` 需登录。
* 不做细粒度 RBAC，`role` 已落库，后续可加注解式权限。

### 4.5 跨域

* `CorsConfig` 注册 `CorsFilter`：`allowedOriginPatterns` 从 `app.cors.allowed-origins` 读取（dev 为 `*`，pro 为显式域名列表），允许 `GET,POST,PUT,DELETE,OPTIONS`，`allowedHeaders=*`，`allowCredentials=true`，`maxAge=3600`。

### 4.6 统一请求日志

* `RequestLogInterceptor`：生成 `traceId` 放 MDC，记录 `method / URI / query / clientIp / user / status / cost(ms)`；对 `password`、`token` 等参数脱敏为 `***`。
* `logback-spring.xml`：控制台 + `logs/console.log`（滚动 30 天/单文件 100MB）+ `logs/error.log`（ERROR 独立）；`traceId` 进入日志 pattern。

### 4.7 分页通用封装

* `PageQuery`：`pageNum`（默认 1，`@Min(1)`）、`pageSize`（默认 10，`@Max(100)`）、`keyword`（可选）。
* `PageUtils.toPageResult(IPage<T>)` 与 `toPageResult(IPage<S>, Function<S,T>)`。
* `MybatisPlusConfig` 注册 `PaginationInnerInterceptor(DbType.MYSQL)` + `OptimisticLockerInnerInterceptor` + `BlockAttackInnerInterceptor`（防全表 update/delete）。

### 4.8 参数校验

* DTO 使用 jakarta 注解（`@NotBlank/@NotNull/@Size/@Min/@Max/@Pattern`）。
* 分组 `ValidGroups.Create / Update`，同一 DTO 支持新增/修改不同规则。
* Controller 类上 `@Validated`，入参 `@Validated(ValidGroups.Create.class)`。
* `GlobalExceptionHandler` 捕获 `MethodArgumentNotValidException` / `ConstraintViolationException` / `BindException`，汇总字段错误为 `42201`。

### 4.9 MySQL / HikariCP

* 公共：`url` 带 `useUnicode=true&characterEncoding=utf8mb4&serverTimezone=Asia/Shanghai&useSSL=false&allowPublicKeyRetrieval=true`。
* dev：`createDatabaseIfNotExist=true`，`maximum-pool-size=10 minimum-idle=2`，`spring.sql.init.mode=always`（自动执行 `schema.sql`/`data.sql`，幂等）。
* test：独立库 `sincgars_console_test`，池 15/5。
* pro：全部 `${DB_HOST:...}` 环境变量注入，池 `maximum-pool-size=30 minimum-idle=10 connection-timeout=30000 idle-timeout=600000 max-lifetime=1800000 validation-timeout=5000 keepalive-time=60000`，`sql.init.mode=never`。
* MyBatis-Plus 全局：`map-underscore-to-camel-case=true`、`id-type=assign_id`、逻辑删除 `deleted`（1 删除 / 0 正常）、`banner=false`。

***

## 五、数据库设计（schema.sql，8 张表）

统一约定：`ENGINE=InnoDB`、`DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci`、时间用 `DATETIME(3)`、主键 `BIGINT`（MyBatis-Plus 雪花 `ASSIGN_ID`，不设自增）、逻辑删除 `deleted TINYINT NOT NULL DEFAULT 0`。

### 5.1 `sys_user` 用户表

| 字段                                  | 类型                                      | 说明             |
| ----------------------------------- | --------------------------------------- | -------------- |
| id                                  | BIGINT PK                               | 雪花 ID          |
| username                            | VARCHAR(64) NOT NULL                    | 登录名            |
| password                            | VARCHAR(100) NOT NULL                   | BCrypt 密文      |
| real\_name                          | VARCHAR(64)                             | 姓名             |
| role                                | VARCHAR(32) NOT NULL DEFAULT 'operator' | admin/operator |
| radio\_code                         | VARCHAR(16) NULL                        | 绑定电台编号         |
| status                              | TINYINT NOT NULL DEFAULT 1              | 1 启用 / 0 禁用    |
| last\_login\_at                     | DATETIME NULL                           | 最近登录           |
| created\_at / updated\_at / deleted | 通用字段                                    |                |

索引：`UNIQUE uk_username(username)`、`KEY idx_role(role)`、`KEY idx_radio_code(radio_code)`。

### 5.2 `radio_station` 电台台站表

字段：`code`(UK,16)、`name`(64)、`model`(64)、`status`(16,默认 offline)、`ip`(45)、`network_id`(32)、`node_id`(32)、`band`(32)、`freq`(32)、`rate`(16)、`modulation`(16)、`hopset`(32)、`ber`(32)、`key_mode`(16)、`signal`(TINYINT 默认 0)、`longitude`(DECIMAL(10,6))、`latitude`(DECIMAL(10,6))、`last_online_at`(DATETIME)、`content`(VARCHAR(255)) + 通用字段。
索引：`UNIQUE uk_code(code)`、`KEY idx_status(status)`、`KEY idx_network_id(network_id)`。

### 5.3 `comm_message` 通信消息表

字段：`msg_no`(UK,48)、`direction`(8: send/receive)、`sender_type`(8: self/radio/system)、`radio_code`(16)、`radio_name`(64)、`msg_type`(16: text/audio/image/video/location/system)、`content`(TEXT)、`duration`(16)、`file_size`(16)、`media_url`(512)、`mime_type`(64)、`sample_rate`(16)、`area`(128)、`longitude`(DECIMAL(10,6))、`latitude`(DECIMAL(10,6))、`accuracy`(32)、`mentions`(VARCHAR(255))、`quote_content`(VARCHAR(500))、`is_read`(TINYINT 默认 0)、`is_favorite`(TINYINT 默认 0)、`sent_at`(DATETIME(3)) + 通用字段。
索引：`UNIQUE uk_msg_no(msg_no)`、`KEY idx_sent_at(sent_at)`、`KEY idx_radio_code(radio_code)`、`KEY idx_msg_type(msg_type)`、`KEY idx_read(is_read)`、`KEY idx_favorite(is_favorite)`。

### 5.4 `work_config` 工作配置表（单行，id=1）

字段：`waveform`(16)、`message_mode`(8: voice/data)、`rate_bps`(INT)、`radio_version`(16)、`fsk_deviation_khz`(TINYINT)、`join_mode`(16)、`channel`(TINYINT) + 通用字段。

### 5.5 `network_config` 网络配置表（单行，id=1）

字段：`ip`(45)、`netmask`(45)、`gateway`(45)、`mac`(32) + 通用字段。

### 5.6 `file_transfer` 文件传输表

字段：`transfer_no`(UK,48)、`direction`(8)、`mode`(8)、`node_id`(INT)、`file_name`(255)、`file_path`(512)、`total_bytes`(BIGINT)、`chunks`(INT)、`sent_chunks`(INT)、`state`(16)、`error_msg`(500)、`created_at`、`finished_at`。
索引：`UNIQUE uk_transfer_no`、`KEY idx_state(state)`、`KEY idx_created_at(created_at)`。

### 5.7 `hopset` 跳频集表（仅建表）

字段：`name`(64)、`channel_no`(TINYINT)、`type`(16: standard/custom)、`file_name`(255)、`freq_count`(INT)、`status`(16) + 通用字段；索引 `KEY idx_channel_no`。

### 5.8 `crypto_key` 密钥库表（仅建表，不存明文）

字段：`key_type`(8: TSK/TEK)、`key_version`(32)、`file_name`(255)、`status`(16) + 通用字段；索引 `KEY idx_key_type`。

### 5.9 种子数据（data.sql，幂等）

* `sys_user`：admin（BCrypt 密文对应 `JTRS@2026`）、operator（`OP@2026`，`radio_code='R-0637-A'`）。
* `radio_station`：R01–R05，字段与 [useRadioChat.js](file:///Users/wangjixiang/Documents/ChatGPT/2602重构/SINCGARS/src/composables/useRadioChat.js) `RADIO_SEED` 一致；另补 `R06`（本台 `R-0637-A`，经纬度取前端默认点）。
* `work_config` / `network_config`：各 1 条默认行。
* `comm_message`：3 条示例（text / audio / location），验证列表与分页。

***

## 六、接口清单（本期实现）

| 模块   | 方法与路径                                                                     | 说明                                                                 |
| ---- | ------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| 认证   | `POST /auth/login`                                                        | `{username,password}` → `{token,tokenType,expiresIn,user}`         |
| 认证   | `GET /auth/me`                                                            | 当前登录用户                                                             |
| 认证   | `POST /auth/logout`                                                       | 无状态，返回成功                                                           |
| 电台   | `GET /radios`                                                             | 分页：`keyword,status,networkId`                                      |
| 电台   | `GET /radios/list`                                                        | 全量（地图/下拉用）                                                         |
| 电台   | `GET /radios/online`                                                      | 在线列表                                                               |
| 电台   | `GET/POST/PUT/DELETE /radios/{id}`                                        | 标准 CRUD（新增/修改分组校验）                                                 |
| 消息   | `GET /messages`                                                           | 分页：`msgType,radioCode,keyword,favorite,readFlag,startTime,endTime` |
| 消息   | `GET /messages/{id}`                                                      | 详情                                                                 |
| 消息   | `POST /messages`                                                          | 发送（text/audio/image/video/location）                                |
| 消息   | `PUT /messages/{id}/read`                                                 | 标记已读                                                               |
| 消息   | `PUT /messages/{id}/favorite`                                             | 收藏/取消（`value=true/false`）                                          |
| 消息   | `DELETE /messages/{id}`、`DELETE /messages/batch`                          | 单删/批删                                                              |
| 设备配置 | `GET/PUT /config/work`、`GET/PUT /config/network`                          | 单行配置读写                                                             |
| 文件传输 | `GET /file-transfers`、`GET /file-transfers/{id}`                          | 分页/详情                                                              |
| 用户   | `GET /users`、`GET/POST/PUT/DELETE /users/{id}`、`PUT /users/{id}/password` | 管理端用户维护                                                            |

***

## 七、假设与边界

1. **DB 初始化**：dev 通过 `createDatabaseIfNotExist=true` + `spring.sql.init` 自动建库建表灌种子；test/pro 需人工执行 `db/schema.sql`。
2. **密码**：种子数据中的 BCrypt 密文在实现时用 `BCryptPasswordEncoder` 现场生成后写入 `data.sql`（成本因子 10），不存明文。
3. **文件/媒体**：`media_url` 仅存可访问地址，本期不做对象存储/本地落盘；前端现有 blob 逻辑不受影响。
4. **频谱**：实时频谱走 WebSocket 流，本期不落库，`spectrum` 相关不建表。
5. **RBAC**：只落 `role` 字段与登录态，不做接口级权限注解。
6. **接口文档**：不引入 springdoc（未在需求内），后续可加。
7. **前端联调**：后端端口/前缀/响应码已与前端契约完全对齐，前端无需改动即可联调（前端业务调用仍需在后续迭代把 mock 换成真实 API，不在本次范围）。
8. **编码**：Java 包名 `com.sincgars.console`，注释与提示文案用中文，与项目语言一致。

***

## 八、验证步骤（交付自检）

1. **编译**：`cd backend && mvn -q clean package -DskipTests` → `BUILD SUCCESS`。
2. **建库（可选）**：本地无 MySQL 时
   `docker run -d --name sincgars-mysql -e MYSQL_ROOT_PASSWORD=root -e MYSQL_DATABASE=sincgars_console -p 3306:3306 mysql:8.0`
3. **启动**：`mvn spring-boot:run`（默认 dev）→ 端口 `8000`，上下文 `/api/v1`，自动执行 `schema.sql`/`data.sql`。
4. **接口冒烟**：
   * `POST /api/v1/auth/login` body `{"username":"admin","password":"JTRS@2026"}` → `code=0` 且返回 `token`；
   * 携带 `Authorization: Bearer <token>` 请求 `GET /api/v1/radios?pageNum=1&pageSize=5` → `data.records` 长度 5、`data.total ≥ 5`；
   * 不带 Token 请求 `GET /api/v1/radios` → **HTTP 401** 且 `code=40101`；
   * `POST /api/v1/radios` 传空 `code` → **HTTP 200 + code=42201**，`message` 含字段错误；
   * `GET /api/v1/messages?msgType=audio` → 返回种子语音消息；
   * `OPTIONS /api/v1/radios` 预检 → 响应含 `Access-Control-Allow-Origin` 等头。
5. **日志**：`backend/logs/console.log` 存在，每条请求含 `traceId`、耗时与状态码；错误日志落 `logs/error.log`。
6. **表结构**：`SHOW TABLES` 得到 8 张表；`SHOW INDEX FROM comm_message` 校验索引齐全。
7. **分层检查**：Controller 无 Mapper 引用；Mapper 无业务逻辑；Service 实现类含 `@Transactional`。
