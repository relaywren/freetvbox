int ENABLE_MESSAGE_PRINT = -1;

int raw_buttons_read(void);
static int reads;

int raw_buttons_read(void) { return reads; }

#ifndef WITHOUT_RAW_BUTTON
int yhw_input_getIRkey_ori(void);
int yhw_input_getIRkey_ori(void) {
  reads += ENABLE_MESSAGE_PRINT ? 100 : 1;
  return 0x3dc24664;
}
#endif
