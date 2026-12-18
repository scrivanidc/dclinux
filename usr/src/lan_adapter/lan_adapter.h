/* lan_adapter.h: A SEGA LAN adapter (HIT-0300) device driver for Linux. */

/*  A Linux device driver for HIT-0300 LAN adapter (SEGA Dreamcast).

    Written Oct. 2002 - Feb. 2003 by Christian Berger.

    This software may be used and distributed according to the
    terms of the GNU General Public License (GPL), incorporated
    herein by reference.  Drivers based on or derived from this
    code fall under the GPL and must retain the authorship,
    copyright and license notice.  This file is not a complete
    program and may only be used when the entire operating
    system is licensed under the GPL. See the file "COPYING" in
    the main directory of this archive for more details.

    This driver is for the SEGA LAN adapter, based on the MB86967, a
    multi-purpose ethernet chip.

    Contributors and Contacts:

    	The author may be reached as c.berger@tu-braunschweig.de .

    	Support and updates available at
        http://www-public.tu-bs.de:8080/~y0018536/dc/

     	Thanks for many good documentation and sources from Dan
        Potter (dcload-ip, Kallistios), Christian Groessler
        (if_mbe_g2.c patch for NetBSD) and many other OpenSource
        authors for their sources that gave me a good overview
        for writing a device driver.

    Acknowledgments:

        Dreamcast is a registered trademark of Sega, Inc.

   ChangeLog:

	02-28-2003  Christian Berger <c.berger@tu-braunschweig.de>
    	            First public release.

	2026        Scrivani DC (DODCL+), 0.0.7-dodcl1
	            Built against the Linux 2.4.5 headers of the Dreamcast
	            Linux kernel (struct layouts checked against its binary);
	            drop bad received packets instead of stalling the receiver;
	            zero-pad short frames; set trans_start.

	2026        Scrivani DC (DODCL+), 0.0.8-dodcl1
	            Program the whole MB86967 on every open, as the NetBSD
	            mb86960/if_mbe_g2 drivers do: 8-bit system bus, slow SRAM,
	            loopback off, every DLCR/BMPR written with a known value.
	            Never read-modify-write DLCR7: its read-only chip ID bits
	            (binary 10) are the encoder/decoder mode bits on write, and
	            writing them back selected "encoder/decoder bypass".
	            Transmit is interrupt driven (TX done / 16 collisions), with
	            a watchdog that re-initializes the chip, instead of polling
	            BMPR10 for 100 us and silently dropping every packet.
*/

#include <asm/io.h>				/* Use generic io functions. */
#include <linux/ioport.h>			/* Stuff for requesting and releasing I/O address space. */

#include <linux/delay.h>			/* For waiting. */
#include <linux/errno.h>			/* Some useful errno's. */
#include <linux/init.h>				/* __init definitions. */
#include <linux/module.h>			/* General module handling routines. */
#include <linux/slab.h>				/* kmalloc() and kfree(). */

#include <linux/netdevice.h>			/* A linux nic driver without netdevice? Show me how... :-) */
#include <linux/etherdevice.h>			/* Functions for handling ethernet packets. */
#include <linux/if_ether.h>         		/* IEEE 802.3 definitions. */
#include <linux/skbuff.h>			/* Sending buffer handling. */

#include <linux/string.h>			/* For handling strcpy. */

#define HIT_NO_DEBUG		0		/* No debug - messages. */
#define HIT_INFO     		2	    	/* For info purposes set HIT_DEBUG to > 1. */
#define HIT_FULL_DEBUG		5	   	 /* For testing purposes set HIT_DEBUG to > 4. */

#define DRV_NAME		    "lan_adapter"
#define DRV_VERSION		    "0.0.8-dodcl1"
#define DRV_RELDATE		    "02/28/2003"

/* This driver actually supports only the HIT-0300 lan adapter.
 * So we just hardcode the base I/O port.
 * This is the base I/O - port found in if_mbe_g2.c (netbsd),
 * modified to fit into the abstraction layer of the dreamcast port
 * "dreamcast_isa_port2addr(unsigned long offset)" in arch/sh/kernel/io_dc.c. */
#define HIT_BASE		0x00600400

/* Basic routines for handling the I/O - registers. The register decoding
 * according to Christian Groessler's source follows:
 *
 * regnum      -      address
 *   0                   0
 *   1                   4
 *   2                   8
 *
 * So, we've got this special macro. */
#define HIT_REG(reg)    (HIT_BASE + (reg)*4)

