import fs from 'node:fs'
import {startSshServer} from '../../ssh-server-fixture.js'

const [folder] = process.argv.slice(2)
const hostKeys = [JSON.parse(fs.readFileSync(`${folder}/host-key.json`, 'utf8'))]
await startSshServer({folder, hostKeys, port: 22,
  authorised: () => fs.readFileSync(`${folder}/authorized_key`, 'utf8')})
