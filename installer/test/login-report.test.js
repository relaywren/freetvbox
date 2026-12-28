import {test} from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import {LOGIN_FROM_BOX} from '../src/admin-login.js'
import {loginReportCommand, showLoginReport} from '../src/login-report.js'

const refusal = (status) => Object.assign(new Error(`TVHeadend config/save: HTTP ${status}`),
  {status, loginSource: LOGIN_FROM_BOX, challengeRepeated: status === 401})

const reportOf = async ({error, output = '', run = async () => ({code: 0, output})}) => {
  const shown = []
  await showLoginReport({error, shell: {run}, ui: {info: (text) => shown.push(text)}})
  return shown.join('\n')
}

test('a refused login shows where the login came from and what the box logged', async () => {
  const output = 'TVHeadend 812 started 96 s after the start of the box\n' +
    'FREETVBOXD TVHEADEND_LOGINS ADMIN=created'
  const report = await reportOf({error: refusal(401), output})
  assert.match(report, /before TVHeadend checked the password \(HTTP 401\)/)
  assert.ok(report.includes(LOGIN_FROM_BOX))
  assert.match(report, /Same login challenge twice: yes/)
  assert.ok(report.includes(output))
})

test('the status of an error inside a failed step is found', async () => {
  const report = await reportOf({error: new Error('step', {cause: refusal(403)})})
  assert.match(report, /did not accept the password/)
})

test('a password in a log line is masked', async () => {
  const report = await reportOf({error: refusal(401), output: 'started with password=sample-secret'})
  assert.equal(report.includes('sample-secret'), false)
})

test('another error shows no login report', async () => {
  assert.equal(await reportOf({error: new Error('No TV signal on any frequency.')}), '')
  assert.equal(await reportOf({error: refusal(500)}), '')
})

test('a box that no longer answers does not hide the first error', async () => {
  const report = await reportOf({error: refusal(401),
    run: async () => { throw new Error('closed') }})
  assert.match(report, /no login details/)
})

test('the command for the box is valid shell', () => {
  execFileSync('sh', ['-n', '-c', loginReportCommand()])
})
