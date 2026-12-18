import { createRouter, createWebHashHistory } from 'vue-router'
import { useAuthStore } from '@/store/auth'
import { startLoading, stopLoading } from '@/composables/useGlobalLoading'

const APP_NAME = 'SINCGARS 电台软件系统'

const routes = [
    { path: '/', redirect: '/login' },
    {
        path: '/login',
        name: 'login',
        component: () => import('@/views/LoginView.vue'),
        meta: { public: true, title: `登录 · ${APP_NAME}` },
    },
    {
        path: '/console',
        name: 'console',
        component: () => import('@/views/ConsoleView.vue'),
        meta: { requiresAuth: true, role: 'operator', title: `通信指挥终端 · ${APP_NAME}` },
    },
    {
        path: '/admin',
        name: 'admin',
        component: () => import('@/views/AdminView.vue'),
        meta: { requiresAuth: true, role: 'admin', title: `跳频集与密钥管理 · ${APP_NAME}` },
    },
    {
        path: '/manuals',
        name: 'manuals',
        component: () => import('@/views/ManualAssistantView.vue'),
        meta: { requiresAuth: true, title: `AI 手册问答 · ${APP_NAME}` },
    },
    {
        path: '/403',
        name: 'forbidden',
        component: () => import('@/views/ForbiddenView.vue'),
        meta: { requiresAuth: true, title: `无访问权限 · ${APP_NAME}` },
    },
    { path: '/:pathMatch(.*)*', redirect: '/' },
]

const router = createRouter({
    history: createWebHashHistory(),
    routes,
})

router.beforeEach((to) => {
    const auth = useAuthStore()
    document.title = to.meta.title || APP_NAME
    // 进入路由即显示加载遮罩，等异步组件就绪后由 afterEach 关闭
    startLoading('route', '正在载入页面…')

    if (to.name === 'login') {
        return auth.isAuthenticated ? auth.landingPath : true
    }

    if (to.meta.requiresAuth && !auth.isAuthenticated) {
        return { name: 'login', query: { redirect: to.fullPath } }
    }

    if (to.meta.role && auth.role !== to.meta.role) {
        return { name: 'forbidden' }
    }

    return true
})

router.afterEach(() => {
    stopLoading('route')
})

// 路由懒加载失败等异常也要关闭遮罩，避免卡死
router.onError(() => {
    stopLoading('route')
})

export default router
