<template>
  <section class="intercom" aria-label="PCM 话音对讲">
    <header><strong>PCM 话音对讲</strong><span v-if="station">本机 · 电台{{ station }}</span>
      <label><input type="checkbox" role="switch" :checked="enabled" :disabled="!station" @change="setMode($event.target.checked)"> 实时模式</label>
    </header>
    <div class="controls">
      <select v-model="target" aria-label="对讲电台" :disabled="!enabled || held || receiving">
        <option v-if="!peers.length" :value="null">等待对端开启实时模式</option>
        <option v-for="id in peers" :key="id" :value="id">电台{{ id }}</option>
      </select>
      <button class="ptt" :class="{ active: transmitting }" :disabled="!enabled || !target || !!receiving"
        @pointerdown.prevent="pointerDown" @pointerup="stop" @pointercancel="stop" @lostpointercapture="stop"
        @keydown.space.prevent="start" @keydown.enter.prevent="start" @keyup.space.prevent="stop" @keyup.enter.prevent="stop"
        @blur="stop" @contextmenu.prevent>{{ transmitting ? '正在讲话 · ' + seconds + ' 秒' : '按住讲话' }}</button>
      <span role="status">{{ receiving ? '正在接收 · 电台' + receiving : status }}</span>
    </div>
  </section>
</template>
<script setup>
import { ref, onMounted, onBeforeUnmount } from 'vue'
import workletUrl from './pcm-capture.js?url'
const emit = defineEmits(['text'])
const station = ref(null), peers = ref([]), target = ref(null), enabled = ref(false)
const held = ref(false), transmitting = ref(false), receiving = ref(null), seconds = ref(0), status = ref('已关闭')
let socket, context, stream, capture, source, timer, retry, disposed = false, generation = 0, requested = false, playbackTime = 0
function send(data) {
  if (socket?.readyState !== WebSocket.OPEN) return false
  socket.send(JSON.stringify(data))
  return true
}
function stop() {
  if (!held.value) return
  generation++
  held.value = transmitting.value = false
  if (requested) send({ type: 'stop' })
  requested = false
  clearInterval(timer)
  capture?.disconnect()
  source?.disconnect()
  stream?.getTracks().forEach(track => track.stop())
  capture = source = stream = null
  status.value = enabled.value ? '待机' : '已关闭'
}
function closeAudio() {
  stop()
  enabled.value = false
  receiving.value = null
  context?.close().catch(() => {})
  context = null
  playbackTime = 0
  status.value = '已关闭'
}
async function setMode(on) {
  if (!on) { closeAudio(); send({ type: 'mode', enabled: false }); return }
  try {
    enabled.value = true
    const ctx = new AudioContext({ sampleRate: 16000 })
    context = ctx
    await ctx.resume()
    await ctx.audioWorklet.addModule(workletUrl)
    if (ctx !== context) return
    send({ type: 'mode', enabled: true })
    status.value = '待机'
  } catch { closeAudio(); status.value = '无法启用音频，请使用 localhost 或 HTTPS' }
}
function pointerDown(e) {
  if (e.button !== 0 || held.value) return
  e.currentTarget.setPointerCapture(e.pointerId)
  start()
}
async function start() {
  if (held.value || !enabled.value || !target.value || receiving.value) return
  const token = ++generation
  held.value = true
  status.value = '准备麦克风'
  try {
    const local = await navigator.mediaDevices.getUserMedia({ audio: true })
    if (token !== generation) { local.getTracks().forEach(track => track.stop()); return }
    stream = local
    source = context.createMediaStreamSource(local)
    capture = new AudioWorkletNode(context, 'pcm-capture')
    capture.port.onmessage = ({ data }) => {
      if (token === generation && transmitting.value && socket?.readyState === WebSocket.OPEN && socket.bufferedAmount < 16000) socket.send(data)
    }
    source.connect(capture)
    capture.connect(context.destination)
    requested = send({ type: 'start', to: target.value })
    if (!requested) throw Error()
  } catch { if (token === generation) { stop(); status.value = '无法开始讲话，请检查麦克风和连接' } }
}
function receive({ data }) {
  if (data instanceof ArrayBuffer) {
    if (!receiving.value || !context || data.byteLength !== 640) return
    const buffer = context.createBuffer(1, 320, 16000)
    buffer.copyToChannel(Float32Array.from(new Int16Array(data), n => n / 32768), 0)
    const player = context.createBufferSource()
    player.buffer = buffer
    player.connect(context.destination)
    playbackTime = Math.max(playbackTime, context.currentTime)
    if (playbackTime - context.currentTime > 0.18) return
    player.start(playbackTime)
    playbackTime += buffer.duration
    return
  }
  const msg = JSON.parse(data)
  if (msg.type === 'text') emit('text', msg)
  if (msg.type === 'roster') {
    station.value = msg.id
    peers.value = msg.ready.filter(id => id !== msg.id)
    if (!peers.value.includes(target.value)) target.value = peers.value[0] ?? null
  }
  if (msg.type === 'granted' && held.value && requested) {
    transmitting.value = true
    status.value = '发射中'
    seconds.value = 0
    const started = performance.now()
    timer = setInterval(() => { seconds.value = Math.floor((performance.now() - started) / 1000) }, 200)
  }
  if (msg.type === 'receive') { receiving.value = msg.from; playbackTime = 0 }
  if (msg.type === 'busy') { stop(); status.value = '对端忙或未开启实时模式' }
  if (msg.type === 'end') { stop(); receiving.value = null }
}
function connect() {
  const url = new URL('/voice-signal', location.href)
  url.protocol = location.protocol === 'https:' ? 'wss:' : 'ws:'
  socket = new WebSocket(url)
  socket.binaryType = 'arraybuffer'
  socket.onmessage = receive
  socket.onclose = () => {
    station.value = target.value = null
    peers.value = []
    closeAudio()
    if (!disposed) retry = setTimeout(connect, 2000)
  }
}
function hide() { if (document.hidden) stop() }
onMounted(() => { connect(); window.addEventListener('blur', stop); document.addEventListener('visibilitychange', hide) })
onBeforeUnmount(() => { disposed = true; clearTimeout(retry); closeAudio(); socket?.close(); window.removeEventListener('blur', stop); document.removeEventListener('visibilitychange', hide) })
defineExpose({ sendText: (content, targets) => send({ type: 'text', content, targets }) })
</script>
<style scoped>
.intercom { flex: none; padding: 10px 16px; border-top: 2px solid var(--brand-color); background: var(--panel-bg); }
header, .controls { display: flex; align-items: center; flex-wrap: wrap; gap: 8px 14px; }
header { margin-bottom: 8px; }
header label { margin-left: auto; }
header span, .controls span { font-size: 12px; }
.ptt { min-width: 128px; padding: 8px 16px; border: 0; border-radius: 4px; background: var(--brand-color, #16739b); color: white; font-weight: 600; touch-action: none; user-select: none; }
.ptt.active { background: #a34822; }
.ptt:disabled { opacity: .55; }
</style>
