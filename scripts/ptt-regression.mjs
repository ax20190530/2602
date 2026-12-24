// 仅对独立测试库运行，会写入测试录音。Node 22 + 项目既有 ws 依赖。
import assert from 'node:assert/strict'
import { randomBytes, randomUUID } from 'node:crypto'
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
  const enable = async () => { send('voiceJoin', { token, device }); await take('voiceJoined') }
  if (join) await enable()
  return { send, get, take, socket, events, enable }
}
async function list(c) {
  const res = await (await c.get('/messages?msgType=audio&pageSize=50&pageNum=1')).json()
  assert.ok(res.data?.records, res.message)
  return res.data.records
}
async function speak(c) {
  const request = randomUUID()
  c.send('voiceStart',{request})
  const grant = await c.take('voiceGranted')
  assert.equal(grant.request,request)
  return grant
}
const frame = Buffer.from(Array.from({length:160},(_,i)=>i)).toString('base64')
try {
  const a=await client(), b=await client(), c=await client(), d=await client(false)
  const grant=await speak(a)
  for (const peer of [b,c]) assert.equal((await peer.take('voiceStart')).callId, grant.callId)
  b.send('voiceStart',{request:randomUUID()})
  assert.match((await b.take('voiceError')).message,/占用/)
  for (const seq of [0,0,2,1]) a.send('voiceFrame',{...grant,seq,frame})
  for (const peer of [b,c]) for (const seq of [0,1]) {
    const data=await peer.take('voiceFrame')
    assert.equal(data.seq,seq)
    assert.equal(data.frame,frame)
  }
  a.send('voiceStop',grant)
  a.send('voiceStop',grant)
  for(const peer of [a,b,c]) {
    await peer.take('voiceStop')
    const saved=await peer.take('voiceSaved')
    assert.equal(saved.callId,grant.callId)
    const detail=await (await peer.get('/messages/'+saved.id)).json()
    assert.equal(detail.data.mediaUrl,'/messages/voice/'+grant.callId)
    const denied=await (await d.get('/messages/'+saved.id)).json()
    assert.equal(denied.code,40401)
    assert.ok(!peer.events.some(e=>e.type==='voiceFrame'))
    const rows=(await list(peer)).filter(r=>r.mediaUrl?.endsWith(grant.callId))
    assert.equal(rows.length,1)
    assert.equal(rows[0].direction,peer===a?'send':'receive')
    const audio=Buffer.from(await (await peer.get(rows[0].mediaUrl)).arrayBuffer())
    assert.equal(audio.toString('ascii',0,4),'RIFF')
    assert.equal(audio.length,684)
    assert.equal(audio.readUInt32LE(24),8000)
    assert.equal(audio.readInt16LE(44+85*2),8)
  }
  assert.equal(d.events.length,0)
  assert.ok(!(await list(d)).some(r=>r.mediaUrl?.endsWith(grant.callId)))
  const unauthorized=await d.get('/messages/voice/'+grant.callId)
  assert.ok(!unauthorized.headers.get('content-type')?.startsWith('audio'))
  console.log('PASS multicast, exclusion, arbitration, ordering, duplicate stop, WAV, directions, access')
  const reverse=await speak(b)
  await a.take('voiceStart')
  await c.take('voiceStart')
  c.send('voiceLeave')
  await d.enable()
  b.send('voiceFrame',{...reverse,seq:0,frame})
  await a.take('voiceFrame')
  b.socket.close()
  assert.equal((await a.take('voiceStop')).interrupted,true)
  await a.take('voiceSaved')
  for(const peer of [c,d]) {
    assert.ok(!peer.events.some(e=>e.type==='voiceFrame'))
    assert.ok(!(await list(peer)).some(r=>r.mediaUrl?.endsWith(reverse.callId)))
  }
  assert.ok((await list(a)).find(r=>r.mediaUrl?.endsWith(reverse.callId)).content.includes('中断'))
  const short=await speak(d)
  d.send('voiceStop',short)
  await d.take('voiceStop')
  assert.ok(!(await list(d)).some(r=>r.mediaUrl?.endsWith(short.callId)))
  console.log('PASS reverse, leave, late join, disconnect, interrupted archive, empty call')
} finally { clients.forEach(s=>s.close()) }
