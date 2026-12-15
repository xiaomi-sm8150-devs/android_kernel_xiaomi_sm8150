// SPDX-License-Identifier: GPL-2.0-or-later
/*
 *  HID driver for the Xiaomi Mi Pad 5 keyboard.
 *
 *  Copyright (c) 2026 Sebastiano Barezzi <seba@sebaubuntu.dev>
 */

#include "hid-xiaomi-protocol.h"

#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>

/* Little-endian helpers (avoids kernel-version unaligned header churn) */
static inline uint16_t get_u16_le(const uint8_t *p)
{
	return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t get_u32_le(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static inline void put_u16_le(uint8_t *p, uint16_t v)
{
	p[0] = v & 0xFF;
	p[1] = (v >> 8) & 0xFF;
}

static inline void put_u32_le(uint8_t *p, uint32_t v)
{
	p[0] = v & 0xFF;
	p[1] = (v >> 8) & 0xFF;
	p[2] = (v >> 16) & 0xFF;
	p[3] = (v >> 24) & 0xFF;
}

static inline void put_u24_le(uint8_t *p, uint32_t v)
{
	p[0] = v & 0xFF;
	p[1] = (v >> 8) & 0xFF;
	p[2] = (v >> 16) & 0xFF;
}

/* -------------------------------------------------------------------------
 * Checksum helpers
 * ------------------------------------------------------------------------- */

uint8_t xiaomi_kb_checksum(const uint8_t *data, size_t len)
{
	uint8_t sum = 0;
	size_t i;

	for (i = 0; i < len; i++)
		sum += data[i];

	return sum;
}

bool xiaomi_kb_verify_checksum(const uint8_t *data, size_t len,
			       uint8_t expected)
{
	return xiaomi_kb_checksum(data, len) == expected;
}

/* -------------------------------------------------------------------------
 * General / query / control command builders
 * ------------------------------------------------------------------------- */

int xiaomi_kb_build_get_connect_state(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 8)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_CONNECT_STATE;
	buf[5] = 0x01;
	buf[6] = 0x01;
	buf[7] = xiaomi_kb_checksum(buf, 7);

	return 8;
}

int xiaomi_kb_build_get_mcu_version(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 7)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_VERSION;
	buf[5] = 0x00;
	buf[6] = xiaomi_kb_checksum(buf, 6);

	return 7;
}

int xiaomi_kb_build_get_mcu_boot_info(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 8)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_MCU_BOOT_INFO;
	buf[5] = 0x01;
	buf[6] = 0x00;
	buf[7] = xiaomi_kb_checksum(buf, 7);

	return 8;
}

int xiaomi_kb_build_get_mcu_reset(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 11)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_MCU_RESET;
	buf[5] = 0x04;
	buf[6] = XIAOMI_KB_RESET_MAGIC_0;
	buf[7] = XIAOMI_KB_RESET_MAGIC_1;
	buf[8] = XIAOMI_KB_RESET_MAGIC_2;
	buf[9] = XIAOMI_KB_RESET_MAGIC_3;
	buf[10] = xiaomi_kb_checksum(buf, 10);

	return 11;
}

int xiaomi_kb_build_get_kb_version(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 8)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_VERSION;
	buf[5] = 0x01;
	buf[6] = 0x01;
	buf[7] = xiaomi_kb_checksum(buf, 7);

	return 8;
}

int xiaomi_kb_build_get_kb_status(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 7)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_READ_KB_STATUS;
	buf[5] = 0x00;
	buf[6] = xiaomi_kb_checksum(buf, 6);

	return 7;
}

int xiaomi_kb_build_get_write_ack(uint8_t *buf, size_t buf_len, uint8_t target)
{
	if (buf_len < 8)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_WRITE_ACK;
	buf[5] = 0x01;
	buf[6] = target;
	buf[7] = xiaomi_kb_checksum(buf, 7);

	return 8;
}

int xiaomi_kb_build_write_kb_status(uint8_t *buf, size_t buf_len,
				    uint8_t target, uint8_t value)
{
	if (buf_len < 8)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_SHORT;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = target;
	buf[5] = 0x01;
	buf[6] = value;
	buf[7] = xiaomi_kb_checksum(buf, 7);

	return 8;
}

