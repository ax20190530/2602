// 仅用于两个隔离测试库。下层为 TCP 契约测试替身，绝不导入生产构建。
import { strict as assert } from 'node:assert'
import { createServer } from 'node:net'
import { createInterface } from 'node:readline'
import { randomBytes, randomUUID } from 'node:crypto'
import { setTimeout as wait } from 'node:timers/promises'
import { station as client, until } from './dual-client.mjs'
const password = process.env.PTT_TEST_PASSWORD
if (!password) throw Error('请指定隔离测试库 PTT_TEST_PASSWORD')
const write = (socket, body) => socket.write(JSON.stringify(body)+'\n')
function station(index) {
  const state = client(index,password)
  for (const role of ['send','recv']) {
    createServer(socket => {
      state[role] = socket
      socket.on('error',()=>{})
      createInterface({input:socket}).on('line',str=>{
        const cmd = JSON.parse(str)
        const {id,type,networkId,mode,revision,callId,seq,frame,payload} = cmd
        if (type==='configure') {
          state[role+'Mode']=mode
          state.source=networkId
          const ack = {...cmd,type:'configured',networkId:state.wrong===role?'88':networkId,role,ok:true}
          if (state.fault && role==='recv') state.fault(socket,ack)
          else write(socket,ack)
          return
        }
        if (type==='status') return write(socket,{type,id,payload:{fpgaConnected:true}})
        assert.equal(role,'send')
        const peer = state.peer
        const signal = event => {
          if (state.drop || peer.recvMode!==state.sendMode) return
          write(peer.recv,event)
          if (state.duplicate) write(peer.recv,event)
        }
        if (type==='txData') {
          state.sent++
          const buf=Buffer.from(payload,'base64')
          if (state.corrupt && buf[4]===3) buf[buf.length-5]^=1
          signal({type:'rxPacket',payload:buf.toString('base64')})
          setTimeout(()=>write(socket,{type:'txDataResult',id,ok:true,bytes:buf.length,frames:1}),state.delay || 2)
        } else if (type==='voiceStart') {
          state.frames=0
          signal({type:'rxVoiceStart',callId,radioCode:state.source})
          write(socket,{type:'voiceStarted',id,callId})
        } else if (type==='voiceFrame') {
          state.frames++
          signal({type:'rxVoiceFrame',callId,seq,frame})
        } else if (type==='voiceEnd') {
          signal({type:'rxVoiceEnd',callId,frames:state.frames})
          write(socket,{type:'voiceResult',id,callId,ok:true,frames:state.frames,alawBytes:160*state.frames})
        } else throw Error(type)
      })
    }).listen(19700+index*10+(role==='recv'?1:0),'127.0.0.1')
  }
  return state
}
const a = station(1), b = station(2)
a.peer=b; b.peer=a
await until(()=>a.recv&&a.send&&b.recv&&b.send,'两站四节点')
await Promise.all([a.connect(),b.connect()])
const send = (fail=false)=>a.api('/messages',{msgType:'text',content:'@电台2 '+randomUUID()},'POST',fail)
for (const role of ['recv','send']) {
  a.wrong=role
  await a.configure('data')
  await wait(120)
  assert.equal((await a.api('/radio/station')).ready,false)
  await send(true)
}
assert.equal(a.sent,0)
a.wrong=null
for (const patch of [{channel:7},{mode:'voice'},{revision:0},{role:'send'},{rateBps:null},{ok:'true'}]) {
  a.fault=(sock,ack)=>write(sock,{...ack,...patch})
  await a.configure('data')
  await until(async()=> (await a.api('/radio/station')).reason.includes('回执不匹配'),'参数不符')
  await send(true)
}
let late
a.fault=(sock,ack)=>{late=()=>write(sock,ack)}
await a.configure('data')
await until(async()=> (await a.api('/radio/station')).reason.includes('超时'),'单方确认超时')
late()
await wait(100)
await send(true)
a.fault=null
await a.configure('data')
write(a.recv,{type:'configurationLost',role:'recv'})
await until(async()=> !(await a.api('/radio/station')).ready,'运行期失效')
await send(true)
const old=a.recv
a.recv.destroy()
await until(()=>a.recv!==old,'重连')
await until(async()=> (await a.api('/radio/station')).ready,'重连后双确认')
assert.equal(a.sent,0)
console.log('PASS 信道、模式、版本、角色、缺项、假成功、超时迟到、运行期失效和重连')
await a.configure('data')
await b.configure('voice')
assert.equal((await a.api('/config/work')).networkId,'01')
await send()
await wait(120)
assert.ok(!b.events.some(e=>e.type==='attachmentSaved'))
await b.configure('data')
console.log('PASS 双节点错误回执拒发、配置持久化、不同模式无假接收')
a.duplicate=true
const text=await send()
const got=await b.api('/messages/'+(await b.take('attachmentSaved')).id)
assert.equal(got.content,text.content)
assert.equal(got.radioCode,'01')
await wait(150)
assert.ok(!b.events.some(e=>e.type==='attachmentSaved'))
assert.ok(!a.events.some(e=>e.type==='attachmentSaved'))
await a.api('/messages',{msgType:'location',latitude:31,longitude:122,area:'测试站'})
assert.equal((await b.api('/messages/'+(await b.take('attachmentSaved')).id)).msgType,'location')
console.log('PASS 报文位置、来源台号、重复包去重、无发送端回环')
const upload=(type,body,fail=false)=>a.api('/messages/attachments?name=test.bin&type='+type,body,'POST',fail)
for (const type of ['image','video','file','audio']) {
  const bytes=randomBytes(type==='image'?51200:3089)
  const file=await upload(type,bytes)
  const remote=await b.api('/messages/'+(await b.take('attachmentSaved')).id)
  assert.deepEqual(await b.api(remote.mediaUrl),bytes)
  assert.deepEqual(await a.api(file.mediaUrl),bytes)
  assert.equal(remote.msgType,type)
  assert.ok(b.events.some(e=>e.type==='transfer'&&e.payload.status==='done'&&e.payload.bytes===bytes.length))
}
console.log('PASS 四类附件含 50 KB、双方原件一致、真实接收进度')
a.duplicate=false
a.corrupt=true
await upload('file',randomBytes(4133))
await wait(150)
assert.ok(!b.events.some(e=>e.type==='attachmentSaved'))
a.corrupt=false
a.delay=70
a.events=[]
const pending=upload('file',randomBytes(40000),true)
const state=await a.take('transfer')
await a.api('/config/work',{...await a.api('/config/work'),messageMode:'voice'},'PUT',true)
a.emit('voiceStart',{request:randomUUID()})
await a.take('voiceError')
await a.api('/messages/attachments/'+state.id+'/cancel',{})
assert.match(await pending,/取消/)
console.log('PASS 损坏分片无完成记录、文件占用防抢发、取消后释放')
await wait(150)
await Promise.all([a.configure('voice'),b.configure('voice')])
for (const [src,dst] of [[a,b],[b,a]]) {
  const request=randomUUID()
  src.emit('voiceStart',{request})
  const {callId}=await src.take('voiceGranted')
  await dst.take('voiceStart')
  dst.emit('voiceStart',{request:randomUUID()})
  await dst.take('voiceError')
  for (let i=0;i<6;i++) src.emit('voiceFrame',{request,callId,seq:i,frame:randomBytes(160).toString('base64')})
  await dst.take('voiceFrame')
  src.emit('voiceStop',{request})
  await dst.take('voiceStop')
  const download=async s=>s.api((await s.api('/messages/'+(await s.take('voiceSaved')).id)).mediaUrl)
  const l=await download(src),r=await download(dst)
  assert.equal(l.length,44+6*320)
  assert.deepEqual(l,r)
}
console.log('PASS 两站双向发话、半双工、收发双方实际录音读回')
if (!process.env.KEEP_STATIONS) process.exit(0)
