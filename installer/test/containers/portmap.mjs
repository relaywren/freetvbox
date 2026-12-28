import dgram from 'node:dgram'

const server = dgram.createSocket('udp4')
server.on('message', (call, {address, port}) => {
  const words = Array.from({length: call.length >> 2}, (_, index) => call.readUInt32BE(index * 4))
  const isNullCall = words.length === 10 && words[1] === 0 && words[2] === 2 && words[3] === 100000 &&
    words[4] === 2 && words[5] === 0
  if (!isNullCall) return
  const reply = Buffer.alloc(24)
  reply.writeUInt32BE(words[0], 0)
  reply.writeUInt32BE(1, 4)
  server.send(reply, port, address)
})
server.bind(111, '0.0.0.0')
