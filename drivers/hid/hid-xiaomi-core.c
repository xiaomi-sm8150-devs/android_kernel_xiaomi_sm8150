// SPDX-License-Identifier: GPL-2.0-or-later
/*
 *  HID driver for the Xiaomi Mi Pad 5 keyboard.
 *
 *  Copyright (c) 2024 Sebastiano Barezzi <seba@sebaubuntu.dev>
 */

/**
 * This driver is needed to support the Xiaomi Mi Pad 5 keyboard due to their engineering mess.
 * The keyboard controller is in the tablet, and the keyboard connects through pogo pins.
 * The controllers appears as a USB HID device, but without being aware of its presence.
 * The driver, thanks to the original Xiaomi driver needed for power juice, will add and remove the
 * Linux input device when the keyboard is connected and disconnected.
 */

#include <linux/hid.h>
#include <linux/input.h>
#include <linux/input/usbkbd-xiaomi.h>
#include <linux/list.h>
#include <linux/module.h>
#include <linux/completion.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/usb.h>
#include <linux/types.h>
#include <linux/workqueue.h>

#include "hid-ids.h"
#include "hid-xiaomi-protocol.h"

/**
 * Wait interval for the connection check to let the IRQ handler to settle down.
 */
#define CONNECTION_WAIT_INTERVAL 100 /* msec */
#define CONNECTION_QUERY_TIMEOUT 500 /* msec */

enum xiaomi_query_type {
	XIAOMI_QUERY_NONE = 0,
	XIAOMI_QUERY_CONNECT,
	XIAOMI_QUERY_VERSION,
};

struct xiaomi_priv {
	struct list_head list;

	struct hid_device *hdev;

	bool enabled;
	struct mutex enabled_lock;

	struct workqueue_struct *connection_wq;
	struct delayed_work connection_work;

	bool is_touchpad;

	// Vendor interface, used for connection queries and never stopped
	bool query_capable;
	spinlock_t query_lock;
	enum xiaomi_query_type query_type;
	bool query_connected;
	struct xiaomi_kb_version query_version;
	struct completion query_done;
};

// List of all instances
static struct list_head instances = LIST_HEAD_INIT(instances);
static DEFINE_MUTEX(instances_lock);

// Keyboard connection status, false by default
static bool connected;

// Whether the keyboard has a touchpad, false by default
static bool has_touchpad;

static int xiaomi_raw_event(struct hid_device *hdev, struct hid_report *report,
			    u8 *data, int size)
{
	struct xiaomi_priv *priv = hid_get_drvdata(hdev);
	struct xiaomi_kb_connect_state conn;
	struct xiaomi_kb_version ver;
	unsigned long flags;

	if (!priv->query_capable)
		return 0;

	spin_lock_irqsave(&priv->query_lock, flags);
	switch (priv->query_type) {
	case XIAOMI_QUERY_CONNECT:
		if (!xiaomi_kb_parse_connect_state(data, size, &conn)) {
			priv->query_connected =
				(conn.result == XIAOMI_KB_CONN_CONNECTED);
			priv->query_type = XIAOMI_QUERY_NONE;
			complete(&priv->query_done);
		}
		break;
	case XIAOMI_QUERY_VERSION:
		if (!xiaomi_kb_parse_kb_version(data, size, &ver)) {
			priv->query_version = ver;
			priv->query_type = XIAOMI_QUERY_NONE;
			complete(&priv->query_done);
		}
		break;
	default:
		break;
	}
	spin_unlock_irqrestore(&priv->query_lock, flags);

	return 0;
}

