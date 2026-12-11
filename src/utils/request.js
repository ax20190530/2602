import axios from 'axios'
import { ElMessage } from 'element-plus'

// 创建 axios 实例
const service = axios.create({
    baseURL: import.meta.env.VITE_API_BASE_URL || '/api', // 从环境变量读取，默认 /api
    timeout: 10000, // 请求超时时间
})

// 请求拦截器
service.interceptors.request.use(
    (config) => {
        // 可以在这里统一添加 Token (根据你系统的实际情况)
        const token = localStorage.getItem('token')
        if (token) {
            config.headers['Authorization'] = `Bearer ${token}`
        }
        return config
    },
    (error) => {
        return Promise.reject(error)
    }
)

// 响应拦截器
service.interceptors.response.use(
    (response) => {
        const res = response.data

        // 假设后端约定的成功状态码是 code === 200 或 0
        if (res.code && res.code !== 200 && res.code !== 0) {
            ElMessage.error(res.message || '请求失败')

            // 处理特定错误码（如 Token 过期）
            if (res.code === 401) {
                // 触发登出逻辑
            }
            return Promise.reject(new Error(res.message || 'Error'))
        } else {
            // 直接返回核心数据，剥离 axios 的外层
            return res.data !== undefined ? res.data : res
        }
    },
    (error) => {
        // 处理 HTTP 异常状态码
        let message = error.message
        if (error.response) {
            switch (error.response.status) {
                case 404: message = '请求的资源不存在'; break
                case 500: message = '服务器内部错误'; break
                case 502: message = '网关错误'; break
                case 503: message = '服务不可用'; break
            }
        } else if (message.includes('timeout')) {
            message = '请求超时，请检查网络'
        }

        ElMessage.error(message)
        return Promise.reject(error)
    }
)

export default service