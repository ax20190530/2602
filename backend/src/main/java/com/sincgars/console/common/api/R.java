package com.sincgars.console.common.api;

import io.swagger.v3.oas.annotations.media.Schema;
import lombok.Data;

import java.io.Serializable;

/**
 * 统一 RESTful 响应信封：{@code { code, message, data }}。
 *
 * <p>前端 src/api/http.js 的 unwrap() 依据 {@code code === 0} 判定成功，
 * 因此成功码固定为 0，且 data 字段始终参与序列化（即使为 null），
 * 保证前端 {@code 'data' in body} 判断成立。</p>
 *
 * @param <T> 业务数据类型
 */
@Data
@Schema(description = "统一 RESTful 响应信封")
public class R<T> implements Serializable {

    @Schema(description = "业务状态码：0 表示成功", example = "0")
    private int code;

    @Schema(description = "提示信息", example = "操作成功")
    private String message;

    @Schema(description = "业务数据")
    private T data;

    public R() {
    }

    public R(int code, String message, T data) {
        this.code = code;
        this.message = message;
        this.data = data;
    }

    public static <T> R<T> ok() {
        return new R<>(ResultCode.SUCCESS.getCode(), ResultCode.SUCCESS.getMessage(), null);
    }

    public static <T> R<T> ok(T data) {
        return new R<>(ResultCode.SUCCESS.getCode(), ResultCode.SUCCESS.getMessage(), data);
    }

    public static <T> R<T> fail(ResultCode resultCode) {
        return new R<>(resultCode.getCode(), resultCode.getMessage(), null);
    }

    public static <T> R<T> fail(ResultCode resultCode, String message) {
        return new R<>(resultCode.getCode(), message, null);
    }

    public static <T> R<T> fail(int code, String message) {
        return new R<>(code, message, null);
    }
}
