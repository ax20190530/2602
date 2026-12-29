// Only HTTP and WebSocket clients. No bridge listeners or injected events.
import { strict as assert } from 'node:assert'
import { randomBytes } from 'node:crypto'
import { setTimeout as wait } from 'node:timers/promises'
import WebSocket from 'ws'
export async function until(check, label) {
  for (let i = 0; i < 200; ++i) {
    const result = await check()
    if (result) return result
    await wait(35)
  }
  throw Error('等待超时 '+label)
}
export function station(index, password) {
  const state = { index, events: [], sent: 0 }
  const base = 'http://127.0.0.1:' + (18700+index)
  const device = randomBytes(32).toString('hex')
  let token
  state.api = async (url, data, method = data ? 'POST':'GET', fail = false) => {
    const raw = Buffer.isBuffer(data)
    const r = await fetch(base + url, { method, headers: {
      Authorization: token ? 'Bearer '+token : '', 'X-Voice-Device':device,
      'Content-Type': raw ? 'application/octet-stream' : 'application/json'
    }, body: raw ? data : JSON.stringify(data) })
    if (r.headers.get('content-type')?.includes('application/json')) {
      const result = await r.json()
      if (fail) { assert.notEqual(result.code, 0, url); return result.message }
      assert.equal(result.code, 0, url+' '+result.message)
      return result.data
    }
    assert.equal(r.status,200)
    return Buffer.from(await r.arrayBuffer())
  }
  state.take = type => until(() => {
    const i = state.events.findIndex(event => event.type===type)
    return i<0 ? false : state.events.splice(i,1)[0]
  },type).then(e=>e.payload)
  state.connect = async () => {
    token = (await state.api('/auth/login',{username:'operator',password})).token
    const socket = new WebSocket(base.replace('http','ws')+'/socket')
    socket.on('message', m=>state.events.push(JSON.parse(m)))
    await new Promise(resolve=>socket.once('open',resolve))
    state.emit=(type,payload)=>socket.send(JSON.stringify({type,payload}))
    state.emit('attachmentJoin',{token,device})
    assert.ok(await state.take('attachmentJoined'))
    state.emit('voiceJoin',{token,device})
    await state.take('voiceJoined')
  }
  state.configure = async mode => {
    const cfg = await state.api('/config/work')
    await state.api('/config/work',{...cfg,messageMode:mode,networkId:'0'+index},'PUT')
    if (!state.wrong && !state.fault) await state.ready(mode)
  }
  state.ready = mode => until(async()=>{
    const status = await state.api('/radio/station')
    return status.ready && status.networkId==='0'+index && status.mode===mode
  },'双确认')
  return state
}
