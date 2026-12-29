// HTTP/WS clients only. Requires both Java stations and the C++ TCP lab.
import { strict as assert } from 'node:assert'
import { randomBytes, randomUUID } from 'node:crypto'
import { setTimeout as wait } from 'node:timers/promises'
import { station, until } from './dual-client.mjs'
const password=process.env.PTT_TEST_PASSWORD
assert.ok(password)
const [a,b]=[1,2].map(i=>station(i,password))
await Promise.all([a.connect(),b.connect()])
const text=src=>src.api('/messages',{msgType:'text',content:randomUUID()})
const upload=(src,type,data,fail=false)=>src.api('/messages/attachments?name=test.bin&type='+type,data,'POST',fail)
const received=async dst=>dst.api('/messages/'+(await dst.take('attachmentSaved')).id)
async function noReceipt() {
  await wait(450)
  assert.ok(!b.events.some(e=>['attachmentSaved','transfer','voiceStart','voiceSaved'].includes(e.type)))
}
await a.configure('data')
if (process.env.RECV2_OFFLINE) {
  assert.equal((await b.api('/radio/station')).ready,false)
  const previous=await b.api('/messages')
  await text(a)
  await upload(a,'file',randomBytes(3100))
  await noReceipt()
  assert.equal((await b.api('/messages')).total,previous.total)
  console.log('PASS 断开接收进程，文字和文件无虚假接收')
  process.exit(0)
}
await b.configure('voice')
await text(a)
await noReceipt()
assert.equal((await b.api('/radio/station')).mode,'voice')
await b.configure('data')
console.log('PASS 异模式无假接收，无自动切换')
for (const [src,dst] of [[a,b],[b,a]]) {
  const sent=await text(src)
  const got=await received(dst)
  assert.equal(got.content,sent.content)
  assert.equal(got.radioCode,'0'+src.index)
  await src.api('/messages',{msgType:'location',latitude:31,longitude:122,area:'隔离测试坐标'})
  assert.equal((await received(dst)).msgType,'location')
  for(const type of ['image','video','file','audio']) {
    const bytes=randomBytes(type==='image'?51200:3089)
    const local=await upload(src,type,bytes)
    const remote=await received(dst)
    assert.equal(remote.msgType,type)
    assert.deepEqual(await dst.api(remote.mediaUrl),bytes)
    assert.deepEqual(await src.api(local.mediaUrl),bytes)
    assert.ok(dst.events.some(e=>e.type==='transfer' && e.payload.status==='done' && e.payload.bytes===bytes.length))
  }
  console.log('PASS',src.index,'→',dst.index,'报文、位置、四类附件双端逐字节校验')
}
a.events=[]; b.events=[]
const pending=upload(a,'file',randomBytes(2097152),true)
const transfer=await a.take('transfer')
await a.api('/config/work',{...await a.api('/config/work'),messageMode:'voice'},'PUT',true)
a.emit('voiceStart',{request:randomUUID()})
await a.take('voiceError')
await a.api('/messages/attachments/'+transfer.id+'/cancel',{})
assert.match(await pending,/取消/)
await until(()=>b.events.some(e=>e.type==='transfer' && e.payload.status==='cancelled'),'接收取消')
assert.ok(!b.events.some(e=>e.type==='attachmentSaved'))
console.log('PASS 文件占用拒切换、拒抢发、取消释放')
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
process.exit(0)
