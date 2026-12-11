package com.sincgars.console.common.util;

import com.baomidou.mybatisplus.core.metadata.IPage;
import com.sincgars.console.common.api.PageResult;

import java.util.List;
import java.util.function.Function;
import java.util.stream.Collectors;

/**
 * 分页结果转换工具。
 */
public final class PageUtils {

    private PageUtils() {
    }

    public static <T> PageResult<T> toPageResult(IPage<T> page) {
        return new PageResult<>(page.getRecords(), page.getTotal(), page.getCurrent(), page.getSize(), page.getPages());
    }

    public static <S, T> PageResult<T> toPageResult(IPage<S> page, Function<S, T> mapper) {
        List<T> records = page.getRecords().stream().map(mapper).collect(Collectors.toList());
        return new PageResult<>(records, page.getTotal(), page.getCurrent(), page.getSize(), page.getPages());
    }
}
