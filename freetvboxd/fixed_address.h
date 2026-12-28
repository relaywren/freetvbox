#ifndef FREETVBOX_FIXED_ADDRESS_H
#define FREETVBOX_FIXED_ADDRESS_H

#include "cjson/cJSON.h"
#include "ui.h"

#define FIXED_ADDRESS_TRIAL_MS 30000

void fixed_address_start(void);
void fixed_address_poll(void);
void fixed_address_try(enum ui_address_link link, uint32_t address);
void fixed_address_use_automatic(enum ui_address_link link);
void fixed_address_answer(int keep);
void fixed_address_cancel_trial(void);
void fixed_address_forget(void);
void fixed_address_add_json(cJSON *network);

#endif
