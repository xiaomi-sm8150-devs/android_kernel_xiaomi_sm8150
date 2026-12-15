// SPDX-License-Identifier: GPL-2.0-or-later
/*
 *  HID driver for the Xiaomi Mi Pad 5 keyboard.
 *
 *  Copyright (c) 2026 Sebastiano Barezzi <seba@sebaubuntu.dev>
 */

#ifndef HID_XIAOMI_PROTOCOL_H
#define HID_XIAOMI_PROTOCOL_H

#include <linux/types.h>

/* Report IDs / packet sizes */
#define XIAOMI_KB_REPORT_SHORT 0x4E /* 78, 32-byte report */
#define XIAOMI_KB_REPORT_LONG 0x4F /* 79, 64-byte report */
#define XIAOMI_KB_REPORT_ASYNC 0x26 /* 38, async interrupt report */

#define XIAOMI_KB_PKT_SIZE_SHORT 32
#define XIAOMI_KB_PKT_SIZE_LONG 64

/* Protocol versions / sub-headers (byte 1) */
#define XIAOMI_KB_VER_MCU 0x30 /* 48 */
#define XIAOMI_KB_VER_KEYBOARD 0x31 /* 49 */

/* Source / target addresses (bytes 2 & 3) */
#define XIAOMI_KB_ADDR_HOST 0x80 /* 128 (PAD_ADDRESS) */
#define XIAOMI_KB_ADDR_MCU 0x18 /* 24  (OBJECT_MCU) */
#define XIAOMI_KB_ADDR_KEYBOARD 0x38 /* 56  (OBJECT_KEYBOARD) */
#define XIAOMI_KB_ADDR_FLASH 0x39 /* 57  (OBJECT_FLASH) */

/* Command IDs (byte 4) */
#define XIAOMI_KB_CMD_VERSION 0x01 /* MCU or KB version */
#define XIAOMI_KB_CMD_UPGRADE_START 0x02
#define XIAOMI_KB_CMD_MCU_RESET 0x03
#define XIAOMI_KB_CMD_UPGRADE_END 0x04
#define XIAOMI_KB_CMD_UPGRADE_FLASH_OR_RESET 0x06 /* KB reset / MCU flash */
#define XIAOMI_KB_CMD_UPGRADE_DATA 0x11 /* inferred; ACK is 0x11 or 0x91 */
#define XIAOMI_KB_CMD_MCU_BOOT_INFO 0x12 /* 18 */
#define XIAOMI_KB_CMD_FIRMWARE_RECOVER 0x20 /* 32 */
#define XIAOMI_KB_CMD_TOUCHPAD_ENABLE 0x21 /* 33 */
#define XIAOMI_KB_CMD_KEYBOARD_ENABLE 0x22 /* 34 */
#define XIAOMI_KB_CMD_BACKLIGHT_ENABLE 0x23 /* 35 */
#define XIAOMI_KB_CMD_TOUCHPAD_SENSITIVITY 0x24 /* 36 */
#define XIAOMI_KB_CMD_POWER_STATE 0x25 /* 37 */
#define XIAOMI_KB_CMD_CAPS_LOCK 0x26 /* 38 */
#define XIAOMI_KB_CMD_WRITE_ACK 0x30 /* 48 */
#define XIAOMI_KB_CMD_MIAUTH_INIT 0x31 /* 49 */
#define XIAOMI_KB_CMD_MIAUTH_STEP3 0x32 /* 50 */
#define XIAOMI_KB_CMD_READ_KB_STATUS 0x52 /* 82 */
#define XIAOMI_KB_CMD_CONNECT_STATE 0xA1 /* 161 */

/* Response / async event command IDs (byte 4) */
#define XIAOMI_KB_RESP_KB_VERSION 0x01
#define XIAOMI_KB_RESP_UPGRADE_DATA_OK 0x91 /* -111 */
#define XIAOMI_KB_RESP_WRITE_ACK 0x30 /* 48 */
#define XIAOMI_KB_RESP_KB_STATUS 0x52 /* 82 */
#define XIAOMI_KB_RESP_ASYNC_EVENT 0x69 /* 105 */
#define XIAOMI_KB_RESP_CONNECT_STATE 0xA2 /* -94 */

/* Async event subtypes when byte 4 == XIAOMI_KB_RESP_ASYNC_EVENT (byte 6) */
#define XIAOMI_KB_EVENT_GSENSOR 0xA0 /* -96 */
#define XIAOMI_KB_EVENT_HALL 0xA1 /* -95 */
#define XIAOMI_KB_EVENT_PEN 0xA2 /* -94 */