int xiaomi_kb_build_miauth_init(uint8_t *buf, size_t buf_len)
{
	if (buf_len < 13)
		return -EINVAL;

	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_MIAUTH_INIT;
	buf[5] = 0x06;
	memcpy(&buf[6], "MIAUTH", 6);
	buf[12] = xiaomi_kb_checksum(buf, 12);

	return 13;
}

int xiaomi_kb_build_miauth_step3(uint8_t *buf, size_t buf_len,
				 const uint8_t key_meta[4],
				 const uint8_t challenge[16])
{
	if (buf_len < 27)
		return -EINVAL;

	memset(buf, 0, 27);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_KEYBOARD;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_MIAUTH_STEP3;
	buf[5] = 0x14; /* 20 */
	if (key_meta)
		memcpy(&buf[6], key_meta, 4);
	if (challenge)
		memcpy(&buf[10], challenge, 16);
	buf[26] = xiaomi_kb_checksum(buf, 26);

	return 27;
}

/* -------------------------------------------------------------------------
 * Keyboard firmware upgrade command builders
 * ------------------------------------------------------------------------- */

static int build_kb_upgrade_ctrl(uint8_t *buf, size_t buf_len, uint8_t cmd,
				 const struct xiaomi_kb_bin_header *hdr)
{
	if (!hdr || buf_len < XIAOMI_KB_PKT_SIZE_SHORT)
		return -EINVAL;

	memset(buf, 0, XIAOMI_KB_PKT_SIZE_SHORT);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = cmd;
	buf[5] = 11;
	put_u32_le(&buf[6], hdr->length);
	put_u32_le(&buf[10], hdr->start_addr);
	buf[14] = hdr->checksum;
	put_u16_le(&buf[15], hdr->version);
	buf[17] = xiaomi_kb_checksum(buf, 17);

	return XIAOMI_KB_PKT_SIZE_SHORT;
}

int xiaomi_kb_build_kb_upgrade_start(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_kb_bin_header *hdr)
{
	return build_kb_upgrade_ctrl(buf, buf_len, XIAOMI_KB_CMD_UPGRADE_START,
				     hdr);
}

int xiaomi_kb_build_kb_upgrade_end(uint8_t *buf, size_t buf_len,
				   const struct xiaomi_kb_bin_header *hdr)
{
	return build_kb_upgrade_ctrl(buf, buf_len, XIAOMI_KB_CMD_UPGRADE_END,
				     hdr);
}

int xiaomi_kb_build_kb_upgrade_data(uint8_t *buf, size_t buf_len,
				    const struct xiaomi_kb_bin_header *hdr,
				    uint32_t offset, size_t pkt_len)
{
	size_t chunk_len;

	if (!hdr || !hdr->payload || offset >= hdr->payload_len)
		return -EINVAL;
	if ((pkt_len != XIAOMI_KB_PKT_SIZE_SHORT &&
	     pkt_len != XIAOMI_KB_PKT_SIZE_LONG) ||
	    buf_len < pkt_len)
		return -EINVAL;

	memset(buf, 0, pkt_len);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_DATA;
	put_u24_le(&buf[6], offset + XIAOMI_KB_BIN_ADDR_OFFSET);

	if (pkt_len == XIAOMI_KB_PKT_SIZE_SHORT) {
		chunk_len = min_t(size_t, 20, hdr->payload_len - offset);
		buf[5] = 24;
		buf[9] = (uint8_t)chunk_len;
		memcpy(&buf[10], hdr->payload + offset, chunk_len);
		buf[31] = xiaomi_kb_checksum(buf, 31);
	} else {
		chunk_len = min_t(size_t, 52, hdr->payload_len - offset);
		buf[5] = (uint8_t)(chunk_len + 4);
		buf[9] = (uint8_t)chunk_len;
		memcpy(&buf[10], hdr->payload + offset, chunk_len);
		buf[10 + chunk_len] = xiaomi_kb_checksum(buf, 10 + chunk_len);
	}

	return (int)pkt_len;
}

