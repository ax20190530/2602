// 仅供局域网联调。证书及私钥由部署方提供，保存在项目和静态目录之外。
import { readFileSync } from 'node:fs'
import base from './vite.config.js'

const { LAN_TLS_CERT, LAN_TLS_KEY, LAN_BACKEND_PORT = '7070' } = process.env
if (!LAN_TLS_CERT || !LAN_TLS_KEY) throw new Error('请指定 LAN_TLS_CERT 和 LAN_TLS_KEY 文件路径')
const backend = '127.0.0.1:' + LAN_BACKEND_PORT

export default {
  ...base,
  preview: {
    host: '0.0.0.0',
    port: 8443,
    strictPort: true,
    open: false,
    cors: false,
    https: { cert: readFileSync(LAN_TLS_CERT), key: readFileSync(LAN_TLS_KEY) },
    proxy: {
      // 仅转发内网 XYZ 瓦片，浏览器凭证不发送给 HTTP 地图服务器。
      '/map/': {
        target: 'http://192.168.1.252:7050',
        changeOrigin: true,
        proxyTimeout: 10000,
        bypass(req) {
          if (!['GET', 'HEAD'].includes(req.method) ||
              !/^\/map\/v10\/\d{1,2}\/\d{1,7}\/\d{1,7}\.png$/.test(req.url)) return false
          req.headers = { host: req.headers.host, accept: 'image/png' }
        },
        rewrite: path => path.slice(4),
        configure(proxy) {
          proxy.on('proxyRes', response => {
            delete response.headers['set-cookie']
            delete response.headers.location
            response.headers['x-content-type-options'] = 'nosniff'
            response.headers['content-security-policy'] = "default-src 'none'; sandbox"
          })
        },
      },
      '/api': { ...base.server.proxy['/api'], target: 'http://' + backend },
      '^/(socket|spectrum)(\\?|$)': { target: 'ws://' + backend, ws: true, changeOrigin: true },
    },
  },
}
