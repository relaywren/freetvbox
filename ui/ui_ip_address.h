#ifndef FREETVBOX_UI_IP_ADDRESS_H
#define FREETVBOX_UI_IP_ADDRESS_H

#include "ui_internal.h"

#define UI_IP_ADDRESS_ROWS 4

void ui_ip_address_create(lv_obj_t *page);
void ui_ip_address_edit_create(lv_obj_t *page, lv_obj_t *heading);
const char *ui_ip_address_summary(void);
int ui_ip_address_first_row(void);
int ui_ip_address_edited_row(void);
int ui_ip_address_choose(int row);
void ui_ip_address_refresh(int focused_row, int editing);
int ui_ip_address_handle_edit_key(enum ui_key key);
void ui_ip_address_edit_hints(lv_obj_t *bar);
void ui_ip_address_leave_edit(void);

#endif
