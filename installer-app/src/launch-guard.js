import fs from 'node:fs'
import path from 'node:path'

export const createLaunchGuard = ({ folder, maxRung, electronVersion }) => {
  const pendingPath = path.join(folder, 'launch-pending.json')
  const provenPath = path.join(folder, 'graphics-proven.json')

  const provenRung = () => {
    const proven = readJson(provenPath)
    return proven?.electron === electronVersion ? Math.min(maxRung, proven.rung ?? 0) : 0
  }

  const begin = ({ pid, relaunchedRung = null }) => {
    const pending = readJson(pendingPath)
    const hasLastStartFailed = pending?.electron === electronVersion
    const rung = relaunchedRung ?? (hasLastStartFailed ? (pending.rung ?? 0) + 1 : provenRung())
    if (rung > maxRung) {
      startOver()
      return { rung: maxRung, hasLastStartFailed, hasRunOut: true }
    }
    writeJson(pendingPath, { rung, electron: electronVersion, pid, startedAt: new Date().toISOString() })
    return { rung, hasLastStartFailed, hasRunOut: false }
  }

  const clearPending = () => removeFile(pendingPath)

  const succeed = (rung) => {
    clearPending()
    if (rung !== provenRung()) writeJson(provenPath, { rung, electron: electronVersion })
  }

  const fail = (rung) => {
    clearPending()
    if (rung < maxRung) return rung + 1
    startOver()
    return null
  }

  const startOver = () => {
    clearPending()
    removeFile(provenPath)
  }

  return { begin, clearPending, succeed, fail }
}

const readJson = (filePath) => {
  try {
    return JSON.parse(fs.readFileSync(filePath, 'utf8'))
  } catch {
    return null
  }
}

const writeJson = (filePath, value) => {
  try {
    fs.mkdirSync(path.dirname(filePath), { recursive: true })
    fs.writeFileSync(filePath, JSON.stringify(value))
  } catch {
    return false
  }
  return true
}

const removeFile = (filePath) => {
  try {
    fs.rmSync(filePath, { force: true })
  } catch {
    return false
  }
  return true
}