/* Feature values */
#define XIAOMI_KB_VAL_DISABLE 0x00
#define XIAOMI_KB_VAL_ENABLE 0x01
#define XIAOMI_KB_VAL_FIRMWARE_RECOVER 0x36 /* 54 */

/* MCU reset magic ("WN80") */
#define XIAOMI_KB_RESET_MAGIC_0 0x57 /* 'W' (RESPONSE_TYPE) */
#define XIAOMI_KB_RESET_MAGIC_1 0x4E /* 'N' */
#define XIAOMI_KB_RESET_MAGIC_2 0x38 /* '8' */
#define XIAOMI_KB_RESET_MAGIC_3 0x30 /* '0' */

/* Firmware binary layout constants */
#define XIAOMI_KB_BIN_HEADER_SIZE 16
#define XIAOMI_KB_BIN_ADDR_OFFSET 0x1000 /* 4096 */
#define XIAOMI_MCU_BIN_HEADER_OFFSET 0x7FC0 /* 32704 */
#define XIAOMI_MCU_BIN_HEADER_SIZE 64
#define XIAOMI_MCU_BIN_FLASH_ADDR 0x00008000

/* Keyboard hardware tiers */
enum xiaomi_kb_type {
	XIAOMI_KB_TYPE_HIGH_OLD = 1, /* First hex digit '1' */
	XIAOMI_KB_TYPE_LOW = 2, /* First hex digit '2', '4', or other */
	XIAOMI_KB_TYPE_HIGH = 3, /* First hex digit '3' */
};

/* Connection state result from 0xA2 response */
enum xiaomi_kb_conn_result {
	XIAOMI_KB_CONN_DISCONNECTED = 0,
	XIAOMI_KB_CONN_CONNECTED,
	XIAOMI_KB_CONN_OVER_CHARGED,
	XIAOMI_KB_CONN_TRX_FAILED,
	XIAOMI_KB_CONN_PIN_FAILED,
	XIAOMI_KB_CONN_UNKNOWN,
};

struct xiaomi_kb_connect_state {
	enum xiaomi_kb_conn_result result;
	uint8_t raw_status;
	uint16_t voltage;
	uint16_t e_uart;
	uint32_t e_ppm;
	bool over_charged;
};

struct xiaomi_kb_version {
	uint16_t kb_version; /* e.g. 0x2015 -> "2015" */
	uint16_t wl_version;
	enum xiaomi_kb_type kb_type;
	bool has_touchpad;
};

struct xiaomi_kb_status {
	uint8_t touchpad_enabled;
	uint8_t keyboard_enabled;
	uint8_t backlight_enabled;
	uint8_t touchpad_sensitivity;
	uint8_t gsensor_raw[6];
	uint8_t pen_state;
	uint8_t pen_battery;
	uint8_t power_state;
};

struct xiaomi_kb_gsensor {
	int16_t x;
	int16_t y;
	int16_t z;
};

struct xiaomi_kb_pen_state {
	uint8_t state;
	uint8_t battery;
};

enum xiaomi_kb_report_type {
	XIAOMI_KB_REPORT_UNKNOWN = 0,
	XIAOMI_KB_REPORT_CONNECT,
	XIAOMI_KB_REPORT_GSENSOR,
	XIAOMI_KB_REPORT_HALL,
	XIAOMI_KB_REPORT_PEN,
};

struct xiaomi_kb_async_report {
	enum xiaomi_kb_report_type type;
	union {
		struct xiaomi_kb_connect_state connect;
		struct xiaomi_kb_gsensor gsensor;
		uint8_t hall_state;
		struct xiaomi_kb_pen_state pen;
	};
};

struct xiaomi_kb_bin_header {
	uint32_t length; /* Stored in 4 bytes; MIUI reads low 16 bits as mBinLength */
	uint32_t start_addr;
	uint8_t checksum;
	uint16_t version;
	const uint8_t *payload;
	size_t payload_len;
};

struct xiaomi_mcu_bin_header {
	char start_flag[8]; /* 7 bytes + NUL */
	uint8_t chip_id[2];
	uint32_t ro_data;
	uint32_t ram_code;
	uint32_t ram_code_len;
	uint32_t run_start_addr;
	uint16_t pid;
	uint16_t vid;
	char version[17]; /* 16 bytes + NUL */
	uint8_t device_type;
	uint32_t bin_length;
	uint32_t checksum;
	const uint8_t
		*payload; /* Points to offset XIAOMI_MCU_BIN_HEADER_OFFSET */
	size_t payload_len;
};

