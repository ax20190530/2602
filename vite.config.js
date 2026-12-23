import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'
import { fileURLToPath, URL } from 'node:url'
import path from 'path' // ✅ 必须加上这行，否则下面的 rewrite 会报错！

import { voiceSignaling } from './scripts/voice-signaling.mjs'

export default defineConfig({
  plugins: [vue(), voiceSignaling()],
  resolve: {
    alias: {
      '@': fileURLToPath(new URL('./src', import.meta.url))
    }
  },
  server: {
    host: '0.0.0.0',
    strictPort: true,
    port: 8000,
    open: true,
    cors: true,
    proxy: {
      // 拦截以 /api 开头的请求，去掉前缀后转发到后端根路径
      '/api': {
        target: 'http://192.168.0.109:7070',
        changeOrigin: true,
        rewrite: (path) => path.replace(/^\/api/, '')
      },
      // 拦截 /ws 开头的 WebSocket 请求
      '/ws': {
        target: 'ws://192.168.0.109:7070',
        ws: true,
        changeOrigin: true
      }
    }
  }
})