export const SERVICE_SCREEN = 'Service Mode screen'

export const DANGER = {
  title: 'Don’t press the number keys on this screen.',
  text: 'They start factory tests, and some of those can erase data on the box. Put the remote ' +
    'down now. You won’t need it until the install is done.',
}

export const STAYS_BLACK = 'If the TV stays black instead, carry on: the box is usually in ' +
  'Service Mode, not dead.'

export const TRY_AGAIN_LINE = 'The box restarts within a few seconds of the last key. If it doesn\'t, ' +
  'switch it off and on and try again. It often takes a few tries.'

export const REMOTE_QUESTION = 'Which remote do you have?'

export const REMOTES = [
  {id: 'numbers', title: 'It has number keys', steps: [
    'Press Up, Down, Left, Right, 6, 9, 1, 5, Red. The arrows are on the ring around OK.',
  ]},
  {id: 'button-123', title: 'It has a 123 button', steps: [
    'Press Up, Down, Left, Right on the ring around OK, before you press 123.',
    'Cover the front of the remote with your hand and press 123.',
    'Uncover it and press 6, 9, 1, 5 straight away. The numbers work for about 4 seconds.',
    'Cover it again and press 123.',
    'Uncover it and press Red.',
  ]},
]
