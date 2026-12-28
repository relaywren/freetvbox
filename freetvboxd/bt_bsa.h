#ifndef FREETVBOX_BT_BSA_H
#define FREETVBOX_BT_BSA_H

#include <stddef.h>
#include <stdint.h>

#define BSA_REQUEST_ROOM 256

#define BSA_OK 0
#define BSA_ADDRESS_BYTES 6
#define BSA_NAME_BYTES 249
#define BSA_SEC_NONE 0x00
#define BSA_SEC_AUTHENTICATE 0x12
#define BSA_SEC_ENCRYPT 0x24
#define BSA_IO_CAP_NONE 3
#define BSA_HH_REPORT_MODE 0
#define BSA_BLE_GENERAL_INQUIRY 0x10
#define BSA_CONFIG_BLE_BACKGROUND 0x0800
#define BSA_BLE_BACKGROUND_AUTO 1
#define BSA_MGT_DISCONNECT_EVT 0
#define BSA_SEC_LINK_UP_EVT 0
#define BSA_SEC_LINK_DOWN_EVT 1
#define BSA_SEC_PIN_REQ_EVT 2
#define BSA_SEC_AUTH_CMPL_EVT 3
#define BSA_SEC_AUTHORIZE_EVT 5
#define BSA_SEC_SP_CFM_REQ_EVT 6
#define BSA_SEC_BLE_KEY_EVT 12
#define BSA_DISC_NEW_EVT 0
#define BSA_DISC_CMPL_EVT 1
#define BSA_HH_OPEN_EVT 0
#define BSA_HH_CLOSE_EVT 1
#define BSA_HH_GET_REPORT_EVT 4
#define BSA_HH_SET_REPORT_EVT 5
#define BSA_HH_GET_DSCPINFO_EVT 10
#define BSA_HH_VC_UNPLUG_EVT 11
#define BSA_BLE_CL_OPEN_EVT 1
#define BSA_BLE_CL_READ_EVT 2
#define BSA_BLE_CL_CLOSE_EVT 4
#define BSA_BLE_CL_CACHE_SAVE_EVT 8
#define BSA_BLE_CL_CACHE_LOAD_EVT 9
#define BSA_BLE_CL_CACHE_MORE 1
#define BSA_HH_REPORT_HANDLE 2
#define BSA_HH_REPORT_LENGTH 12
#define BSA_HH_REPORT_DATA 14
#define BSA_BT_HDR_BYTES 8
#define BSA_BR_EDR_GENERAL_INQUIRY 0x01
#define BSA_AV_CHANNEL_AUDIO 0x40
#define BSA_AV_CODEC_PCM 5
#define BSA_AV_FEEDING_ASYNCHRONOUS 0
#define BSA_AV_OPEN_EVT 0
#define BSA_AV_CLOSE_EVT 1
#define BSA_AV_START_EVT 2
#define BSA_AV_STOP_EVT 3
#define BSA_AV_DELAY_EVT 20
#define UIPC_WRITE_BLOCK 3
#define BSA_HH_RPTT_OUTPUT 2
#define BSA_HH_RPTT_FEATURE 3
#define BSA_HH_REPORT_ADDRESS 3
#define BSA_HH_DATA_BYTES 800
#define BSA_HH_REPORT_BYTES 639
#define BSA_PIN_BYTES 16
#define BSA_SEC_AUTH_TEMP 1
#define BSA_DEVICE_TYPE_BREDR 1

typedef void bsa_event_fn(int event, void *message);
typedef void bsa_report_fn(void *buffer);

struct bsa_uuid {
  uint16_t len;
  uint8_t hole[2];
  union {
    uint16_t uuid16;
    uint32_t uuid32;
    uint8_t uuid128[16];
  } uu;
};

