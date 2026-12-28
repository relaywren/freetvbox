import crypto from 'node:crypto'
import dgram from 'node:dgram'

export const callPortmap = ({from, onReply, everyMs = 1000, createSocket = createUdpSocket,
  onSent = () => {}, onFault = () => {}}) => {
  const id = crypto.randomInt(1, 2 ** 32)
  const call = portmapCall(id)
  const state = {socket: null, isBound: false}

  const drop = (socket) => {
    if (state.socket === socket) Object.assign(state, {socket: null, isBound: false})
    try { socket.close() } catch { return }
  }

  const open = () => {
    const socket = createSocket()
    state.socket = socket
    socket.on('error', (error) => {
      onFault(error)
      drop(socket)
    })
    socket.on('message', (reply, {address}) => { if (isReplyTo({id, reply})) onReply(address) })
    socket.bind({port: 0, address: from, exclusive: true}, () => {
      try {
        socket.setBroadcast(true)
        state.isBound = true
        send(socket)
      } catch (error) {
        onFault(error)
        drop(socket)
      }
    })
  }

  const send = (socket) => BROADCASTS.forEach((address) =>
    socket.send(call, PORTMAP_PORT, address, (error) => onSent(error)))

  const turn = () => {
    if (!state.socket) return open()
    if (state.isBound) send(state.socket)
  }

  turn()
  const timer = setInterval(turn, everyMs)
  return {close: () => {
    clearInterval(timer)
    if (state.socket) drop(state.socket)
  }}
}

export const portmapCall = (id) => {
  const words = [id, 0, 2, PORTMAP_PROGRAM, 2, 0, 0, 0, 0, 0]
  const call = Buffer.alloc(words.length * 4)
  words.forEach((word, index) => call.writeUInt32BE(word, index * 4))
  return call
}

export const isReplyTo = ({id, reply}) => reply.length >= 12 && reply.readUInt32BE(0) === id &&
  reply.readUInt32BE(4) === REPLY

const PORTMAP_PORT = 111
const PORTMAP_PROGRAM = 100000
const REPLY = 1
const BROADCASTS = ['10.255.255.255', '255.255.255.255']

const createUdpSocket = () => dgram.createSocket('udp4')
