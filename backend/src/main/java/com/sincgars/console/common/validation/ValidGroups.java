package com.sincgars.console.common.validation;

/**
 * 参数校验分组：同一 DTO 在新增/修改场景下适用不同规则。
 */
public interface ValidGroups {

    interface Create {
    }

    interface Update {
    }
}
