package com.sincgars.console.common.api;

/**
 * 统一结果码。
 *
 * <p>数值与前端 src/api/http.js 中的 ERROR_TEXT 约定完全一致：
 * 0 表示成功，其余为业务错误码，前端依据 code 做统一提示。</p>
 */
public enum ResultCode {

    SUCCESS(0, "成功"),
    BAD_REQUEST(40001, "请求内容不完整"),
    UNAUTHORIZED(40101, "登录已失效，请重新登录"),
    NOT_FOUND(40401, "资源不存在"),
    CONFLICT(40901, "请求冲突，请稍后再试"),
    PARAM_ERROR(42201, "参数校验失败"),
    SERVER_ERROR(50001, "服务器内部错误");

    private final int code;
    private final String message;

    ResultCode(int code, String message) {
        this.code = code;
        this.message = message;
    }

    public int getCode() {
        return code;
    }

    public String getMessage() {
        return message;
    }
}