struct bsa_mgt_open {
  char uipc_path[100];
  bsa_event_fn *callback;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_set_security {
  uint8_t io_cap;
  bsa_event_fn *callback;
  uint8_t ssp_debug;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_auth_cmpl {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  char bd_name[BSA_NAME_BYTES];
  uint8_t key_present;
  uint8_t key[16];
  uint8_t key_type;
  uint8_t success;
  uint8_t fail_reason;
};

struct bsa_sec_ble_key {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t key_type;
  uint8_t hole;
  uint8_t key_value[28];
};

struct bsa_sec_cfm_req {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t class_of_device[3];
  char bd_name[BSA_NAME_BYTES];
  int num_val;
  uint8_t just_works;
  uint8_t is_ble;
};

struct bsa_sec_pin_req {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  char bd_name[BSA_NAME_BYTES];
  uint8_t class_of_device[3];
};

struct bsa_sec_authorize {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  char bd_name[BSA_NAME_BYTES];
  uint8_t service;
};

struct bsa_sec_link {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
};

struct bsa_sec_link_up {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t class_of_device[3];
  uint8_t link_type;
};

struct bsa_sec_link_down {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t status;
  uint8_t link_type;
};

union bsa_sec_msg {
  struct bsa_sec_auth_cmpl auth_cmpl;
  struct bsa_sec_ble_key ble_key;
  struct bsa_sec_cfm_req cfm_req;
  struct bsa_sec_link link;
  struct bsa_sec_link_up link_up;
  struct bsa_sec_link_down link_down;
  struct bsa_sec_pin_req pin_req;
  struct bsa_sec_authorize authorize;
  uint8_t raw[276];
};

struct bsa_sec_cfm_reply {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t accept;
  uint8_t is_ble;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_pin_code_reply {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t pin_code[BSA_PIN_BYTES];
  uint8_t pin_len;
  uint32_t ble_passkey;
  uint8_t is_ble;
  uint8_t ble_accept;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_auth_reply {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t trusted_service;
  uint8_t auth;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_add_dev {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t class_of_device[3];
  uint8_t link_key[16];
  uint8_t link_key_present;
  uint32_t trusted_services;
  uint8_t is_trusted;
  uint8_t key_type;
  uint8_t io_cap;
  char bd_name[BSA_NAME_BYTES];
  uint8_t features[8];
  uint8_t ble_addr_type;
  uint8_t device_type;
  uint8_t inq_result_type;
  uint8_t ble_link_key_present;
  uint16_t le_penc_key[14];
  uint32_t le_pcsrk_key[6];
  uint32_t le_lcsrk_key[6];
  uint8_t le_pid_key[23];
  uint16_t le_lenc_key[10];
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_sec_remove_dev {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_dm_set_config {
  uint32_t config_mask;
  uint8_t enable;
  uint8_t discoverable;
  uint8_t connectable;
  uint8_t skipped[499];
  uint8_t ble_bg_conn_type;
  uint8_t rest[213];
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_disc_start {
  int duration;
  bsa_event_fn *callback;
  int nb_devices;
  uint8_t filter_type;
  uint8_t filter_cond[6];
  uint32_t services;
  uint8_t mode;
  uint8_t device_info;
  uint8_t brcm_filter;
  uint8_t skip_name_request;
  uint8_t update;
  int8_t inq_tx_power;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_disc_new {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t class_of_device[3];
  char name[BSA_NAME_BYTES];
  int rssi;
  uint32_t services;
  uint8_t eir_vid_pid[10];
  uint8_t eir_data[240];
  uint8_t inq_result_type;
  uint8_t ble_addr_type;
  uint8_t device_type;
};

struct bsa_dummy {
  int dummy;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_enable {
  uint8_t sec_mask;
  bsa_event_fn *callback;
  uint8_t uipc_channel;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_open {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t mode;
  uint8_t sec_mask;
  uint8_t brcm_mask;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_open_msg {
  uint16_t status;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t handle;
  uint8_t uipc_channel;
  uint8_t brr_cfg[9];
  uint8_t mode;
  uint8_t sub_class;
  uint16_t attr_mask;
  uint8_t le_hid;
};

struct bsa_hh_close_msg {
  uint16_t status;
  uint8_t handle;
};

struct bsa_hh_peerinfo {
  uint16_t vendor_id;
  uint16_t product_id;
  uint16_t version;
  uint16_t ssr_max_latency;
  uint16_t ssr_min_tout;
  uint16_t supervision_tout;
};

struct bsa_hh_dscpinfo {
  uint16_t length;
  uint8_t data[800];
};

struct bsa_hh_dscpinfo_msg {
  uint16_t status;
  uint8_t handle;
  struct bsa_hh_peerinfo peerinfo;
  struct bsa_hh_dscpinfo dscpdata;
};

struct bsa_hh_report_data {
  uint16_t length;
  uint8_t data[BSA_HH_REPORT_BYTES];
};

struct bsa_hh_data {
  uint16_t length;
  uint8_t data[BSA_HH_DATA_BYTES];
};

struct bsa_hh_send_data {
  uint8_t handle;
  uint8_t report_type;
  struct bsa_hh_data data;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_set_report {
  uint8_t handle;
  uint8_t report_type;
  struct bsa_hh_report_data report;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_set_report_msg {
  uint16_t status;
  uint8_t handle;
};

struct bsa_hh_get_report_msg {
  uint16_t status;
  uint8_t handle;
  struct bsa_hh_report_data report;
};

union bsa_hh_msg {
  struct bsa_hh_open_msg open;
  struct bsa_hh_close_msg close;
  struct bsa_hh_set_report_msg set_report;
  struct bsa_hh_get_report_msg get_report;
  struct bsa_hh_dscpinfo_msg dscpinfo;
  uint8_t raw[818];
};

struct bsa_hh_add_dev {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint16_t attr_mask;
  uint8_t sub_class;
  struct bsa_hh_peerinfo peerinfo;
  uint8_t feature_mask;
  uint8_t brr_cfg[9];
  struct bsa_hh_dscpinfo dscp_data;
  uint8_t enable_mip;
  uint8_t handle;
  uint8_t no_peer_info;
  uint8_t app_id;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_remove_dev {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t disable_mip;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_hh_handle {
  uint8_t handle;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_ble_cl_register {
  struct bsa_uuid uuid;
  uint8_t client_if;
  bsa_event_fn *callback;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_ble_cl_cache_load {
  uint16_t more;
  uint16_t num_attr;
  uint16_t attr_index;
  uint16_t conn_id;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t hole[2];
  uint8_t attr[280];
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_ble_cl_cache_save_msg {
  uint16_t evt;
  uint16_t num_attr;
  uint16_t attr_index;
  uint16_t conn_id;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t hole[2];
  uint8_t attr[280];
};

struct bsa_ble_cl_cache_load_msg {
  uint16_t conn_id;
  uint16_t status;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
};

struct bsa_ble_cl_connect {
  uint8_t client_if;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t is_direct;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_gatt_id {
  struct bsa_uuid uuid;
  uint8_t inst_id;
};

struct bsa_gatt_srvc_id {
  struct bsa_gatt_id id;
  uint8_t is_primary;
};

struct bsa_gatt_char_id {
  struct bsa_gatt_srvc_id srvc_id;
  struct bsa_gatt_id char_id;
};

struct bsa_ble_cl_read {
  uint16_t conn_id;
  struct bsa_gatt_char_id char_id;
  struct bsa_gatt_char_id descr_char_id;
  struct bsa_gatt_id descr_id;
  uint8_t auth_req;
  uint8_t descr;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_ble_cl_open_msg {
  uint16_t status;
  uint16_t conn_id;
  uint8_t client_if;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
};

struct bsa_ble_cl_read_msg {
  uint16_t status;
  uint16_t conn_id;
  struct bsa_gatt_srvc_id srvc_id;
  struct bsa_gatt_id char_id;
  struct bsa_gatt_id descr_type;
  uint16_t len;
  uint8_t value[100];
};

struct bsa_ble_cl_close_msg {
  uint16_t status;
  uint16_t conn_id;
  uint8_t client_if;
  uint8_t remote_bda[BSA_ADDRESS_BYTES];
  uint16_t reason;
};

struct bsa_ble_cl_close {
  uint16_t conn_id;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_codec_info {
  uint8_t id;
  uint8_t info[10];
};

struct bsa_av_enable {
  uint8_t sec_mask;
  uint16_t features;
  struct bsa_av_codec_info aptx_caps;
  struct bsa_av_codec_info sec_caps;
  bsa_event_fn *callback;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_register {
  uint8_t channel;
  uint8_t lt_addr;
  uint8_t handle;
  uint8_t uipc_channel;
  char service_name[128];
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_open {
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t handle;
  uint8_t use_rc;
  uint8_t sec_mask;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_pcm_feeding {
  uint16_t sampling_freq;
  uint16_t num_channel;
  uint8_t bit_per_sample;
};

struct bsa_av_media_feeding {
  uint8_t format;
  union {
    struct bsa_av_pcm_feeding pcm;
    uint32_t raw[3];
  } cfg;
};

struct bsa_av_start {
  struct bsa_av_media_feeding media_feeding;
  uint8_t feeding_mode;
  uint32_t latency;
  uint16_t cp_id;
  uint8_t scmst_flag;
  uint8_t uipc_channel;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_stop {
  uint8_t pause;
  uint8_t uipc_channel;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_close {
  uint8_t handle;
  uint8_t room[BSA_REQUEST_ROOM];
};

struct bsa_av_open_msg {
  uint16_t status;
  uint8_t channel;
  uint8_t handle;
  uint8_t bd_addr[BSA_ADDRESS_BYTES];
  uint8_t cp_supported;
  uint8_t aptx_supported;
  uint8_t aptx_cp_supported;
  uint8_t sec_supported;
};

struct bsa_av_start_msg {
  uint16_t status;
  uint8_t channel;
  uint8_t uipc_channel;
  struct bsa_av_media_feeding media_feeding;
  uint8_t cp_enabled;
  uint8_t cp_flag;
};

struct bsa_av_stop_msg {
  uint16_t status;
  uint8_t channel;
  uint8_t pause;
  uint8_t uipc_channel;
};

struct bsa_av_close_msg {
  uint16_t status;
  uint8_t channel;
  uint8_t handle;
};

struct bsa_av_delay_msg {
  uint8_t channel;
  uint8_t handle;
  uint16_t delay;
};

union bsa_av_msg {
  struct bsa_av_open_msg open;
  struct bsa_av_start_msg start;
  struct bsa_av_stop_msg stop;
  struct bsa_av_close_msg close;
  struct bsa_av_delay_msg delay;
  uint8_t raw[516];
};

union bsa_ble_msg {
  struct bsa_ble_cl_open_msg open;
  struct bsa_ble_cl_read_msg read;
  struct bsa_ble_cl_close_msg close;
  struct bsa_ble_cl_cache_load_msg cache_load;
  struct bsa_ble_cl_cache_save_msg cache_save;
  uint8_t raw[688];
};

#define BSA_BOX_LAYOUT (sizeof(void *) == 4)
#define BSA_CHECK_SIZE(type, bytes) \
  _Static_assert(!BSA_BOX_LAYOUT || sizeof(type) == (bytes), #type " size")
#define BSA_CHECK_REQUEST(type, bytes) \
  _Static_assert(!BSA_BOX_LAYOUT || (offsetof(type, room) <= (bytes) && \
    offsetof(type, room) + 4 > (bytes)), #type " size")
#define BSA_CHECK_AT(type, field, at) \
  _Static_assert(!BSA_BOX_LAYOUT || offsetof(type, field) == (at), #type "." #field " offset")

BSA_CHECK_SIZE(struct bsa_uuid, 20);
BSA_CHECK_AT(struct bsa_uuid, uu, 4);
BSA_CHECK_REQUEST(struct bsa_mgt_open, 104);
BSA_CHECK_AT(struct bsa_mgt_open, callback, 100);
BSA_CHECK_REQUEST(struct bsa_sec_set_security, 12);
BSA_CHECK_AT(struct bsa_sec_set_security, callback, 4);
BSA_CHECK_AT(struct bsa_sec_set_security, ssp_debug, 8);
BSA_CHECK_SIZE(struct bsa_sec_auth_cmpl, 275);
BSA_CHECK_AT(struct bsa_sec_auth_cmpl, key_present, 255);
BSA_CHECK_AT(struct bsa_sec_auth_cmpl, success, 273);
BSA_CHECK_AT(struct bsa_sec_auth_cmpl, fail_reason, 274);
BSA_CHECK_SIZE(struct bsa_sec_ble_key, 36);
BSA_CHECK_AT(struct bsa_sec_ble_key, key_type, 6);
BSA_CHECK_AT(struct bsa_sec_ble_key, key_value, 8);
BSA_CHECK_SIZE(struct bsa_sec_cfm_req, 268);
BSA_CHECK_AT(struct bsa_sec_cfm_req, num_val, 260);
BSA_CHECK_AT(struct bsa_sec_cfm_req, is_ble, 265);
BSA_CHECK_SIZE(struct bsa_sec_link_up, 10);
BSA_CHECK_AT(struct bsa_sec_link_up, link_type, 9);
BSA_CHECK_SIZE(struct bsa_sec_link_down, 8);
BSA_CHECK_AT(struct bsa_sec_link_down, status, 6);
BSA_CHECK_SIZE(union bsa_sec_msg, 276);
BSA_CHECK_REQUEST(struct bsa_sec_cfm_reply, 8);
BSA_CHECK_AT(struct bsa_sec_cfm_reply, is_ble, 7);
BSA_CHECK_REQUEST(struct bsa_sec_add_dev, 416);
BSA_CHECK_AT(struct bsa_sec_add_dev, link_key_present, 25);
BSA_CHECK_AT(struct bsa_sec_add_dev, trusted_services, 28);
BSA_CHECK_AT(struct bsa_sec_add_dev, is_trusted, 32);
BSA_CHECK_AT(struct bsa_sec_add_dev, io_cap, 34);
BSA_CHECK_AT(struct bsa_sec_add_dev, bd_name, 35);
BSA_CHECK_AT(struct bsa_sec_add_dev, features, 284);
BSA_CHECK_AT(struct bsa_sec_add_dev, ble_addr_type, 292);
BSA_CHECK_AT(struct bsa_sec_add_dev, device_type, 293);
BSA_CHECK_AT(struct bsa_sec_add_dev, inq_result_type, 294);
BSA_CHECK_AT(struct bsa_sec_add_dev, ble_link_key_present, 295);
BSA_CHECK_AT(struct bsa_sec_add_dev, le_penc_key, 296);
BSA_CHECK_AT(struct bsa_sec_add_dev, le_pcsrk_key, 324);
BSA_CHECK_AT(struct bsa_sec_add_dev, le_lcsrk_key, 348);
BSA_CHECK_AT(struct bsa_sec_add_dev, le_pid_key, 372);
BSA_CHECK_AT(struct bsa_sec_add_dev, le_lenc_key, 396);
BSA_CHECK_REQUEST(struct bsa_sec_remove_dev, 6);
BSA_CHECK_SIZE(struct bsa_sec_pin_req, 258);
BSA_CHECK_AT(struct bsa_sec_pin_req, class_of_device, 255);
BSA_CHECK_SIZE(struct bsa_sec_authorize, 256);
BSA_CHECK_AT(struct bsa_sec_authorize, service, 255);
BSA_CHECK_REQUEST(struct bsa_sec_pin_code_reply, 32);
BSA_CHECK_AT(struct bsa_sec_pin_code_reply, pin_len, 22);
BSA_CHECK_AT(struct bsa_sec_pin_code_reply, ble_passkey, 24);
BSA_CHECK_AT(struct bsa_sec_pin_code_reply, is_ble, 28);
BSA_CHECK_AT(struct bsa_sec_pin_code_reply, ble_accept, 29);
BSA_CHECK_REQUEST(struct bsa_sec_auth_reply, 8);
BSA_CHECK_AT(struct bsa_sec_auth_reply, auth, 7);
BSA_CHECK_SIZE(struct bsa_hh_report_data, 642);
BSA_CHECK_SIZE(struct bsa_hh_data, 802);
BSA_CHECK_REQUEST(struct bsa_hh_send_data, 804);
BSA_CHECK_AT(struct bsa_hh_send_data, data, 2);
BSA_CHECK_REQUEST(struct bsa_hh_set_report, 644);
BSA_CHECK_AT(struct bsa_hh_set_report, report, 2);
BSA_CHECK_SIZE(struct bsa_hh_set_report_msg, 4);
BSA_CHECK_SIZE(struct bsa_hh_get_report_msg, 646);
BSA_CHECK_AT(struct bsa_hh_get_report_msg, report, 4);
BSA_CHECK_REQUEST(struct bsa_dm_set_config, 720);
BSA_CHECK_AT(struct bsa_dm_set_config, enable, 4);
BSA_CHECK_AT(struct bsa_dm_set_config, connectable, 6);
BSA_CHECK_AT(struct bsa_dm_set_config, ble_bg_conn_type, 506);
BSA_CHECK_REQUEST(struct bsa_disc_start, 32);
BSA_CHECK_AT(struct bsa_disc_start, services, 20);
BSA_CHECK_AT(struct bsa_disc_start, mode, 24);
BSA_CHECK_AT(struct bsa_disc_start, skip_name_request, 27);
BSA_CHECK_AT(struct bsa_disc_start, inq_tx_power, 29);
BSA_CHECK_SIZE(struct bsa_disc_new, 524);
BSA_CHECK_AT(struct bsa_disc_new, name, 9);
BSA_CHECK_AT(struct bsa_disc_new, rssi, 260);
BSA_CHECK_AT(struct bsa_disc_new, eir_data, 278);
BSA_CHECK_AT(struct bsa_disc_new, ble_addr_type, 519);
BSA_CHECK_AT(struct bsa_disc_new, device_type, 520);
BSA_CHECK_REQUEST(struct bsa_dummy, 4);
BSA_CHECK_REQUEST(struct bsa_hh_enable, 12);
BSA_CHECK_AT(struct bsa_hh_enable, callback, 4);
BSA_CHECK_AT(struct bsa_hh_enable, uipc_channel, 8);
BSA_CHECK_REQUEST(struct bsa_hh_open, 9);
BSA_CHECK_SIZE(struct bsa_hh_open_msg, 26);
BSA_CHECK_AT(struct bsa_hh_open_msg, handle, 8);
BSA_CHECK_AT(struct bsa_hh_open_msg, sub_class, 20);
BSA_CHECK_AT(struct bsa_hh_open_msg, attr_mask, 22);
BSA_CHECK_AT(struct bsa_hh_open_msg, le_hid, 24);
BSA_CHECK_SIZE(struct bsa_hh_close_msg, 4);
BSA_CHECK_SIZE(struct bsa_hh_peerinfo, 12);
BSA_CHECK_SIZE(struct bsa_hh_dscpinfo, 802);
BSA_CHECK_SIZE(struct bsa_hh_dscpinfo_msg, 818);
BSA_CHECK_AT(struct bsa_hh_dscpinfo_msg, peerinfo, 4);
BSA_CHECK_AT(struct bsa_hh_dscpinfo_msg, dscpdata, 16);
BSA_CHECK_SIZE(union bsa_hh_msg, 818);
BSA_CHECK_REQUEST(struct bsa_hh_add_dev, 838);
BSA_CHECK_AT(struct bsa_hh_add_dev, attr_mask, 6);
BSA_CHECK_AT(struct bsa_hh_add_dev, sub_class, 8);
BSA_CHECK_AT(struct bsa_hh_add_dev, peerinfo, 10);
BSA_CHECK_AT(struct bsa_hh_add_dev, feature_mask, 22);
BSA_CHECK_AT(struct bsa_hh_add_dev, dscp_data, 32);
BSA_CHECK_AT(struct bsa_hh_add_dev, enable_mip, 834);
BSA_CHECK_AT(struct bsa_hh_add_dev, handle, 835);
BSA_CHECK_AT(struct bsa_hh_add_dev, app_id, 837);
BSA_CHECK_REQUEST(struct bsa_hh_remove_dev, 7);
BSA_CHECK_REQUEST(struct bsa_hh_handle, 1);
BSA_CHECK_REQUEST(struct bsa_ble_cl_register, 28);
BSA_CHECK_AT(struct bsa_ble_cl_register, client_if, 20);
BSA_CHECK_AT(struct bsa_ble_cl_register, callback, 24);
BSA_CHECK_REQUEST(struct bsa_ble_cl_cache_load, 296);
BSA_CHECK_AT(struct bsa_ble_cl_cache_load, bd_addr, 8);
BSA_CHECK_AT(struct bsa_ble_cl_cache_load, num_attr, 2);
BSA_CHECK_AT(struct bsa_ble_cl_cache_load, conn_id, 6);
BSA_CHECK_AT(struct bsa_ble_cl_cache_load, attr, 16);
BSA_CHECK_SIZE(struct bsa_ble_cl_cache_save_msg, 296);
BSA_CHECK_AT(struct bsa_ble_cl_cache_save_msg, num_attr, 2);
BSA_CHECK_AT(struct bsa_ble_cl_cache_save_msg, attr_index, 4);
BSA_CHECK_AT(struct bsa_ble_cl_cache_save_msg, conn_id, 6);
BSA_CHECK_AT(struct bsa_ble_cl_cache_save_msg, bd_addr, 8);
BSA_CHECK_AT(struct bsa_ble_cl_cache_save_msg, attr, 16);
BSA_CHECK_SIZE(struct bsa_ble_cl_cache_load_msg, 10);
BSA_CHECK_AT(struct bsa_ble_cl_cache_load_msg, bd_addr, 4);
BSA_CHECK_REQUEST(struct bsa_ble_cl_connect, 8);
BSA_CHECK_AT(struct bsa_ble_cl_connect, is_direct, 7);
BSA_CHECK_SIZE(struct bsa_gatt_id, 24);
BSA_CHECK_SIZE(struct bsa_gatt_srvc_id, 28);
BSA_CHECK_SIZE(struct bsa_gatt_char_id, 52);
BSA_CHECK_REQUEST(struct bsa_ble_cl_read, 136);
BSA_CHECK_AT(struct bsa_ble_cl_read, char_id, 4);
BSA_CHECK_AT(struct bsa_ble_cl_read, descr_char_id, 56);
BSA_CHECK_AT(struct bsa_ble_cl_read, descr_id, 108);
BSA_CHECK_AT(struct bsa_ble_cl_read, auth_req, 132);
BSA_CHECK_AT(struct bsa_ble_cl_read, descr, 133);
BSA_CHECK_SIZE(struct bsa_ble_cl_open_msg, 12);
BSA_CHECK_AT(struct bsa_ble_cl_open_msg, bd_addr, 5);
BSA_CHECK_SIZE(struct bsa_ble_cl_read_msg, 184);
BSA_CHECK_AT(struct bsa_ble_cl_read_msg, char_id, 32);
BSA_CHECK_AT(struct bsa_ble_cl_read_msg, len, 80);
BSA_CHECK_AT(struct bsa_ble_cl_read_msg, value, 82);
BSA_CHECK_SIZE(struct bsa_ble_cl_close_msg, 14);
BSA_CHECK_AT(struct bsa_ble_cl_close_msg, remote_bda, 5);
BSA_CHECK_AT(struct bsa_ble_cl_close_msg, reason, 12);
BSA_CHECK_SIZE(union bsa_ble_msg, 688);
BSA_CHECK_REQUEST(struct bsa_av_enable, 32);
BSA_CHECK_AT(struct bsa_av_enable, features, 2);
BSA_CHECK_AT(struct bsa_av_enable, aptx_caps, 4);
BSA_CHECK_AT(struct bsa_av_enable, sec_caps, 15);
BSA_CHECK_AT(struct bsa_av_enable, callback, 28);
BSA_CHECK_REQUEST(struct bsa_av_register, 132);
BSA_CHECK_AT(struct bsa_av_register, uipc_channel, 3);
BSA_CHECK_REQUEST(struct bsa_av_open, 9);
BSA_CHECK_SIZE(struct bsa_av_media_feeding, 16);
BSA_CHECK_AT(struct bsa_av_media_feeding, cfg, 4);
BSA_CHECK_REQUEST(struct bsa_av_start, 28);
BSA_CHECK_AT(struct bsa_av_start, feeding_mode, 16);
BSA_CHECK_AT(struct bsa_av_start, latency, 20);
BSA_CHECK_AT(struct bsa_av_start, cp_id, 24);
BSA_CHECK_AT(struct bsa_av_start, uipc_channel, 27);
BSA_CHECK_REQUEST(struct bsa_av_stop, 2);
BSA_CHECK_REQUEST(struct bsa_av_close, 1);
BSA_CHECK_SIZE(struct bsa_av_open_msg, 14);
BSA_CHECK_AT(struct bsa_av_open_msg, bd_addr, 4);
BSA_CHECK_SIZE(struct bsa_av_start_msg, 24);
BSA_CHECK_AT(struct bsa_av_start_msg, cp_enabled, 20);
BSA_CHECK_SIZE(struct bsa_av_stop_msg, 6);
BSA_CHECK_SIZE(struct bsa_av_close_msg, 4);
BSA_CHECK_SIZE(struct bsa_av_delay_msg, 4);
BSA_CHECK_SIZE(union bsa_av_msg, 516);

uint16_t BSA_MgtOpenInit(struct bsa_mgt_open *request);
uint16_t BSA_MgtOpen(struct bsa_mgt_open *request);
uint16_t BSA_SecSetSecurityInit(struct bsa_sec_set_security *request);
uint16_t BSA_SecSetSecurity(struct bsa_sec_set_security *request);
uint16_t BSA_SecSpCfmReplyInit(struct bsa_sec_cfm_reply *request);
uint16_t BSA_SecSpCfmReply(struct bsa_sec_cfm_reply *request);
uint16_t BSA_SecAddDeviceInit(struct bsa_sec_add_dev *request);
uint16_t BSA_SecAddDevice(struct bsa_sec_add_dev *request);
uint16_t BSA_SecRemoveDeviceInit(struct bsa_sec_remove_dev *request);
uint16_t BSA_SecRemoveDevice(struct bsa_sec_remove_dev *request);
uint16_t BSA_DmSetConfigInit(struct bsa_dm_set_config *request);
uint16_t BSA_DmSetConfig(struct bsa_dm_set_config *request);
uint16_t BSA_DiscStartInit(struct bsa_disc_start *request);
uint16_t BSA_DiscStart(struct bsa_disc_start *request);
uint16_t BSA_DiscAbortInit(struct bsa_dummy *request);
uint16_t BSA_DiscAbort(struct bsa_dummy *request);
uint16_t BSA_HhEnableInit(struct bsa_hh_enable *request);
uint16_t BSA_HhEnable(struct bsa_hh_enable *request);
uint16_t BSA_HhOpenInit(struct bsa_hh_open *request);
uint16_t BSA_HhOpen(struct bsa_hh_open *request);
uint16_t BSA_HhCloseInit(struct bsa_hh_handle *request);
uint16_t BSA_HhClose(struct bsa_hh_handle *request);
uint16_t BSA_HhGetDscpInfoInit(struct bsa_hh_handle *request);
uint16_t BSA_HhGetDscpInfo(struct bsa_hh_handle *request);
uint16_t BSA_HhAddDevInit(struct bsa_hh_add_dev *request);
uint16_t BSA_HhAddDev(struct bsa_hh_add_dev *request);
uint16_t BSA_HhRemoveDevInit(struct bsa_hh_remove_dev *request);
uint16_t BSA_HhRemoveDev(struct bsa_hh_remove_dev *request);
uint16_t BSA_HhSendDataInit(struct bsa_hh_send_data *request);
uint16_t BSA_HhSendData(struct bsa_hh_send_data *request);
uint16_t BSA_HhSetReportInit(struct bsa_hh_set_report *request);
uint16_t BSA_HhSetReport(struct bsa_hh_set_report *request);
uint16_t BSA_SecPinCodeReplyInit(struct bsa_sec_pin_code_reply *request);
uint16_t BSA_SecPinCodeReply(struct bsa_sec_pin_code_reply *request);
uint16_t BSA_SecAuthorizeReplyInit(struct bsa_sec_auth_reply *request);
uint16_t BSA_SecAuthorizeReply(struct bsa_sec_auth_reply *request);
uint16_t BSA_BleEnableInit(struct bsa_dummy *request);
uint16_t BSA_BleEnable(struct bsa_dummy *request);
uint16_t BSA_BleClAppRegisterInit(struct bsa_ble_cl_register *request);
uint16_t BSA_BleClAppRegister(struct bsa_ble_cl_register *request);
uint16_t BSA_BleClCacheLoadInit(struct bsa_ble_cl_cache_load *request);
uint16_t BSA_BleClCacheLoad(struct bsa_ble_cl_cache_load *request);
uint16_t BSA_BleClConnectInit(struct bsa_ble_cl_connect *request);
uint16_t BSA_BleClConnect(struct bsa_ble_cl_connect *request);
uint16_t BSA_BleClReadInit(struct bsa_ble_cl_read *request);
uint16_t BSA_BleClRead(struct bsa_ble_cl_read *request);
uint16_t BSA_BleClCloseInit(struct bsa_ble_cl_close *request);
uint16_t BSA_BleClClose(struct bsa_ble_cl_close *request);
uint8_t UIPC_Open(uint8_t channel, bsa_report_fn *callback);
uint8_t UIPC_Send(uint8_t channel, uint16_t event, uint8_t *buffer, uint16_t length);
uint8_t UIPC_Ioctl(uint8_t channel, uint32_t request, void *parameter);
uint16_t BSA_AvEnableInit(struct bsa_av_enable *request);
uint16_t BSA_AvEnable(struct bsa_av_enable *request);
uint16_t BSA_AvRegisterInit(struct bsa_av_register *request);
uint16_t BSA_AvRegister(struct bsa_av_register *request);
uint16_t BSA_AvOpenInit(struct bsa_av_open *request);
uint16_t BSA_AvOpen(struct bsa_av_open *request);
uint16_t BSA_AvStartInit(struct bsa_av_start *request);
uint16_t BSA_AvStart(struct bsa_av_start *request);
uint16_t BSA_AvStopInit(struct bsa_av_stop *request);
uint16_t BSA_AvStop(struct bsa_av_stop *request);
uint16_t BSA_AvCloseInit(struct bsa_av_close *request);
uint16_t BSA_AvClose(struct bsa_av_close *request);
void GKI_freebuf(void *buffer);

#endif
