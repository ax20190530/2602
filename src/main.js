import { createApp } from 'vue'
import { createPinia } from 'pinia'
import ElementPlus from 'element-plus'
import 'element-plus/dist/index.css'
import App from './App.vue'
import router from './router'
import './styles/index.css'
import zhCn from "element-plus/es/locale/lang/zh-cn";
import SvgIcon from "@/components/SvgIcon/index.vue";
import "ol/ol.css";
import "ol-layerswitcher/dist/ol-layerswitcher.css";
import { loadRuntimeConfig } from '@/api/config'

const app = createApp(App)
app.component("svg-icon", SvgIcon);
app.use(createPinia())
app.use(router)
app.use(ElementPlus, {
  locale: zhCn,
});
// 先加载运行期接口配置（/config/web.json），再挂载应用，避免首屏请求打到默认地址
loadRuntimeConfig().finally(() => app.mount('#app'))