/* I'm assuming the following interrupt scheme:
 * HW_EVENT_IRQ_BASE equals OFF_CHIP_IRQ_BASE equals IRQ 48.
 * According to Christian Groesslers patch the lan_adapter reacts to IRQ 34, so
 * I guess the correct IRQ is 48 + 34 = 82. */
#define HIT_IRQ			82

/* Register names and bits follow the MB86960 family documentation as used
 * by the NetBSD (sys/dev/ic/mb86960reg.h) and FreeBSD (if_fe) drivers. */

/* Data Link Control Registers, always accessible. */
#define HIT_DLCR0      		0           /* Transmit status. */
#define HIT_DLCR1       	1           /* Receive status. */
#define HIT_DLCR2       	2           /* Transmit interrupt enable. */
#define HIT_DLCR3       	3           /* Receive interrupt enable. */
#define HIT_DLCR4       	4           /* Transmit mode. */
#define HIT_DLCR5       	5           /* Receive mode. */
#define HIT_DLCR6       	6           /* Control 1 (DLC enable, buffer and bus config). */
#define HIT_DLCR7		7           /* Control 2 (bank select, power, chip ID). */

/* Upper registers 8..15 depend on the bank selected in DLCR7. */
#define HIT_DLCR8		8           /* Bank 0: node ID (MAC) bytes 0..5 at 8..13. */
#define HIT_MAR8		8           /* Bank 1: multicast address filter, 8 bytes. */
#define HIT_BMPR8		8           /* Bank 2: buffer memory port. */
#define HIT_BMPR10		10          /* Bank 2: transmit start / packet count. */
#define HIT_BMPR11		11          /* Bank 2: 16 collisions control. */
#define HIT_BMPR12		12          /* Bank 2: DMA enable. */
#define HIT_BMPR13		13          /* Bank 2: DMA burst / transceiver mode. */
#define HIT_BMPR14		14          /* Bank 2: receive control / transceiver interrupt. */
#define HIT_BMPR15		15          /* Bank 2: transceiver status / control. */

#define HIT_BANK_DLCR		0
#define HIT_BANK_MAR		1
#define HIT_BANK_BMPR		2

/* Buffer Memory Port Registers, accessible in JLI (jumperless ISA mode) mode. */
#define HIT_BMPR16		16          /* EEPROM control. */
#define HIT_BMPR17		17          /* EEPROM data. */

/* DLCR0 (transmit status) and DLCR2 (transmit interrupt enable). */
#define HIT_D0_COLL16		0x02        /* 16 collisions, packet not sent. */
#define HIT_D0_COLLID		0x04        /* Collision on last transmission. */
#define HIT_D0_NET_BSY		0x40        /* Carrier detected. */
#define HIT_D0_TXDONE		0x80        /* Transmission complete. */
#define HIT_TMASK		(HIT_D0_COLL16 | HIT_D0_TXDONE)

/* DLCR1 (receive status) and DLCR3 (receive interrupt enable). */
#define HIT_D1_OVRFLO		0x01        /* Receive buffer overflow. */
#define HIT_D1_CRCERR		0x02        /* CRC error. */
#define HIT_D1_ALGERR		0x04        /* Alignment error. */
#define HIT_D1_SRTPKT		0x08        /* Short (runt) packet. */
#define HIT_D1_PKTRDY		0x80        /* Packet(s) ready in the receive buffer. */
#define HIT_D1_ERRORS		(HIT_D1_OVRFLO | HIT_D1_CRCERR | HIT_D1_ALGERR | HIT_D1_SRTPKT)
#define HIT_RMASK		(HIT_D1_ERRORS | HIT_D1_PKTRDY)

/* DLCR4 (transmit mode). */
#define HIT_D4_LBC_DISABLE	0x02        /* Loopback off: normal operation. */
#define HIT_D4_CNTRL		0x04
#define HIT_D4_COL		0xf0        /* Collision counter. */
#define HIT_D4_COL_SHIFT	4

/* DLCR5 (receive mode). */
#define HIT_D5_AFM0		0x01        /* Receive packets for other stations. */
#define HIT_D5_AFM1		0x02        /* Receive packets for this station, broadcast, multicast (MAR). */
#define HIT_D5_BUF_EMP		0x40        /* Receive buffer is empty (read only). */

