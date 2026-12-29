// Isolated browser regression only. Run against the two local test stations with a synthetic Chrome mic.
import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { readFileSync } from 'node:fs'
import { randomUUID } from 'node:crypto'
import { setTimeout as wait } from 'node:timers/promises'
const { chromium } = createRequire(import.meta.url)(process.env.PLAYWRIGHT_PATH || 'playwright')
const password = process.env.PTT_TEST_PASSWORD
assert.ok(password, 'Set PTT_TEST_PASSWORD for the isolated operator account')
const browser = await chromium.launch({ channel:'chrome', headless:true,
  args:['--use-fake-device-for-media-stream', '--use-fake-ui-for-media-stream'] })
const stations = []
const overlay = 'dialog.intercom-overlay[open]'
const players = '.records-table tbody .voice-player'
const errors = []
const all = fn => Promise.all(stations.map(fn))
async function login(i) {
  const context = await browser.newContext({viewport:{width:1800,height:1050},permissions:['microphone']})
  if (i===2 && process.env.TEST_PLAYBACK_FAILURE) {
    await context.addInitScript(()=>{
      const original=AudioContext.prototype.createBufferSource
      AudioContext.prototype.createBufferSource=function(){
        AudioContext.prototype.createBufferSource=original
        throw Error('test: playback unavailable')
      }
    })
  }
  const p = await context.newPage()
  p.setDefaultTimeout(9000)
  const s = {i,p,sources:0,starts:0,frames:0,saves:0}
  stations.push(s)
  const cdp = await context.newCDPSession(p)
  cdp.on('WebAudio.audioNodeCreated', ({node})=>{ if (/BufferSource/.test(node.nodeType)) s.sources++ })
  await cdp.send('WebAudio.enable')
  p.on('pageerror', e=>errors.push([i,e.message.slice(0,120)]))
  p.on('websocket', ws=>{
    if (!ws.url().includes('/socket')) return
    ws.on('framesent', ({payload})=>{ if (typeof payload==='string' && /"type":"voiceStart"/.test(payload)) s.starts++ })
    ws.on('framereceived', ({payload})=>{
      if (typeof payload!=='string') return
      if (/"type":"voiceFrame"/.test(payload)) s.frames++
      if (/"type":"voiceSaved"/.test(payload)) s.saves++
    })
  })
  await p.goto('http://127.0.0.1:'+(18710+i),{waitUntil:'domcontentloaded'})
  await p.locator('.channel-btn').filter({hasText:'操作员'}).click()
  await p.locator('[autocomplete=username]').fill('operator')
  await p.locator('[autocomplete=current-password]').fill(password)
  await p.locator('.submit-btn').click()
  await p.locator('.meta-chip').filter({hasText:'电台 ID 0'+i}).waitFor()
  return s
}
async function mode({p}, voice) {
  await p.locator('.mode-tab').nth(voice?1:0).click()
  await p.locator(voice?'.ptt-btn:enabled':'.composer-input textarea').waitFor()
  await p.locator('.station-state').waitFor({state:'hidden'})
  assert.equal(await p.locator('[aria-label="上传话音文件"]').isVisible(),!voice)
}
async function toggle({p}, value) {
  if (await p.locator('.live-mode.is-on').count() !== Number(value)) await p.locator('.live-mode .el-switch').click()
  assert.equal(await p.locator('.live-mode.is-on').count(),Number(value))
}
async function play(p) {
  const last = p.locator(players).last()
  await last.locator('.vp-toggle').click()
  await p.waitForFunction(sel=>{
    const audio = [...document.querySelectorAll(sel)].at(-1)?.querySelector('audio')
    return audio && audio.currentTime>0 && audio.duration>0 && !audio.error
  },players)
  await last.locator('button[aria-label="播放语音"]').waitFor()
}
async function talk(tx,rx,enabled) {
  const a=tx.p,b=rx.p
  const before=await all(async s=>({rows:await s.p.locator(players).count(), saves:s.saves}))
  const {frames,sources,starts}=rx
  const box=await a.locator('.ptt-btn').boundingBox()
  await a.mouse.move(box.x+box.width/2,box.y+box.height/2)
  await a.mouse.down()
  try {
    await a.locator('.ptt-btn.is-talking').waitFor()
    await b.locator('.head-state.is-rx').waitFor()
    if (enabled) {
      await b.locator(overlay).waitFor()
      assert.ok(await b.locator(overlay).evaluate(d=>d.matches(':modal')))
      await b.mouse.click(12,12)
      for (const key of ['Escape','Tab','Shift+Tab']) await b.keyboard.press(key)
      const bg=await b.locator('.radio-switch').boundingBox()
      await b.mouse.click(bg.x+8,bg.y+8)
      assert.ok(!await b.locator('.radio-switch-list').isVisible())
    }
    await b.keyboard.press('Space')
    await wait(650)
    assert.equal(await b.locator(overlay).isVisible(),enabled)
    assert.equal(await a.locator(overlay).isVisible(),false)
    assert.equal(await b.locator('.ptt-btn').isDisabled(),true)
    assert.equal(await b.locator('.mode-tab').first().isDisabled(),true)
    assert.equal(rx.starts,starts)
    assert.ok(rx.frames>frames,'no received audio frames')
    assert.equal(rx.sources>sources,enabled,'Web Audio playback')
  } finally { await a.mouse.up() }
  await b.locator(overlay).waitFor({state:'hidden'})
  await all(async (s,n)=>{
    await s.p.locator('.ptt-btn:enabled:not(.is-talking)').waitFor()
    await s.p.locator(players).nth(before[n].rows).waitFor()
    assert.equal(s.saves,before[n].saves+1)
    assert.equal(await s.p.locator(players).count(),before[n].rows+1)
  })
  if (!enabled) await play(b)
  console.log('PASS',tx.i+'→'+rx.i,enabled?'实时阻断和恢复':'静默接收与手动回放',rx.frames-frames,'帧')
}
async function data(a,b) {
  const text='browser-'+randomUUID()
  await a.locator('.composer-input textarea').fill(text)
  await a.locator('.send-btn').click()
  await all(async ({p})=>p.locator('.records-table').getByText(text,{exact:true}).waitFor())
  const name=text+'.txt', buffer=Buffer.from(text.repeat(100))
  await a.locator('input.file-input:not([accept])').setInputFiles({name,mimeType:'text/plain',buffer})
  const row=b.locator('.records-table tbody tr').filter({hasText:name})
  await row.waitFor()
  const download=b.waitForEvent('download')
  await row.getByText('下载').click()
  assert.deepEqual(readFileSync(await (await download).path()),buffer)
  const count=await b.locator(players).count()
  await a.locator('input.file-input[accept*="audio"]').setInputFiles({name:text+'.pcm',mimeType:'application/octet-stream',buffer:Buffer.alloc(32000)})
  await b.locator(players).nth(count).waitFor()
  assert.equal(await b.locator(overlay).isVisible(),false)
  await play(b)
  console.log('PASS 数据模式文字、附件下载逐字节一致、上传话音不弹框且可回放')
}
try {
  const [a,b]=await Promise.all([login(1),login(2)])
  stations.sort((x,y)=>x.i-y.i)
  if(process.env.LOGIN_ONLY) console.log('PASS 双站浏览器登录、台号',await all(s=>s.p.locator('.station-state').allTextContents()))
  else {
  await all(s=>mode(s,true))
  await wait(600)
  if (process.env.TEST_PLAYBACK_FAILURE || process.env.TEST_MISSING_END) {
    await toggle(b,true)
    const box=await a.p.locator('.ptt-btn').boundingBox()
    await a.p.mouse.move(box.x+box.width/2,box.y+box.height/2)
    await a.p.mouse.down()
    try {
      if (process.env.TEST_PLAYBACK_FAILURE) {
        await b.p.getByText(/浏览器播放失败/).waitFor()
        await wait(600)
        assert.ok(b.frames>5)
        assert.ok(!await b.p.locator(overlay).isVisible())
        assert.ok(await b.p.locator('.ptt-btn').isDisabled())
      } else {
        await b.p.locator(overlay).waitFor()
        console.log('DISCONNECT_TX_1')
        await b.p.locator(overlay).waitFor({state:'hidden'})
      }
    } finally { await a.p.mouse.up() }
    await b.p.locator('.ptt-btn:enabled').waitFor()
    for(let i=0;i<50 && !b.saves;++i) await wait(100)
    assert.equal(b.saves,1)
    console.log('PASS',process.env.TEST_PLAYBACK_FAILURE?'播放异常仍接收归档':'结束帧丢失后自动解锁和归档')
  } else if (process.env.TEST_RX_DISCONNECT) {
    await toggle(b,true)
    const box=await a.p.locator('.ptt-btn').boundingBox()
    await a.p.mouse.move(box.x+box.width/2,box.y+box.height/2)
    await a.p.mouse.down()
    try {
      await b.p.locator(overlay).waitFor()
      console.log('DISCONNECT_RX_2')
      await b.p.locator('.station-state').waitFor()
      await b.p.locator(overlay).waitFor({state:'hidden'})
      assert.ok(await b.p.locator('.ptt-btn').isDisabled())
      console.log('PASS 接收程序断开后弹框自动恢复且禁止抢发')
    } finally { await a.p.mouse.up() }
    await a.p.locator('.ptt-btn:enabled:not(.is-talking)').waitFor()
  } else {
  for(const [left,right] of [[true,true],[true,false],[false,true],[false,false]]) {
    await Promise.all([toggle(a,left),toggle(b,right)])
    console.log('播放组合',left,right)
    await talk(a,b,right)
    await talk(b,a,left)
  }
  await all(s=>mode(s,false))
  await data(a.p,b.p)
  }
  }
  assert.deepEqual(errors,[])
} catch(e) {
  console.error('page errors',errors.slice(0,4))
  await all(async s=>{
    console.error(s.i,s.p.url().split('?')[0],s.frames,s.sources,await s.p.locator('.head-state,.station-state,.form-error,.el-message').allTextContents())
    if(process.env.BROWSER_LOG_DIR) await s.p.screenshot({path:process.env.BROWSER_LOG_DIR+'/browser-'+s.i+'.png'})
  })
  throw e
} finally { await browser.close() }
