package com.sincgars.console.module.user.controller;

import com.sincgars.console.common.api.PageResult;
import com.sincgars.console.common.api.R;
import com.sincgars.console.common.validation.ValidGroups;
import com.sincgars.console.module.user.dto.PasswordResetRequest;
import com.sincgars.console.module.user.dto.UserQuery;
import com.sincgars.console.module.user.dto.UserSaveRequest;
import com.sincgars.console.module.user.entity.SysUser;
import com.sincgars.console.module.user.service.SysUserService;
import io.swagger.v3.oas.annotations.Operation;
import io.swagger.v3.oas.annotations.Parameter;
import io.swagger.v3.oas.annotations.tags.Tag;
import jakarta.validation.Valid;
import org.springframework.validation.annotation.Validated;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * 用户管理接口。
 */
@Tag(name = "用户管理", description = "系统用户的分页查询、新增、修改、重置密码与删除")
@RestController
@RequestMapping("/users")
public class UserController {

    private final SysUserService userService;

    public UserController(SysUserService userService) {
        this.userService = userService;
    }

    @Operation(summary = "分页查询用户", description = "按角色、状态与关键字分页检索系统用户")
    @GetMapping
    public R<PageResult<SysUser>> page(@Valid UserQuery query) {
        return R.ok(userService.pageUsers(query));
    }

    @Operation(summary = "获取用户详情", description = "根据主键查询单个系统用户")
    @GetMapping("/{id}")
    public R<SysUser> detail(@Parameter(description = "用户主键 ID") @PathVariable Long id) {
        return R.ok(userService.getByIdOrThrow(id));
    }

    @Operation(summary = "新增用户", description = "创建系统用户，新增时密码必填")
    @PostMapping
    public R<SysUser> create(@Validated(ValidGroups.Create.class) @RequestBody UserSaveRequest request) {
        return R.ok(userService.createUser(request));
    }

    @Operation(summary = "修改用户", description = "根据主键更新用户信息，不允许修改密码")
    @PutMapping("/{id}")
    public R<SysUser> update(@Parameter(description = "用户主键 ID") @PathVariable Long id,
                             @Validated(ValidGroups.Update.class) @RequestBody UserSaveRequest request) {
        return R.ok(userService.updateUser(id, request));
    }

    @Operation(summary = "重置密码", description = "将指定用户密码重置为新密码")
    @PutMapping("/{id}/password")
    public R<Void> resetPassword(@Parameter(description = "用户主键 ID") @PathVariable Long id,
                                 @Valid @RequestBody PasswordResetRequest request) {
        userService.resetPassword(id, request.getPassword());
        return R.ok();
    }

    @Operation(summary = "删除用户", description = "根据主键逻辑删除系统用户")
    @DeleteMapping("/{id}")
    public R<Void> delete(@Parameter(description = "用户主键 ID") @PathVariable Long id) {
        userService.deleteUser(id);
        return R.ok();
    }
}