/* Checksum helpers */
uint8_t xiaomi_kb_checksum(const uint8_t *data, size_t len);
bool xiaomi_kb_verify_checksum(const uint8_t *data, size_t len,
			       uint8_t expected);

/* General / query / control command builders (return packet length or -errno) */
int xiaomi_kb_build_get_connect_state(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_mcu_version(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_mcu_boot_info(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_mcu_reset(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_kb_version(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_kb_status(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_get_write_ack(uint8_t *buf, size_t buf_len, uint8_t target);
int xiaomi_kb_build_write_kb_status(uint8_t *buf, size_t buf_len,
				    uint8_t target, uint8_t value);
int xiaomi_kb_build_miauth_init(uint8_t *buf, size_t buf_len);
int xiaomi_kb_build_miauth_step3(uint8_t *buf, size_t buf_len,
				 const uint8_t key_meta[4],
				 const uint8_t challenge[16]);

/* Keyboard firmware upgrade command builders */
int xiaomi_kb_build_kb_upgrade_start(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_kb_bin_header *hdr);
int xiaomi_kb_build_kb_upgrade_data(uint8_t *buf, size_t buf_len,
				    const struct xiaomi_kb_bin_header *hdr,
				    uint32_t offset, size_t pkt_len);
int xiaomi_kb_build_kb_upgrade_end(uint8_t *buf, size_t buf_len,
				   const struct xiaomi_kb_bin_header *hdr);
int xiaomi_kb_build_kb_upgrade_reset(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_kb_bin_header *hdr);

/* MCU firmware upgrade command builders */
int xiaomi_kb_build_mcu_upgrade_start(uint8_t *buf, size_t buf_len,
				      const struct xiaomi_mcu_bin_header *hdr,
				      uint8_t year_low_byte, uint8_t month,
				      uint8_t day);
int xiaomi_kb_build_mcu_upgrade_data(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_mcu_bin_header *hdr,
				     uint32_t offset, size_t pkt_len);
int xiaomi_kb_build_mcu_upgrade_end(uint8_t *buf, size_t buf_len,
				    const struct xiaomi_mcu_bin_header *hdr);
int xiaomi_kb_build_mcu_upgrade_flash(uint8_t *buf, size_t buf_len,
				      const struct xiaomi_mcu_bin_header *hdr);

/* Response & async report parsers (return 0 on success or -errno) */
int xiaomi_kb_parse_connect_state(const uint8_t *buf, size_t len,
				  struct xiaomi_kb_connect_state *out);
int xiaomi_kb_parse_mcu_version(const uint8_t *buf, size_t len, char out[17]);
int xiaomi_kb_parse_kb_version(const uint8_t *buf, size_t len,
			       struct xiaomi_kb_version *out);
int xiaomi_kb_parse_mcu_ack(const uint8_t *buf, size_t len);
int xiaomi_kb_parse_kb_status(const uint8_t *buf, size_t len,
			      struct xiaomi_kb_status *out);
int xiaomi_kb_parse_write_ack(const uint8_t *buf, size_t len, uint8_t *target,
			      uint8_t *value);
bool xiaomi_kb_parse_mcu_reset_ok(const uint8_t *buf, size_t len);
int xiaomi_kb_parse_async_report(const uint8_t *buf, size_t len,
				 struct xiaomi_kb_async_report *out);

/* Upgrade response parsers */
int xiaomi_kb_parse_upgrade_start_resp(const uint8_t *buf, size_t len);
int xiaomi_kb_parse_upgrade_data_resp(const uint8_t *buf, size_t len,
				      bool is_mcu);
int xiaomi_kb_parse_upgrade_end_resp(const uint8_t *buf, size_t len);
int xiaomi_kb_parse_upgrade_flash_or_reset_resp(const uint8_t *buf, size_t len);

/* Firmware binary header parsers */
int xiaomi_kb_parse_kb_bin_header(const uint8_t *file_buf, size_t file_len,
				  struct xiaomi_kb_bin_header *out);
int xiaomi_kb_parse_mcu_bin_header(const uint8_t *file_buf, size_t file_len,
				   struct xiaomi_mcu_bin_header *out);

#endif /* HID_XIAOMI_PROTOCOL_H */
