/**
 * 认证接口（Spring Boot）
 * ------------------------------------------------------------------
 * 统一走 src/api/http.js 的实例，返回值已解包 { code, message, data }。
 */
import { request } from './http'

/**
 * 登录 POST /auth/login
 * @param {{username:string,password:string}} payload
 * @returns {Promise<{token:string,tokenType:string,expiresIn:number,user:{id:number,username:string,realName:string,role:string,radioCode:string|null}}>}
 */
export function login(payload) {
    return request({ url: '/auth/login', method: 'post', data: payload })
}

/** 当前登录用户 GET /auth/me */
export function currentUser() {
    return request({ url: '/auth/me' })
}

/** 退出登录 POST /auth/logout（后端仅作占位，不维护会话） */
export function logout() {
    return request({ url: '/auth/logout', method: 'post' })
}