int xiaomi_kb_build_kb_upgrade_reset(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_kb_bin_header *hdr)
{
	if (!hdr || buf_len < XIAOMI_KB_PKT_SIZE_SHORT)
		return -EINVAL;

	memset(buf, 0, XIAOMI_KB_PKT_SIZE_SHORT);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_KEYBOARD;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_FLASH_OR_RESET;
	buf[5] = 4;
	put_u32_le(&buf[6], hdr->start_addr);
	buf[10] = xiaomi_kb_checksum(buf, 10);

	return XIAOMI_KB_PKT_SIZE_SHORT;
}

/* -------------------------------------------------------------------------
 * MCU firmware upgrade command builders
 * ------------------------------------------------------------------------- */

int xiaomi_kb_build_mcu_upgrade_start(uint8_t *buf, size_t buf_len,
				      const struct xiaomi_mcu_bin_header *hdr,
				      uint8_t year_low_byte, uint8_t month,
				      uint8_t day)
{
	if (!hdr || buf_len < XIAOMI_KB_PKT_SIZE_SHORT)
		return -EINVAL;

	memset(buf, 0, XIAOMI_KB_PKT_SIZE_SHORT);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_START;
	buf[5] = 25;
	put_u32_le(&buf[6], hdr->bin_length);
	/* bytes[10..13] = 0 */
	put_u32_le(&buf[14], hdr->checksum);
	put_u32_le(&buf[18], XIAOMI_MCU_BIN_FLASH_ADDR);
	put_u16_le(&buf[22], hdr->vid);
	put_u16_le(&buf[24], hdr->pid);
	buf[26] = 0x01;
	buf[27] = XIAOMI_KB_ADDR_MCU;
	buf[28] = year_low_byte;
	buf[29] = month;
	buf[30] = day;
	buf[31] = xiaomi_kb_checksum(buf, 31);

	return XIAOMI_KB_PKT_SIZE_SHORT;
}

int xiaomi_kb_build_mcu_upgrade_data(uint8_t *buf, size_t buf_len,
				     const struct xiaomi_mcu_bin_header *hdr,
				     uint32_t offset, size_t pkt_len)
{
	size_t chunk_len;

	if (!hdr || !hdr->payload || offset >= hdr->payload_len)
		return -EINVAL;
	if ((pkt_len != XIAOMI_KB_PKT_SIZE_SHORT &&
	     pkt_len != XIAOMI_KB_PKT_SIZE_LONG) ||
	    buf_len < pkt_len)
		return -EINVAL;

	memset(buf, 0, pkt_len);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_DATA;
	put_u24_le(&buf[6], offset);

	if (pkt_len == XIAOMI_KB_PKT_SIZE_SHORT) {
		chunk_len = min_t(size_t, 20, hdr->payload_len - offset);
		buf[5] = 24;
		buf[9] = (uint8_t)chunk_len;
		memcpy(&buf[10], hdr->payload + offset, chunk_len);
		buf[31] = xiaomi_kb_checksum(buf, 31);
	} else {
		chunk_len = min_t(size_t, 52, hdr->payload_len - offset);
		buf[5] = 56;
		buf[9] = 52;
		memcpy(&buf[10], hdr->payload + offset, chunk_len);
		buf[62] = xiaomi_kb_checksum(buf, 62);
	}

	return (int)pkt_len;
}

int xiaomi_kb_build_mcu_upgrade_end(uint8_t *buf, size_t buf_len,
				    const struct xiaomi_mcu_bin_header *hdr)
{
	if (!hdr || buf_len < XIAOMI_KB_PKT_SIZE_SHORT)
		return -EINVAL;

	memset(buf, 0, XIAOMI_KB_PKT_SIZE_SHORT);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_END;
	buf[5] = 21;
	put_u32_le(&buf[6], hdr->bin_length);
	put_u32_le(&buf[14], hdr->checksum);
	buf[19] = 0x80;
	put_u16_le(&buf[22], hdr->vid);
	put_u16_le(&buf[24], hdr->pid);
	buf[26] = XIAOMI_KB_ADDR_MCU;
	buf[27] = xiaomi_kb_checksum(buf, 27);

	return XIAOMI_KB_PKT_SIZE_SHORT;
}

