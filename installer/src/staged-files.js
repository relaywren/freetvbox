import {posix} from 'node:path'

export const STAGE = 'new-version'

export const stagedPath = (file) => posix.join(posix.dirname(file), STAGE, posix.basename(file))

export const clearStageCommand = ({folders}) => {
  const stages = folders.map((folder) => `${folder}/${STAGE}`).join(' ')
  return `rm -rf ${stages}; mkdir -p ${stages}`
}

export const placeStageCommand = ({folders, installDir}) =>
  `sh -n ${installDir}/${STAGE}/boot.sh && sync && ` +
  `${folders.map((folder) => `mv -f ${folder}/${STAGE}/* ${folder}/`).join(' && ')} && ` +
  `rmdir ${folders.map((folder) => `${folder}/${STAGE}`).join(' ')} && sync`
