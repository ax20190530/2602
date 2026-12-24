// 仅对独立测试库运行，会写入测试附件。Node 22 + 项目既有 ws 依赖。
import assert from 'node:assert/strict'
import { randomBytes } from 'node:crypto'
import { setTimeout as wait } from 'node:timers/promises'
import WebSocket from 'ws'

const base = process.env.PTT_TEST_URL
assert.match(base || '', /^http:\/\/127\.0\.0\.1:\d+$/)
const login = await fetch(base + '/auth/login', {
  method: 'POST', headers: { 'Content-Type': 'application/json' },
  body: JSON.stringify({ username: 'operator', password: process.env.PTT_TEST_PASSWORD }),
}).then(r => r.json())
assert.ok(login.data?.token, login.message)
const token = login.data.token
const clients = []
async function client(join = true) {
  const device = randomBytes(32).toString('hex')
  const socket = new WebSocket(base.replace('http','ws') + '/socket')
  const events = []
  const send = (type, payload = {}) => socket.send(JSON.stringify({ type, payload }))
  const get = path => fetch(base + path, { headers: { Authorization: 'Bearer ' + token, 'X-Voice-Device': device } })
  const take = async type => {
    for (let i=0; i<150; i++) {
      const idx = events.findIndex(e => e.type === type)
      if (idx >= 0) return events.splice(idx, 1)[0].payload
      await wait(20)
    }
    throw new Error('timeout ' + type + ' events ' + events.map(e=>e.type).slice(0,10))
  }
  socket.on('message', m=>events.push(JSON.parse(m)))
  await new Promise(resolve=>socket.once('open', resolve))
  clients.push(socket)
  if (join) {
    send('attachmentJoin', { token, device })
    assert.equal(await take('attachmentJoined'), true)
  }
  return { device, get, take, events }
}
try {
  const a = await client(), b = await client(), c = await client(), outsider = await client(false)
  const upload = (peer, type, body) => fetch(base + '/messages/attachments?' + new URLSearchParams({type, name:'同名 附件+1.bin'}), {
    method:'POST', body, headers:{ Authorization:'Bearer ' + token, 'X-Voice-Device':peer.device, 'Content-Type':'application/octet-stream' },
  }).then(r => r.json())
  const paths = new Set()
  for (const type of ['image','video','file','file']) {
    const original = randomBytes(131073 + paths.size)
    const sender = paths.size === 3 ? b : a
    const {data, message} = await upload(sender, type, original)
    assert.ok(data?.mediaUrl, message)
    assert.ok(!paths.has(data.mediaUrl))
    paths.add(data.mediaUrl)
    for (const peer of [a,b,c]) {
      const saved = await peer.take('attachmentSaved')
      const item = (await (await peer.get('/messages/' + saved.id)).json()).data
      assert.equal(item.direction, peer === sender ? 'send' : 'receive')
      assert.equal(item.content, '同名 附件+1.bin')
      assert.equal(item.msgType, type)
      assert.equal(item.mediaUrl, data.mediaUrl)
      const copy = Buffer.from(await (await peer.get(item.mediaUrl)).arrayBuffer())
      assert.ok(original.equals(copy))
      assert.equal((await (await outsider.get('/messages/' + saved.id)).json()).code, 40401)
    }
    assert.equal((await (await outsider.get(data.mediaUrl)).json()).code,40401)
    assert.ok(!outsider.events.some(e => e.type === 'attachmentSaved'))
  }
  assert.equal((await upload(a,'file',Buffer.alloc(0))).code,40001)
  assert.equal((await upload(a,'image',Buffer.alloc(20*1024*1024+1))).code,40001)
  console.log('PASS attachment public group, reverse, bytes, filenames, permissions, empty and oversized image')
} finally {
  for (const socket of clients) socket.close()
}