static int xiaomi_send_query(struct xiaomi_priv *priv,
			     enum xiaomi_query_type type, const u8 *cmd,
			     int len)
{
	struct hid_device *hdev = priv->hdev;
	unsigned long flags;
	u8 *buf;
	int ret;

	// Must be DMA-able
	buf = kmemdup(cmd, len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	spin_lock_irqsave(&priv->query_lock, flags);
	reinit_completion(&priv->query_done);
	priv->query_type = type;
	spin_unlock_irqrestore(&priv->query_lock, flags);

	ret = hid_hw_output_report(hdev, buf, len);
	if (ret < 0) {
		goto out;
	}

	if (!wait_for_completion_timeout(
		    &priv->query_done,
		    msecs_to_jiffies(CONNECTION_QUERY_TIMEOUT))) {
		ret = -ETIMEDOUT;
		goto out;
	}

	ret = 0;
out:
	spin_lock_irqsave(&priv->query_lock, flags);
	priv->query_type = XIAOMI_QUERY_NONE;
	spin_unlock_irqrestore(&priv->query_lock, flags);

	kfree(buf);
	return ret;
}

static const char *xiaomi_kb_type_str(enum xiaomi_kb_type type)
{
	switch (type) {
	case XIAOMI_KB_TYPE_HIGH_OLD:
		return "high-old";
	case XIAOMI_KB_TYPE_LOW:
		return "low";
	case XIAOMI_KB_TYPE_HIGH:
		return "high";
	default:
		return "unknown";
	}
}

static int xiaomi_query(struct xiaomi_priv *priv, bool *state)
{
	struct hid_device *hdev = priv->hdev;
	u8 cmd[XIAOMI_KB_PKT_SIZE_SHORT];
	int len, ret;

	// Make sure the input endpoint is being polled
	ret = hid_hw_open(hdev);
	if (ret)
		return ret;

	len = xiaomi_kb_build_get_connect_state(cmd, sizeof(cmd));
	if (len < 0) {
		ret = len;
		goto out_close;
	}

	ret = xiaomi_send_query(priv, XIAOMI_QUERY_CONNECT, cmd, len);
	if (ret) {
		hid_err(hdev, "connection query failed: %d\n", ret);
		goto out_close;
	}

	*state = priv->query_connected;

	if (*state) {
		len = xiaomi_kb_build_get_kb_version(cmd, sizeof(cmd));
		if (len > 0 &&
		    !xiaomi_send_query(priv, XIAOMI_QUERY_VERSION, cmd, len)) {
			has_touchpad = priv->query_version.has_touchpad;
			hid_info(
				hdev,
				"keyboard version: %04x, wireless: %04x, type: %s (%d), touchpad: %s\n",
				priv->query_version.kb_version,
				priv->query_version.wl_version,
				xiaomi_kb_type_str(priv->query_version.kb_type),
				priv->query_version.kb_type,
				has_touchpad ? "yes" : "no");
		} else {
			hid_warn(
				hdev,
				"keyboard version query failed, assuming no touchpad\n");
			has_touchpad = false;
		}
	} else {
		has_touchpad = false;
	}

out_close:
	hid_hw_close(hdev);
	return ret;
}

// Called by vendor driver
int xiaomi_keyboard_connection_query(bool *state)
{
	struct xiaomi_priv *instance;
	int ret = -ENODEV;

	// Held for the whole query to keep the instance from being removed
	mutex_lock(&instances_lock);
	list_for_each_entry(instance, &instances, list) {
		if (instance->query_capable) {
			ret = xiaomi_query(instance, state);
			break;
		}
	}
	mutex_unlock(&instances_lock);

	return ret;
}

// Called by vendor driver
void xiaomi_keyboard_connection_change(bool _connected)
{
	struct xiaomi_priv *instance;

	connected = _connected;

	mutex_lock(&instances_lock);
	list_for_each_entry(instance, &instances, list) {
		// Schedule the work, wait a sec before toggling the keyboard
		mod_delayed_work(instance->connection_wq,
				 &instance->connection_work,
				 msecs_to_jiffies(CONNECTION_WAIT_INTERVAL));
	}
	mutex_unlock(&instances_lock);
}

/**
 * Updates the HID device status in a safe way.
 * Needed to avoid a double-free in the HID core.
 */
static int xiaomi_safe_toggle(struct hid_device *hdev, bool enable)
{
	struct xiaomi_priv *priv = hid_get_drvdata(hdev);
	int ret = 0;

	mutex_lock(&priv->enabled_lock);

	if (priv->enabled == enable) {
		goto done;
	}

	if (enable) {
		ret = hid_hw_start(hdev, priv->query_capable ?
						 HID_CONNECT_HIDRAW :
						 HID_CONNECT_DEFAULT);
		if (ret) {
			hid_err(hdev, "hid_hw_start failed\n");
			goto done;
		}
	} else {
		hid_hw_stop(hdev);
	}

	priv->enabled = enable;

done:
	mutex_unlock(&priv->enabled_lock);

	return ret;
}

static void xiaomi_connection_work(struct work_struct *work)
{
	struct xiaomi_priv *priv = container_of(
		to_delayed_work(work), struct xiaomi_priv, connection_work);
	struct hid_device *hdev = priv->hdev;

	// Keep the vendor interface alive to be able to query the connection status
	xiaomi_safe_toggle(hdev, priv->query_capable ||
					 (connected && (!priv->is_touchpad ||
							has_touchpad)));
}

static int xiaomi_input_mapping(struct hid_device *hdev, struct hid_input *hi,
				struct hid_field *field,
				struct hid_usage *usage, unsigned long **bit,
				int *max)
{
	if (!has_touchpad) {
		switch (field->application) {
		case HID_GD_MOUSE:
		case HID_GD_POINTER:
			return -1;
		}

		if ((usage->hid & HID_USAGE_PAGE) == HID_UP_BUTTON) {
			return -1;
		}
	}

	return 0;
}

static int xiaomi_probe(struct hid_device *hdev, const struct hid_device_id *id)
{
	struct usb_interface *intf;
	struct xiaomi_priv *priv;
	int ret;

	if (!hid_is_usb(hdev)) {
		ret = -EINVAL;
		goto err_1;
	}

	intf = to_usb_interface(hdev->dev.parent);
	if (!intf) {
		ret = -EINVAL;
		goto err_1;
	}

	priv = kzalloc(sizeof(*priv), GFP_KERNEL);
	if (!priv) {
		ret = -ENOMEM;
		goto err_1;
	}

	// Setup workqueue
	priv->connection_wq = create_singlethread_workqueue("hid-xiaomi");
	if (!priv->connection_wq) {
		ret = -ENOMEM;
		goto err_2;
	}
	INIT_DELAYED_WORK(&priv->connection_work, xiaomi_connection_work);

	priv->hdev = hdev;
	priv->enabled = false;

	// MIUI hardcodes this
	priv->is_touchpad = (intf->cur_altsetting->desc.bInterfaceNumber == 1);

	// Setup the mutex
	mutex_init(&priv->enabled_lock);

	spin_lock_init(&priv->query_lock);
	init_completion(&priv->query_done);

	hid_set_drvdata(hdev, priv);

	ret = hid_parse(hdev);
	if (ret) {
		hid_err(hdev, "hid_parse failed\n");
		goto err_3;
	}

	priv->query_capable = !!hdev->report_enum[HID_OUTPUT_REPORT]
					.report_id_hash[XIAOMI_KB_REPORT_SHORT];

	ret = xiaomi_safe_toggle(
		hdev,
		priv->query_capable ||
			(connected && (!priv->is_touchpad || has_touchpad)));
	if (ret) {
		hid_err(hdev, "hid_hw_start failed\n");
		goto err_3;
	}

	// Schedule an update to keep the keyboard in sync
	mod_delayed_work(priv->connection_wq, &priv->connection_work,
			 msecs_to_jiffies(CONNECTION_WAIT_INTERVAL));

	// Add the instance to the list
	mutex_lock(&instances_lock);
	list_add(&priv->list, &instances);
	mutex_unlock(&instances_lock);

	// Let the vendor driver know the connection status can be queried now
	if (priv->query_capable)
		xiaomi_keyboard_request_query();

	return 0;

err_3:
	mutex_destroy(&priv->enabled_lock);
	destroy_workqueue(priv->connection_wq);
err_2:
	kfree(priv);
err_1:
	return ret;
}

static void xiaomi_remove(struct hid_device *hdev)
{
	struct xiaomi_priv *priv = hid_get_drvdata(hdev);

	// Remove the instance from the list
	mutex_lock(&instances_lock);
	list_del(&priv->list);
	mutex_unlock(&instances_lock);

	// Wait for the work to finish
	cancel_delayed_work_sync(&priv->connection_work);

	// Stop the HID device
	xiaomi_safe_toggle(hdev, false);

	// Destroy the mutex
	mutex_destroy(&priv->enabled_lock);

	// Destroy the workqueue
	destroy_workqueue(priv->connection_wq);

	kfree(priv);
}

static const struct hid_device_id xiaomi_devices[] = {
	{
		HID_USB_DEVICE(USB_VENDOR_ID_NANO_IC, 0x3FFC),
	},
	{}
};
MODULE_DEVICE_TABLE(hid, xiaomi_devices);

static struct hid_driver hid_xiaomi = {
	.name = "hid-xiaomi",
	.id_table = xiaomi_devices,
	.probe = xiaomi_probe,
	.remove = xiaomi_remove,
	.input_mapping = xiaomi_input_mapping,
	.raw_event = xiaomi_raw_event,
};
module_hid_driver(hid_xiaomi);

MODULE_AUTHOR("Sebastiano Barezzi <seba@sebaubuntu.dev>");
MODULE_DESCRIPTION("Xiaomi Mi Pad 5 keyboard HID driver");
MODULE_LICENSE("GPL");