int xiaomi_kb_build_mcu_upgrade_flash(uint8_t *buf, size_t buf_len,
				      const struct xiaomi_mcu_bin_header *hdr)
{
	if (!hdr || buf_len < XIAOMI_KB_PKT_SIZE_SHORT)
		return -EINVAL;

	memset(buf, 0, XIAOMI_KB_PKT_SIZE_SHORT);
	buf[0] = XIAOMI_KB_REPORT_LONG;
	buf[1] = XIAOMI_KB_VER_MCU;
	buf[2] = XIAOMI_KB_ADDR_HOST;
	buf[3] = XIAOMI_KB_ADDR_MCU;
	buf[4] = XIAOMI_KB_CMD_UPGRADE_FLASH_OR_RESET;
	buf[5] = 4;
	put_u32_le(&buf[6], hdr->bin_length);
	buf[10] = xiaomi_kb_checksum(buf, 10);

	return XIAOMI_KB_PKT_SIZE_SHORT;
}

/* -------------------------------------------------------------------------
 * Response & async report parsers
 * ------------------------------------------------------------------------- */

int xiaomi_kb_parse_connect_state(const uint8_t *buf, size_t len,
				  struct xiaomi_kb_connect_state *out)
{
	if (!buf || !out || len < 19)
		return -EINVAL;
	if (buf[4] != XIAOMI_KB_RESP_CONNECT_STATE)
		return -EPROTO;

	out->raw_status = buf[9];
	out->voltage = get_u16_le(&buf[10]);
	out->e_uart = get_u16_le(&buf[12]);
	out->e_ppm = get_u32_le(&buf[14]);
	out->over_charged = (buf[18] == 1);

	if (out->over_charged)
		out->result = XIAOMI_KB_CONN_OVER_CHARGED;
	else if ((out->raw_status & 0x03) == 0x01)
		out->result = XIAOMI_KB_CONN_TRX_FAILED;
	else if ((out->raw_status & 0x63) == 0x43)
		out->result = XIAOMI_KB_CONN_PIN_FAILED;
	else if ((out->raw_status & 0x03) == 0x00)
		out->result = XIAOMI_KB_CONN_DISCONNECTED;
	else if ((out->raw_status & 0x63) == 0x23)
		out->result = XIAOMI_KB_CONN_CONNECTED;
	else
		out->result = XIAOMI_KB_CONN_UNKNOWN;

	return 0;
}

int xiaomi_kb_parse_mcu_version(const uint8_t *buf, size_t len, char out[17])
{
	if (!buf || !out || len < 31)
		return -EINVAL;
	if (buf[6] != 0x02)
		return -EPROTO;
	if (!xiaomi_kb_verify_checksum(buf, 30, buf[30]))
		return -EBADMSG;

	memcpy(out, &buf[7], 16);
	out[16] = '\0';

	return 0;
}

int xiaomi_kb_parse_kb_version(const uint8_t *buf, size_t len,
			       struct xiaomi_kb_version *out)
{
	uint8_t top_nibble;

	if (!buf || !out || len < 10)
		return -EINVAL;
	if (buf[4] != XIAOMI_KB_RESP_KB_VERSION)
		return -EPROTO;

	out->kb_version = get_u16_le(&buf[6]);
	out->wl_version = get_u16_le(&buf[8]);

	top_nibble = (out->kb_version >> 12) & 0x0F;
	if (top_nibble == 0x1)
		out->kb_type = XIAOMI_KB_TYPE_HIGH_OLD;
	else if (top_nibble == 0x3)
		out->kb_type = XIAOMI_KB_TYPE_HIGH;
	else
		out->kb_type = XIAOMI_KB_TYPE_LOW;

	out->has_touchpad = (out->kb_type != XIAOMI_KB_TYPE_LOW);

	return 0;
}

