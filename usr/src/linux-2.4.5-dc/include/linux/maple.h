/*
 * linux/maple.h - SEGA Dreamcast Maple Bus interface of the DODCL+ kernel
 *
 * The DODCL+ kernel (boot/vmlinux: Linux 2.4.5 from the LinuxSH CVS tree,
 * built May 31 2001) came without its maple.h. This header was rebuilt from
 * the code of that kernel image for DODCL+ by Scrivani DC, 2026. Every
 * offset below was checked against the kernel's own maple code
 * (maple_add_packet, maple_getcond_callback, the attach/detach code and
 * maple_init). It describes THIS kernel only: later 2.4 and 2.6 kernels use
 * different structures with the same names.
 *
 * What the kernel's maple core does (useful when writing a driver):
 *
 *  - It creates one struct maple_device per port, for unit 0 only (the
 *    device plugged into the port). Sub-units, such as a VMU in a controller
 *    slot (units 1 and 2), are never created nor probed. A driver that wants
 *    to reach a sub-unit must send its own packets; see dodcl/maple_unit.h.
 *  - A 100 Hz kernel timer collects the answers of the packets sent in the
 *    previous run, then queues GETCOND (devices with an interval) or, once a
 *    second, DEVINFO (devices without one) on each device's own mq, and
 *    sends up to nine queued packets in one DMA transfer.
 *  - For each answer, by its first byte (the response code):
 *      MAPLE_RESPONSE_DATATRF : calls mq->dev->callback(mq), if not NULL.
 *      MAPLE_RESPONSE_DEVINFO,
 *      MAPLE_RESPONSE_NONE    : clears the device's callback and interval
 *                               and stores the code in mq->dev->event; the
 *                               kmapled thread then attaches or detaches a
 *                               driver.
 *      anything else (OK, errors): ignored.
 *  - Drivers are matched by (driver->function & device function) != 0, at
 *    connect time only. maple_register_driver() does not look at devices
 *    that are already connected: those got the built-in "Dummy" driver.
 */

#ifndef __LINUX_MAPLE_H
#define __LINUX_MAPLE_H

#include <linux/list.h>

#define MAPLE_PORTS		4
#define MAPLE_UNITS		6	/* unit 0: device, 1..5: sub-units */

/* Commands */
#define MAPLE_COMMAND_DEVINFO	1
#define MAPLE_COMMAND_ALLINFO	2
#define MAPLE_COMMAND_RESET	3
#define MAPLE_COMMAND_KILL	4
#define MAPLE_COMMAND_GETCOND	9
#define MAPLE_COMMAND_GETMINFO	10
#define MAPLE_COMMAND_BREAD	11
#define MAPLE_COMMAND_BWRITE	12
#define MAPLE_COMMAND_BSYNC	13
#define MAPLE_COMMAND_SETCOND	14

/* Response codes: first byte of the receive buffer, signed */
#define MAPLE_RESPONSE_NONE	(-1)	/* nothing answered */
#define MAPLE_RESPONSE_NOFUNC	(-2)	/* function not supported */
#define MAPLE_RESPONSE_NOCMD	(-3)	/* command not supported */
#define MAPLE_RESPONSE_AGAIN	(-4)	/* send again */
#define MAPLE_RESPONSE_FILEERR	(-5)	/* file (media) error */
#define MAPLE_RESPONSE_DEVINFO	5
#define MAPLE_RESPONSE_ALLINFO	6
#define MAPLE_RESPONSE_OK	7
#define MAPLE_RESPONSE_DATATRF	8

/* Function codes (CPU byte order; they travel big endian) */
#define MAPLE_FUNC_CONTROLLER	0x001
#define MAPLE_FUNC_MEMCARD	0x002
#define MAPLE_FUNC_LCD		0x004
#define MAPLE_FUNC_CLOCK	0x008
#define MAPLE_FUNC_MICROPHONE	0x010
#define MAPLE_FUNC_ARGUN	0x020
#define MAPLE_FUNC_KEYBOARD	0x040
#define MAPLE_FUNC_LIGHTGUN	0x080
#define MAPLE_FUNC_PURUPURU	0x100
#define MAPLE_FUNC_MOUSE	0x200

/* DEVINFO answer, 112 bytes, right after the 4-byte frame header */
struct maple_devinfo {
	unsigned long function;			/* big endian */
	unsigned long function_data[3];		/* big endian */
	unsigned char area_code;
	unsigned char connector_direction;
	char product_name[30];
	char product_licence[60];
	unsigned short standby_power;
	unsigned short max_power;
};

struct maple_device;

/*
 * One packet. recvbuf must be a 32-byte aligned P2 (uncached) address with
 * room for 1024 bytes: the answer, frame header included, lands there.
 * length counts the 32-bit words taken from sendbuf (0 to 255).
 */
struct mapleq {
	struct list_head list;			/*  0 */
	struct maple_device *dev;		/*  8: port and unit come from here */
	void *sendbuf;				/* 12 */
	void *recvbuf;				/* 16 */
	unsigned char command;			/* 20 */
	unsigned char length;			/* 21 */
};

struct maple_driver {
	struct list_head list;			/*  0 */
	unsigned long function;			/*  8 */
	const char *name;			/* 12 */
	int (*connect)(struct maple_device *dev);	/* 16: 0 = accepted */
	void (*disconnect)(struct maple_device *dev);	/* 20 */
};

struct maple_device {
	struct list_head list;			/*   0 */
	struct maple_driver *driver;		/*   8 */
	struct mapleq *mq;			/*  12: used by the core */
	void *private_data;			/*  16 (only offset not checked) */
	void (*callback)(struct mapleq *mq);	/*  20 */
	unsigned long when;			/*  24: jiffies */
	unsigned long interval;			/*  28: jiffies, 0 = none */
	unsigned long function;			/*  32: big endian, for GETCOND */
	int event;				/*  36 */
	struct maple_devinfo devinfo;		/*  40 */
	unsigned char port;			/* 152 */
	unsigned char unit;			/* 153 */
	char product_name[32];			/* 154 */
	char product_licence[64];		/* 186 */
};						/* 252 bytes */

void maple_register_driver(struct maple_driver *driver);
void maple_unregister_driver(struct maple_driver *driver);
void maple_getcond_callback(struct maple_device *dev,
			    void (*callback)(struct mapleq *mq),
			    unsigned long interval, unsigned long function);
/* Queue a packet; always returns 0. */
int maple_add_packet(struct mapleq *mq);
/* Unqueue a packet: -1 while it is on the bus (sent, answer not handled
   yet), otherwise 0 (removed from the queue, or not queued at all). */
int maple_del_packet(struct mapleq *mq);

#endif /* __LINUX_MAPLE_H */
