/*
 * dodcl/maple_unit.h - send packets to any maple unit (port + unit)
 *
 * DODCL+ (Scrivani DC, 2026). GPL v2 or later.
 *
 * The maple core of the DODCL+ kernel only knows unit 0 of each port (see
 * linux/maple.h), so a VMU in a controller slot never reaches
 * maple_register_driver(). These helpers talk to a unit directly: each
 * struct maple_unit has a private struct maple_device (only port and unit
 * are read by the core) and its own packet, queued with maple_add_packet().
 *
 * The answer is picked up by polling, without a callback: the first word of
 * the receive buffer holds a marker until the DMA overwrites it, and
 * maple_del_packet() returns 0 once the core has finished with the packet.
 *
 * All functions are static: include this file once per module. One packet
 * per unit at a time; callers serialise with mu_lock()/mu_unlock(). They
 * may sleep, so call them from process context only.
 */

#ifndef __DODCL_MAPLE_UNIT_H
#define __DODCL_MAPLE_UNIT_H

#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/maple.h>
#include <asm/byteorder.h>
#include <asm/system.h>

#ifndef MU_SEND_WORDS
#define MU_SEND_WORDS	(2 + 48)	/* function, location, 192-byte LCD image */
#endif
#define MU_RECV_SIZE	1024		/* largest possible answer */
#define MU_MARKER	0x5a5a5a5aUL	/* no answer has this first word */
#define MU_TICKS	(HZ + HZ / 2)	/* give up after 1.5 seconds */
#define MU_TIMEOUT	(-100)		/* mu_xfer(): no answer in time */

struct maple_unit {
	struct maple_device dev;	/* private, never on the core's list */
	struct mapleq mq;
	unsigned long sendbuf[MU_SEND_WORDS];
	void *recvmem;			/* kmalloc'd, holds recvbuf */
	int busy;			/* mq still belongs to the maple core */
	unsigned long function;		/* CPU order, from the last DEVINFO */
	unsigned long function_data[3];	/* CPU order */
	char product_name[31];
};

static const char mu_port_name[MAPLE_PORTS] = { 'A', 'B', 'C', 'D' };

/* ------------------------------------------------------------------ */
/* Serialisation: a plain flag is enough on this uniprocessor kernel,  */
/* which never preempts kernel code.                                   */

static int mu_locked;

static void mu_lock(void)
{
	while (mu_locked) {
		set_current_state(TASK_UNINTERRUPTIBLE);
		schedule_timeout(1);
	}
	mu_locked = 1;
}

static void mu_unlock(void)
{
	mu_locked = 0;
}

/* ------------------------------------------------------------------ */

static inline unsigned long mu_first_word(struct maple_unit *u)
{
	return *(volatile unsigned long *)u->mq.recvbuf;
}

static struct maple_unit *mu_alloc(int port, int unit)
{
	struct maple_unit *u;
	unsigned long a, end;

	u = kmalloc(sizeof(*u), GFP_KERNEL);
	if (!u)
		return NULL;
	memset(u, 0, sizeof(*u));
	u->recvmem = kmalloc(MU_RECV_SIZE + 32, GFP_KERNEL);
	if (!u->recvmem) {
		kfree(u);
		return NULL;
	}

	/*
	 * The DMA writes the answer behind the cache. Write back and drop
	 * every cache line of the buffer, then only use it through P2
	 * (uncached), as the core does with its own receive buffers.
	 */
	a = ((unsigned long)u->recvmem + 31) & ~31UL;
	for (end = a + MU_RECV_SIZE; a < end; a += 32)
		__asm__ __volatile__("ocbp @%0" : : "r" (a) : "memory");
	a = ((unsigned long)u->recvmem + 31) & ~31UL;

	u->dev.port = port;
	u->dev.unit = unit;
	u->mq.dev = &u->dev;
	u->mq.sendbuf = u->sendbuf;
	u->mq.recvbuf = (void *)((a & 0x1fffffff) | 0xa0000000);
	return u;
}

/*
 * Wait until the core is done with the queued packet.
 * Returns 0 when it was answered, 1 when it was taken back unanswered,
 * -1 when it is still on the bus (u->busy stays set).
 */
static int mu_wait(struct maple_unit *u)
{
	unsigned long flags;
	int t;

	for (t = 0; t < MU_TICKS; t++) {
		if (mu_first_word(u) != MU_MARKER &&
		    maple_del_packet(&u->mq) == 0) {
			u->busy = 0;
			return 0;
		}
		set_current_state(TASK_UNINTERRUPTIBLE);
		schedule_timeout(1);
	}

	/* Still waiting in the queue? Then take it back. */
	save_flags(flags);
	cli();
	if (mu_first_word(u) == MU_MARKER && maple_del_packet(&u->mq) == 0)
		u->busy = 0;
	restore_flags(flags);
	return u->busy ? -1 : 1;
}

/*
 * Send u->sendbuf (length words) with command, wait for the answer.
 * Returns the response code (MAPLE_RESPONSE_*) or MU_TIMEOUT.
 * The answer, frame header included, is at u->mq.recvbuf.
 */
static int mu_xfer(struct maple_unit *u, int command, int length)
{
	if (u->busy && mu_wait(u) < 0)
		return MU_TIMEOUT;	/* the last packet is still on the bus */

	*(volatile unsigned long *)u->mq.recvbuf = MU_MARKER;
	u->mq.command = command;
	u->mq.length = length;
	u->busy = 1;
	maple_add_packet(&u->mq);

	if (mu_wait(u) != 0)
		return MU_TIMEOUT;
	return *(volatile signed char *)u->mq.recvbuf;
}

/* Free a unit; if the core still holds its packet, leak it instead. */
static void mu_free(struct maple_unit *u)
{
	if (!u)
		return;
	if (u->busy && mu_wait(u) < 0) {
		printk(KERN_WARNING "maple(%c,%d): packet stuck, leaking %d bytes\n",
		       mu_port_name[u->dev.port & 3], u->dev.unit,
		       (int)(sizeof(*u) + MU_RECV_SIZE + 32));
		return;
	}
	kfree(u->recvmem);
	kfree(u);
}

/*
 * Ask the unit what it is (DEVINFO). Returns the response code:
 * MAPLE_RESPONSE_DEVINFO when something answered (u->function and the
 * rest are then filled in), MAPLE_RESPONSE_NONE when nothing is there.
 */
static int mu_probe(struct maple_unit *u)
{
	struct maple_devinfo *di;
	int code, i;

	u->function = 0;
	code = mu_xfer(u, MAPLE_COMMAND_DEVINFO, 0);
	if (code != MAPLE_RESPONSE_DEVINFO)
		return code;

	di = (struct maple_devinfo *)((char *)u->mq.recvbuf + 4);
	u->function = be32_to_cpu(di->function);
	for (i = 0; i < 3; i++)
		u->function_data[i] = be32_to_cpu(di->function_data[i]);
	memcpy(u->product_name, di->product_name, 30);
	u->product_name[30] = '\0';
	for (i = 29; i >= 0 && u->product_name[i] == ' '; i--)
		u->product_name[i] = '\0';
	return code;
}

/*
 * function_data of one function: the array lists the functions of the
 * device from the highest bit down. 0 when the function is not there.
 */
static inline unsigned long mu_function_data(struct maple_unit *u,
					     unsigned long function)
{
	unsigned long above;
	int n = 0;

	if (!(u->function & function))
		return 0;
	for (above = u->function & ~(function | (function - 1)); above;
	     above &= above - 1)
		n++;
	return n < 3 ? u->function_data[n] : 0;
}

#endif /* __DODCL_MAPLE_UNIT_H */