int xiaomi_kb_parse_mcu_ack(const uint8_t *buf, size_t len)
{
	if (!buf || len < 9)
		return -EINVAL;
	if (buf[7] != 0x00)
		return -EIO;
	if (!xiaomi_kb_verify_checksum(buf, 8, buf[8]))
		return -EBADMSG;

	return 0;
}

int xiaomi_kb_parse_kb_status(const uint8_t *buf, size_t len,
			      struct xiaomi_kb_status *out)
{
	if (!buf || !out || len < 20)
		return -EINVAL;
	if (buf[4] != XIAOMI_KB_RESP_KB_STATUS)
		return -EPROTO;
	if (!xiaomi_kb_verify_checksum(buf, 19, buf[19]))
		return -EBADMSG;

	out->touchpad_enabled = buf[6];
	out->keyboard_enabled = buf[7];
	out->backlight_enabled = buf[8];
	out->touchpad_sensitivity = buf[9];
	memcpy(out->gsensor_raw, &buf[10], 6);
	out->pen_state = buf[16];
	out->pen_battery = buf[17];
	out->power_state = buf[18];

	return 0;
}

int xiaomi_kb_parse_write_ack(const uint8_t *buf, size_t len, uint8_t *target,
			      uint8_t *value)
{
	if (!buf || len < 9)
		return -EINVAL;
	if (buf[4] != XIAOMI_KB_RESP_WRITE_ACK)
		return -EPROTO;
	if (!xiaomi_kb_verify_checksum(buf, 8, buf[8]))
		return -EBADMSG;

	if (target)
		*target = buf[6];
	if (value)
		*value = buf[7];

	return 0;
}

bool xiaomi_kb_parse_mcu_reset_ok(const uint8_t *buf, size_t len)
{
	if (!buf || len < 7)
		return false;

	return !(buf[0] == 0x24 && buf[1] == 0x31 && buf[6] == 0x00);
}

int xiaomi_kb_parse_async_report(const uint8_t *buf, size_t len,
				 struct xiaomi_kb_async_report *out)
{
	if (!buf || !out || len < 10)
		return -EINVAL;
	if (buf[0] != XIAOMI_KB_REPORT_ASYNC ||
	    buf[2] != XIAOMI_KB_ADDR_KEYBOARD)
		return -EPROTO;

	memset(out, 0, sizeof(*out));

	switch (buf[4]) {
	case XIAOMI_KB_RESP_CONNECT_STATE:
		out->type = XIAOMI_KB_REPORT_CONNECT;
		return xiaomi_kb_parse_connect_state(buf, len, &out->connect);

	case XIAOMI_KB_RESP_ASYNC_EVENT:
		switch (buf[6]) {
		case XIAOMI_KB_EVENT_GSENSOR:
			if (len < 15)
				return -EINVAL;
			if (!xiaomi_kb_verify_checksum(buf, 14, buf[14]))
				return -EBADMSG;
			out->type = XIAOMI_KB_REPORT_GSENSOR;
			out->gsensor.x = (int16_t)get_u16_le(&buf[8]);
			out->gsensor.y = (int16_t)get_u16_le(&buf[10]);
			out->gsensor.z = (int16_t)get_u16_le(&buf[12]);
			return 0;

		case XIAOMI_KB_EVENT_HALL:
			out->type = XIAOMI_KB_REPORT_HALL;
			out->hall_state = buf[8];
			return 0;

		case XIAOMI_KB_EVENT_PEN:
			out->type = XIAOMI_KB_REPORT_PEN;
			out->pen.state = buf[8];
			out->pen.battery = buf[9];
			return 0;

		default:
			out->type = XIAOMI_KB_REPORT_UNKNOWN;
			return -EPROTO;
		}

	default:
		out->type = XIAOMI_KB_REPORT_UNKNOWN;
		return -EPROTO;
	}
}

/* -------------------------------------------------------------------------
 * Upgrade response parsers
 * ------------------------------------------------------------------------- */