/* DLCR6 (control 1). */
#define HIT_D6_BUFSIZ_32KB	0x02        /* 32 KB of buffer SRAM. */
#define HIT_D6_TXBSIZ_2x4KB	0x08        /* Two 4 KB transmit buffers. */
#define HIT_D6_BBW_BYTE		0x10        /* SRAM has an 8-bit data line. */
#define HIT_D6_SBW_BYTE		0x20        /* 8-bit system bus (the G2 bus here). */
#define HIT_D6_SRAM_150ns	0x00        /* Slow SRAM. */
#define HIT_D6_DLC_ENABLE	0x00        /* Transmitter and receiver running. */
#define HIT_D6_DLC_DISABLE	0x80        /* Transmitter and receiver stopped. */

/* DLCR7 (control 2). Bits 7-6 read the chip ID but select the encoder/decoder
 * mode on write: always write DLCR7 from constants, never from a read value. */
#define HIT_D7_POWER_DOWN	0x00
#define HIT_D7_POWER_UP		0x20
#define HIT_D7_IDENT_86967	0x02        /* (DLCR7 >> 6) of the HIT-0300 chip. */

/* BMPR10 (transmit start). */
#define HIT_B10_START		0x80        /* Start transmitting; low bits = packet count. */

/* BMPR11 (16 collisions control). */
#define HIT_B11_CTRL_SKIP	0x01        /* Drop a packet after 16 collisions. */
#define HIT_B11_MODE1		0x02        /* Restart the transmitter after 16 collisions. */

/* BMPR14 (receive control). */
#define HIT_B14_FILTER		0x01        /* Filter out our own packets. */
#define HIT_B14_SKIP		0x04        /* Skip the current received packet. */

/* Receive packet header status byte. */
#define HIT_RXSTAT_GOODPKT	0x20

/* Register values for this board (NetBSD: mb86960_attach() + if_mbe_g2.c,
 * "The LAN-Adapter uses 8 bit bus mode and slow SRAM"). */
#define HIT_PROTO_DLCR4		(HIT_D4_LBC_DISABLE | HIT_D4_CNTRL)
#define HIT_PROTO_DLCR6		(HIT_D6_BUFSIZ_32KB | HIT_D6_TXBSIZ_2x4KB | HIT_D6_BBW_BYTE | \
				 HIT_D6_SBW_BYTE | HIT_D6_SRAM_150ns)
#define HIT_PROTO_DLCR7		0x00        /* Intel byte order, normal encoder/decoder. */
#define HIT_PROTO_BMPR13	0x00        /* Unshielded twisted pair, automatic port. */

#define HIT_B16_SELECT	0x20		    /* (= 32) EEPROM chip select. */
#define HIT_B16_CLOCK	0x40		    /* (= 64) EEPROM shift clock. */
#define HIT_B17_DATA	0x80                /* (=128) EEPROM data bit. */

#define HIT_IO_EXTENT	32                  /* Upper bound for request_region(... , ...). */

/* Hardcoded G2 bus reset, as defined in dcload-ip-la.diff.
 * Unfortunately, the generic System ASIC code for Linux only supports
 * the broadband adapter (SEGA BBA). So, I've added this piece of code
 * for resetting the G2 bus. */
#define G2_8BP_RESET    0x0480              /* I/O - address for bus reset. */
#define HIT_REGC(reg)   (volatile uint8_t *)(reg)
static volatile uint8_t *hit_g2reset = HIT_REGC(0xa0600000);

#define HIT_DETECTED	    1               /* HIT was detected. */
#define HIT_NOT_DETECTED	2           /* HIT wasn't detected. */

typedef unsigned char		uint8;

/* Prototypes of functions and extern declarations. */
extern int init_module_HIT(void) __init;
extern void cleanup_module_HIT(void) __exit;

static int init_HIT(struct net_device *dev);
static int detect_HIT(void);
static void exit_HIT(struct net_device *dev);

/* Handlers for net_device structure. */
static int net_open(struct net_device *dev);
static int net_send_packet(struct sk_buff *skb, struct net_device *dev);
static void net_interrupt(int irq, void *dev_id, struct pt_regs *regs);
static void net_rx(struct net_device *dev);
static void net_timeout(struct net_device *dev);
static int net_close(struct net_device *dev);
static struct net_device_stats *net_get_stats(struct net_device *dev);
static void set_multicast_list(struct net_device *dev);

/* Useful internal functions. */
static void strobe_eeprom(void);
static void read_eeprom(uint8 *data);
static void switch_bank(int bank);
static void drop_packet(int len);
static void hw_start(struct net_device *dev);
static void set_rx_mode(struct net_device *dev);
