<template>
    <router-view />
    <!-- 全局加载遮罩：路由切换与手动调用共用 -->
    <GlobalLoading />
</template>

<script setup>
import GlobalLoading from '@/components/common/GlobalLoading.vue'
</script>