int xiaomi_kb_parse_upgrade_start_resp(const uint8_t *buf, size_t len)
{
	if (!buf || len < 9)
		return -EINVAL;
	if (buf[6] != 0x00 || buf[7] != 0x00)
		return -EIO;
	if (!xiaomi_kb_verify_checksum(buf, 8, buf[8]))
		return -EBADMSG;

	return 0;
}

int xiaomi_kb_parse_upgrade_data_resp(const uint8_t *buf, size_t len,
				      bool is_mcu)
{
	if (!buf || len < 7)
		return -EINVAL;
	if (buf[4] != XIAOMI_KB_RESP_UPGRADE_DATA_OK &&
	    (is_mcu || buf[4] != XIAOMI_KB_CMD_UPGRADE_DATA))
		return -EPROTO;

	return buf[6] == 0x00 ? 0 : -EIO;
}

int xiaomi_kb_parse_upgrade_end_resp(const uint8_t *buf, size_t len)
{
	if (!buf || len < 7)
		return -EINVAL;
	if (buf[6] == 0x01)
		return -EAGAIN; /* Device busy, retry */

	return buf[6] == 0x00 ? 0 : -EIO;
}

int xiaomi_kb_parse_upgrade_flash_or_reset_resp(const uint8_t *buf, size_t len)
{
	if (!buf || len < 8)
		return -EINVAL;
	if (buf[6] != 0x00)
		return -EIO;
	if (!xiaomi_kb_verify_checksum(buf, 7, buf[7]))
		return -EBADMSG;

	return 0;
}

/* -------------------------------------------------------------------------
 * Firmware binary header parsers
 * ------------------------------------------------------------------------- */

int xiaomi_kb_parse_kb_bin_header(const uint8_t *file_buf, size_t file_len,
				  struct xiaomi_kb_bin_header *out)
{
	uint8_t payload_sum;
	uint8_t expected_sum;

	if (!file_buf || !out || file_len <= 64)
		return -EINVAL;

	out->length = get_u32_le(&file_buf[0]);
	out->start_addr = get_u32_le(&file_buf[4]);
	out->checksum = file_buf[8];
	out->version = get_u16_le(&file_buf[9]);
	out->payload = file_buf + XIAOMI_KB_BIN_HEADER_SIZE;
	out->payload_len = file_len - XIAOMI_KB_BIN_HEADER_SIZE;

	/* Two's-complement 8-bit checksum over the payload */
	payload_sum = xiaomi_kb_checksum(out->payload, out->payload_len);
	expected_sum = (uint8_t)((~payload_sum) + 1);
	if (expected_sum != out->checksum)
		return -EBADMSG;

	return 0;
}

int xiaomi_kb_parse_mcu_bin_header(const uint8_t *file_buf, size_t file_len,
				   struct xiaomi_mcu_bin_header *out)
{
	const uint8_t *h;

	if (!file_buf || !out ||
	    file_len <=
		    XIAOMI_MCU_BIN_HEADER_OFFSET + XIAOMI_MCU_BIN_HEADER_SIZE)
		return -EINVAL;

	h = file_buf + XIAOMI_MCU_BIN_HEADER_OFFSET;

	if (!xiaomi_kb_verify_checksum(h, 63, h[63]))
		return -EBADMSG;

	memcpy(out->start_flag, &h[0], 7);
	out->start_flag[7] = '\0';
	out->chip_id[0] = h[7];
	out->chip_id[1] = h[8];
	out->ro_data = get_u32_le(&h[9]);
	out->ram_code = get_u32_le(&h[13]);
	out->ram_code_len = get_u32_le(&h[17]);
	out->run_start_addr = get_u32_le(&h[21]);
	out->pid = get_u16_le(&h[25]);
	out->vid = get_u16_le(&h[27]);
	/* h[29..30] skipped in McuUpgradeHelper */
	memcpy(out->version, &h[31], 16);
	out->version[16] = '\0';
	out->device_type = h[47];
	out->bin_length = get_u32_le(&h[48]);
	out->checksum = get_u32_le(&h[52]);
	out->payload = h;
	out->payload_len = file_len - XIAOMI_MCU_BIN_HEADER_OFFSET;

	return 0;
}
