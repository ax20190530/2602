import WebSocket from 'ws'

function attach({ httpServer }) {
  if (!httpServer) return
  const server = new WebSocket.Server({ noServer: true, maxPayload: 65536 })
  const stations = new Map()
  const send = (client, data) => {
    if (client?.readyState === WebSocket.OPEN) client.send(JSON.stringify(data))
  }
  function roster() {
    const ready = [...stations].filter(([, client]) => client.enabled).map(([id]) => id)
    for (const [id, client] of stations) send(client, { type: 'roster', id, ready })
  }
  function release(client) {
    const other = client.partner
    if (!other) return
    client.partner = other.partner = null
    client.transmitting = other.transmitting = false
    for (const member of [client, other]) send(member, { type: 'end' })
  }
  httpServer.on('upgrade', (req, socket, head) => {
    if (req.url !== '/voice-signal') return
    if (!['http://', 'https://'].some(prefix => req.headers.origin === prefix + req.headers.host)) {
      socket.destroy()
      return
    }
    server.handleUpgrade(req, socket, head, client => {
      let id = 1
      while (stations.has(id)) id++
      stations.set(id, client)
      roster()
      client.on('message', raw => {
        if (Buffer.isBuffer(raw)) {
          if (client.transmitting && raw.length === 640 && client.partner?.readyState === WebSocket.OPEN
              && client.partner.bufferedAmount < 16000) client.partner.send(raw)
          return
        }
        let msg
        try { msg = JSON.parse(raw) } catch { return }
        if (!msg || typeof msg !== 'object') return
        if (msg.type === 'text' && typeof msg.content === 'string' && msg.content.trim()) {
          if (!Array.isArray(msg.targets)) return
          const targets = new Set(msg.targets)
          for (const [to, recipient] of stations) {
            if (to !== id && (!targets.size || targets.has(to))) send(recipient, { type: 'text', from: id, content: msg.content })
          }
        } else if (msg.type === 'mode') {
          client.enabled = msg.enabled === true
          if (!client.enabled) release(client)
          roster()
        } else if (msg.type === 'start') {
          const other = stations.get(msg.to)
          if (!client.enabled || !other?.enabled || other === client || other.partner || client.partner) {
            send(client, { type: 'busy' })
            return
          }
          client.partner = other
          other.partner = client
          client.transmitting = true
          send(client, { type: 'granted' })
          send(other, { type: 'receive', from: id })
        } else if (msg.type === 'stop' && client.transmitting) release(client)
      })
      client.on('error', () => client.terminate())
      client.on('close', () => { stations.delete(id); release(client); roster() })
    })
  })
}
export function voiceSignaling() {
  return { name: 'voice-signaling', configureServer: attach, configurePreviewServer: attach }
}
