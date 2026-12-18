/*
 * aica_dsp.c - OSS /dev/dsp sound output for the Dreamcast AICA
 *              (Linux 2.4.5 module, DODCL+)
 *
 * Copyright (C) 2026 Scrivani DC
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * How it works
 * ------------
 * The AICA (Yamaha sound chip of the Dreamcast) has 64 wavetable channels
 * that play samples straight from its 2 MB sound RAM; its ARM7 CPU is not
 * needed for that, so this driver keeps the ARM7 in reset and loads no
 * firmware. Two channels (left and right, or one centred channel for mono)
 * play a 16-bit ring buffer in sound RAM in an endless loop. write() converts
 * the data to 16-bit samples and copies them into the ring over the G2 bus;
 * a kernel timer (every tick) reads the play position of channel 0, keeps
 * silence after the written data, starts playback and stops it when the data
 * has been played.
 *
 * G2 bus: every write waits for the G2/AICA write FIFO first (at most 8
 * words per wait), with interrupts off, as every Dreamcast program that
 * plays sound next to a modem, BBA or LAN adapter does.
 *
 * Register information from KallistiOS (spu.c, arm/aica.c; BSD licence,
 * Megan Potter and others), the Linux 2.6 snd-aica driver (Adrian
 * McMenamin) and MAME's AICA notes. Supported: AFMT_U8, AFMT_S8 and
 * AFMT_S16_LE, mono and stereo, 8000-48000 Hz.
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/timer.h>
#include <linux/poll.h>
#include <linux/soundcard.h>
#include <linux/devfs_fs_kernel.h>
#include <asm/uaccess.h>

#define DRV_NAME	"aica_dsp"
#define DRV_VERSION	"0.2-dodcl5"

#define OSS_MAJOR	14		/* SOUND_MAJOR */
#define MIXER_MINOR	0		/* /dev/mixer */
#define DSP_MINOR	3		/* /dev/dsp */

/* ---- Hardware ---------------------------------------------------------- */

#define AICA_REG	0xa0700000UL	/* channel and common registers (P2) */
#define AICA_RAM	0xa0800000UL	/* sound RAM, 2 MB (P2) */
#define G2_FIFO		0xa05f688cUL	/* G2 bus FIFO status */
#define G2_FIFO_BUSY	0x11		/* AICA and G2 write FIFOs not empty */

#define CHN(ch, r)	(AICA_REG + 0x80 * (ch) + (r))
#define AICA_MASTER	(AICA_REG + 0x2800)	/* bits 3-0 master volume, bit 15 mono */
#define AICA_MON_SEL	(AICA_REG + 0x280c)	/* bits 13-8: channel to monitor */
#define AICA_MON_CA	(AICA_REG + 0x2814)	/* current sample of that channel */
#define AICA_ARM_RST	(AICA_REG + 0x2c00)	/* bit 0: ARM7 held in reset */

/* Channel register 0x00 */
#define KYONEX		0x8000		/* execute key on/off of all channels */
#define KYONB		0x4000		/* key on (with KYONEX) */
#define LPCTL		0x0200		/* loop */
#define PCMS_16		0x0000		/* 16-bit signed samples */

/* Pan (channel register 0x24, bits 4-0) */
#define PAN_LEFT	0x1f
#define PAN_RIGHT	0x0f
#define PAN_CENTRE	0x00

/* ---- Ring buffers in sound RAM ----------------------------------------- */

#define RING		16384		/* samples per channel (power of 2, < 65536) */
#define RING_MASK	(RING - 1)
#define RING_L		0x10000		/* sound RAM offsets */
#define RING_R		(RING_L + RING * 2 + 0x1000)
#define GUARD		32		/* samples mirrored after the ring end */
#define TAIL		2048		/* silence kept after the data (> a few ticks) */
#define START		(RING / 4)	/* data needed before playback starts */
#define QMIN		1024		/* smallest queue a program can ask for */
#define IDLE_START	(HZ / 10)	/* ticks without writes before a short
					 * sound starts anyway: not too soon, a
					 * game busy elsewhere writes late */
#define STAGE		512		/* frames converted per step */

/* ---- State ------------------------------------------------------------- */

static int aica_volume = 255;		/* 0..255, linear */
static int aica_debug;
static int aica_latency = 200;		/* ms, least queue for SDL programs */

static spinlock_t dsp_lock = SPIN_LOCK_UNLOCKED;
static DECLARE_WAIT_QUEUE_HEAD(dsp_wq);
static struct timer_list dsp_timer;
static devfs_handle_t dsp_devfs, mixer_devfs;
static int dsp_busy;

/* Mixer (OSS: left | right << 8, 0..100 each; protected by dsp_lock) */
static int mix_vol = 100 | (100 << 8);	/* SOUND_MIXER_VOLUME */
static int mix_pcm = 100 | (100 << 8);	/* SOUND_MIXER_PCM */
static int mix_modify;

/* Format (protected by being the only opener) */
static int dsp_fmt, dsp_channels, dsp_rate, dsp_fragshift;
static int dsp_frags;			/* SETFRAGMENT count, 0: no limit */

/* Playback state (protected by dsp_lock) */
static int running;			/* channels keyed on */
static int timer_on;
static u32 written;			/* samples per channel put in the ring */
static u32 played;			/* samples per channel played */
static u32 zend;			/* ring is silent from max(written,zend) to here */
static u32 last_ca;
static unsigned long last_write;
static int debug_ticks;
static int stall_ticks;			/* ticks without the play position moving */
static unsigned int g2_reported;

/* Conversion (process context only) */
static u16 stage_l[STAGE], stage_r[STAGE];
static int nstage;			/* frames in stage_l/stage_r (0 or 1 between writes) */
static unsigned char kbuf[STAGE * 4 + 4];
static unsigned char carry[4];		/* bytes of an incomplete frame */
static int ncarry;

/* 16 * log2(255 / i): linear volume to AICA attenuation (from KallistiOS) */
static const unsigned char vol_log[256] = {
	255, 127, 111, 102, 95, 90, 86, 82, 79, 77, 74, 72, 70, 68, 66, 65,
	63, 62, 61, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 50, 49, 48,
	47, 47, 46, 45, 45, 44, 43, 43, 42, 42, 41, 41, 40, 40, 39, 39,
	38, 38, 37, 37, 36, 36, 35, 35, 34, 34, 34, 33, 33, 33, 32, 32,
	31, 31, 31, 30, 30, 30, 29, 29, 29, 28, 28, 28, 27, 27, 27, 27,
	26, 26, 26, 25, 25, 25, 25, 24, 24, 24, 24, 23, 23, 23, 23, 22,
	22, 22, 22, 21, 21, 21, 21, 20, 20, 20, 20, 20, 19, 19, 19, 19,
	18, 18, 18, 18, 18, 17, 17, 17, 17, 17, 17, 16, 16, 16, 16, 16,
	15, 15, 15, 15, 15, 15, 14, 14, 14, 14, 14, 14, 13, 13, 13, 13,
	13, 13, 12, 12, 12, 12, 12, 12, 11, 11, 11, 11, 11, 11, 11, 10,
	10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 9, 9, 8, 8, 8,
	8, 8, 8, 8, 8, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6,
	6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ---- G2 access (call with interrupts off) ------------------------------ */

static unsigned int g2_timeouts;		/* FIFO waits that gave up */

static inline void g2_fifo_wait(void)
{
	int n = 0x10000;

	while ((*(volatile u32 *)G2_FIFO & G2_FIFO_BUSY) && --n)
		;
	if (!n)
		g2_timeouts++;
}

static inline void aica_w(unsigned long addr, u32 val)
{
	g2_fifo_wait();
	*(volatile u32 *)addr = val;
}

static inline u32 aica_r(unsigned long addr)
{
	g2_fifo_wait();
	return *(volatile u32 *)addr;
}

/* Copy n samples (n and pos even) into a ring at sample position pos,
 * wrapping at the end; src == NULL writes silence. The first GUARD samples
 * are also copied after the end of the ring: when the pitch is not exactly
 * 1 (any rate but 44100 Hz) the AICA interpolates with the next sample, and
 * at the loop end it reads it from past the ring, not from the loop start. */
static void ring_put(unsigned long ring, unsigned int pos, const u16 *src, unsigned int n)
{
	volatile u32 *dst;
	unsigned int i, k;
	u32 v;

	while (n) {
		k = RING - pos;
		if (k > n)
			k = n;
		dst = (volatile u32 *)(AICA_RAM + ring + pos * 2);
		for (i = 0; i < k; i += 2) {
			if (!(i & 15))
				g2_fifo_wait();		/* 8 words per FIFO wait */
			v = src ? ((u32)src[i] | ((u32)src[i + 1] << 16)) : 0;
			*dst++ = v;
			if (pos + i < GUARD) {
				g2_fifo_wait();
				*(volatile u32 *)(AICA_RAM + ring + (RING + pos + i) * 2) = v;
			}
		}
		if (src)
			src += k;
		pos = (pos + k) & RING_MASK;
		n -= k;
	}
}

/* ---- Helpers ----------------------------------------------------------- */

/* 32-bit division without libgcc (the kernel exports no division helpers). */
static u32 udiv(u32 n, u32 d)
{
	u32 q = 0, bit = 1;

	if (!d)
		return 0;
	while (d < n && !(d & 0x80000000)) {
		d <<= 1;
		bit <<= 1;
	}
	while (bit) {
		if (n >= d) {
			n -= d;
			q |= bit;
		}
		d >>= 1;
		bit >>= 1;
	}
	return q;
}

/* AICA pitch: rate = 44100 * 2^oct * (1 + fns / 1024) (KallistiOS aica_freq). */
static u32 aica_pitch(u32 rate)
{
	u32 base = 5644800;		/* 44100 << 7 */
	int oct = 7;

	while (rate < base && oct > -8) {
		base >>= 1;
		oct--;
	}
	return ((oct & 0xf) << 11) | (udiv(rate << 10, base) & 1023);
}

/* Bytes per frame: 1, 2 or 4, as a shift (no division in the kernel). */
static inline int frame_shift(void)
{
	return (dsp_fmt == AFMT_S16_LE ? 1 : 0) + (dsp_channels == 2 ? 1 : 0);
}

static inline int frame_bytes(void)
{
	return 1 << frame_shift();
}

/* Most frames that may wait to be played. A program that set fragments
 * (SDL asks for two) gets that much, but never less than aica_latency ms:
 * two SDL fragments are only ~50 ms, and on this CPU the game thread can
 * keep the sound thread waiting longer than that (underruns, crackles).
 * Otherwise the whole ring. */
static int queue_max(void)
{
	int m, lat;

	if (!dsp_frags)
		return RING - TAIL;
	m = (dsp_frags << dsp_fragshift) >> frame_shift();
	lat = udiv(dsp_rate * aica_latency, 1000);	/* frames */
	if (m < lat)
		m = lat;
	if (m < QMIN)
		m = QMIN;
	if (m > RING - TAIL)
		m = RING - TAIL;
	return m;
}

/* Data needed before playback starts: half the queue at most, or a program
 * waiting for room for one more fragment would wait for nothing. */
static inline int start_level(void)
{
	int m = queue_max() >> 1;

	return m < START ? m : START;
}

/* Free room in the ring, in frames (lock held). */
static inline int ring_space(void)
{
	return queue_max() - (int)(written - played);
}

/* ---- Playback control (lock held, interrupts off) ---------------------- */

static void chn_stop(int ch)
{
	aica_w(CHN(ch, 0x00), (aica_r(CHN(ch, 0x00)) & ~KYONB) | KYONEX);
}

/* Silence from the end of the data to TAIL samples after it. */
static void keep_silence(void)
{
	u32 from = written, to = written + TAIL;
	unsigned int n;

	if ((s32)(zend - from) > 0)
		from = zend;
	if ((s32)(to - from) <= 0)
		return;
	n = (to - from + 1) & ~1;
	from &= ~1;
	ring_put(RING_L, from & RING_MASK, NULL, n);
	if (dsp_channels == 2)
		ring_put(RING_R, from & RING_MASK, NULL, n);
	zend = from + n;
}

/* AICA attenuation for one side (0 left, 1 right, 2 both: mono), from the
 * mixer (VOLUME x PCM) and the aica_volume parameter. */
static int side_tl(int side)
{
	int m, p, v;

	if (side == 2) {
		m = ((mix_vol & 0xff) + ((mix_vol >> 8) & 0xff)) >> 1;
		p = ((mix_pcm & 0xff) + ((mix_pcm >> 8) & 0xff)) >> 1;
	}
	else {
		m = (mix_vol >> (8 * side)) & 0xff;
		p = (mix_pcm >> (8 * side)) & 0xff;
	}
	v = (m * p * 6685) >> 18;			/* 0..100 x 0..100 -> 0..255 */
	v = (v * (aica_volume + 1)) >> 8;
	if (v > 255)
		v = 255;
	return vol_log[v];
}

/* Attenuation of channel ch in the current mode. */
static int chn_tl(int ch)
{
	return side_tl(dsp_channels == 2 ? ch : 2);
}

/* New mixer values: change the playing channels at once (lock held). */
static void apply_volume(void)
{
	if (!running)
		return;
	aica_w(CHN(0, 0x28), (chn_tl(0) << 8) | 0x24);
	if (dsp_channels == 2)
		aica_w(CHN(1, 0x28), (chn_tl(1) << 8) | 0x24);
}

static void chn_setup(int ch, unsigned long ring, int pan)
{
	int tl = chn_tl(ch);

	aica_w(CHN(ch, 0x08), 0);			/* loop start */
	aica_w(CHN(ch, 0x0c), RING);			/* loop end */
	aica_w(CHN(ch, 0x10), 0x1f);			/* attack rate max, no envelope */
	aica_w(CHN(ch, 0x14), 0x1f);			/* release rate max */
	aica_w(CHN(ch, 0x18), aica_pitch(dsp_rate));
	aica_w(CHN(ch, 0x1c), 0);			/* no LFO */
	aica_w(CHN(ch, 0x20), 0);			/* no DSP send */
	aica_w(CHN(ch, 0x24), (0xf << 8) | pan);	/* direct send level max, pan */
	aica_w(CHN(ch, 0x28), (tl << 8) | 0x24);	/* attenuation, low pass filter off */
	aica_w(CHN(ch, 0x04), ring & 0xffff);		/* start address */
	aica_w(CHN(ch, 0x00), LPCTL | PCMS_16 | ((ring >> 16) & 0x7f));
}

static void play_start(void)
{
	keep_silence();
	/* Both channels set up, then keyed on by one KYONEX write (KYONEX keys
	 * on every channel whose KYONB is set): no L/R skew. The channels are
	 * already off (play_reset); no key off here: a key off and a key on a
	 * few microseconds apart can fall in the same AICA sample, and then
	 * the key on is lost (channel left in release, position stuck). */
	if (dsp_channels == 2) {
		chn_setup(0, RING_L, PAN_LEFT);
		chn_setup(1, RING_R, PAN_RIGHT);
		aica_w(CHN(1, 0x00), aica_r(CHN(1, 0x00)) | KYONB);
	} else
		chn_setup(0, RING_L, PAN_CENTRE);
	aica_w(CHN(0, 0x00), aica_r(CHN(0, 0x00)) | KYONB);
	aica_w(AICA_MON_SEL, 0 << 8);			/* monitor channel 0 */
	aica_w(CHN(0, 0x00), aica_r(CHN(0, 0x00)) | KYONEX);
	last_ca = 0;
	stall_ticks = 0;
	running = 1;
	if (aica_debug)
		printk(KERN_INFO DRV_NAME ": start, %u of %d samples queued, %d Hz %s\n",
		       written - played, queue_max(), dsp_rate,
		       dsp_channels == 2 ? "stereo" : "mono");
}

/* What the AICA says when the play position stopped moving. */
static void aica_dump(void)
{
	printk(KERN_INFO DRV_NAME ": stalled: ch0 %04x sa %04x lsa %04x lea %04x pitch %04x tl %04x,"
	       " mon %04x eg %04x ca %04x, master %04x arm %04x, g2 timeouts %u\n",
	       aica_r(CHN(0, 0x00)) & 0xffff, aica_r(CHN(0, 0x04)) & 0xffff,
	       aica_r(CHN(0, 0x08)) & 0xffff, aica_r(CHN(0, 0x0c)) & 0xffff,
	       aica_r(CHN(0, 0x18)) & 0xffff, aica_r(CHN(0, 0x28)) & 0xffff,
	       aica_r(AICA_MON_SEL) & 0xffff, aica_r(AICA_REG + 0x2810) & 0xffff,
	       aica_r(AICA_MON_CA) & 0xffff, aica_r(AICA_MASTER) & 0xffff,
	       aica_r(AICA_ARM_RST) & 0xffff, g2_timeouts);
}

/* Stop and forget everything queued (lock held). */
static void play_reset(void)
{
	chn_stop(0);
	chn_stop(1);
	running = 0;
	written = played = zend = 0;
	last_ca = 0;
}

/* ---- Timer: follow the play position ----------------------------------- */

static void dsp_tick(unsigned long unused)
{
	unsigned long flags;
	u32 ca;

	spin_lock_irqsave(&dsp_lock, flags);
	if (aica_debug && ++debug_ticks >= HZ) {	/* once a second */
		debug_ticks = 0;
		if (aica_debug > 1 && running)
			printk(KERN_INFO DRV_NAME ": ca %u played %u written %u\n",
			       last_ca, played, written);
		if (g2_timeouts != g2_reported) {
			printk(KERN_INFO DRV_NAME ": G2 FIFO wait timeouts: %u\n", g2_timeouts);
			g2_reported = g2_timeouts;
		}
	}
	if (running) {
		ca = aica_r(AICA_MON_CA) & 0xffff;
		if (ca >= RING)
			ca = 0;
		stall_ticks = (ca == last_ca) ? stall_ticks + 1 : 0;
		played += (ca - last_ca) & RING_MASK;
		last_ca = ca;
		if (stall_ticks == 2) {
			/* Not moving 20 ms after the key on: key on again. */
			aica_w(CHN(0, 0x00), aica_r(CHN(0, 0x00)) | KYONEX);
			if (aica_debug)
				printk(KERN_INFO DRV_NAME ": key on again\n");
		}
		else if (stall_ticks >= HZ / 4) {
			/* The channel does not play: never leave writers
			 * waiting for space forever. */
			if (aica_debug)
				aica_dump();
			play_reset();
		}
		else if ((s32)(written - played) <= 0) {
			if (aica_debug)
				printk(KERN_INFO DRV_NAME ": drained\n");
			play_reset();
		}
		else if ((s32)(zend - played) < TAIL && (s32)(written - played) < TAIL)
			keep_silence();
	}
	else if (written != played && (long)(jiffies - last_write) >= IDLE_START)
		play_start();			/* short sound, nothing more coming */
	spin_unlock_irqrestore(&dsp_lock, flags);

	wake_up_interruptible(&dsp_wq);
	if (timer_on)
		mod_timer(&dsp_timer, jiffies + 1);
}

/* ---- Writing ----------------------------------------------------------- */

/* Convert n frames from kbuf into the stage, after nstage. */
static void convert(int n)
{
	unsigned char *p = kbuf;
	u16 *l = stage_l + nstage, *r = stage_r + nstage;
	int i;

	for (i = 0; i < n; i++) {
		if (dsp_fmt == AFMT_S16_LE) {
			*l++ = p[0] | (p[1] << 8);
			p += 2;
			if (dsp_channels == 2) {
				*r++ = p[0] | (p[1] << 8);
				p += 2;
			}
		}
		else {
			int x = (dsp_fmt == AFMT_U8) ? 0x80 : 0;

			*l++ = (u16)((p[0] ^ x) << 8);
			p++;
			if (dsp_channels == 2) {
				*r++ = (u16)((p[0] ^ x) << 8);
				p++;
			}
		}
	}
	nstage += n;
}

/* Put the even part of the stage into the ring; keep an odd frame. */
static void push_stage(int pad)
{
	unsigned long flags;
	int n;

	if (pad && (nstage & 1)) {
		stage_l[nstage] = 0;
		stage_r[nstage] = 0;
		nstage++;
	}
	n = nstage & ~1;
	if (n) {
		spin_lock_irqsave(&dsp_lock, flags);
		ring_put(RING_L, written & RING_MASK, stage_l, n);
		if (dsp_channels == 2)
			ring_put(RING_R, written & RING_MASK, stage_r, n);
		written += n;
		last_write = jiffies;
		if (!running && (s32)(written - played) >= start_level())
			play_start();
		spin_unlock_irqrestore(&dsp_lock, flags);
	}
	if (nstage & 1) {
		stage_l[0] = stage_l[nstage - 1];
		stage_r[0] = stage_r[nstage - 1];
	}
	nstage &= 1;
}

static int wait_space(struct file *file, int need)
{
	unsigned long flags;
	int space;

	for (;;) {
		spin_lock_irqsave(&dsp_lock, flags);
		space = ring_space();
		spin_unlock_irqrestore(&dsp_lock, flags);
		if (space >= need)
			return space;
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		if (signal_pending(current))
			return -ERESTARTSYS;
		set_current_state(TASK_INTERRUPTIBLE);
		schedule_timeout(1);
	}
}

static ssize_t dsp_write(struct file *file, const char *buf, size_t count, loff_t *ppos)
{
	int fb = frame_bytes(), fshift = frame_shift(), space, n, bytes;
	size_t done = 0, avail;

	if (ppos != &file->f_pos)
		return -ESPIPE;

	while (count > 0) {
		/* Not even one whole frame: keep the bytes for next time. */
		if (ncarry + count < (size_t)fb) {
			if (copy_from_user(carry + ncarry, buf, count))
				return done ? done : -EFAULT;
			ncarry += count;
			done += count;
			break;
		}

		space = wait_space(file, 2);
		if (space < 0)
			return done ? done : space;

		avail = (ncarry + count) >> fshift;	/* whole frames on offer */
		n = space - nstage;
		if (n > STAGE - nstage)
			n = STAGE - nstage;
		if ((size_t)n > avail)
			n = avail;
		if (n < 1)
			n = 1;

		bytes = n * fb - ncarry;
		memcpy(kbuf, carry, ncarry);
		if (copy_from_user(kbuf + ncarry, buf, bytes))
			return done ? done : -EFAULT;
		ncarry = 0;
		convert(n);
		buf += bytes;
		count -= bytes;
		done += bytes;
		push_stage(0);
	}
	return done;
}

/* Queue what is left, start, and (unless nonblocking) wait until played. */
static int dsp_sync(struct file *file, int wait)
{
	unsigned long flags, until = jiffies + 5 * HZ;
	int busy;

	if (nstage) {
		if (wait_space(file, 2) < 0)
			return -EAGAIN;
		push_stage(1);
	}
	spin_lock_irqsave(&dsp_lock, flags);
	if (!running && written != played)
		play_start();
	spin_unlock_irqrestore(&dsp_lock, flags);

	while (wait) {
		spin_lock_irqsave(&dsp_lock, flags);
		busy = running;
		spin_unlock_irqrestore(&dsp_lock, flags);
		if (!busy)
			break;
		if (signal_pending(current))
			return -ERESTARTSYS;
		if ((long)(jiffies - until) > 0)
			break;
		set_current_state(TASK_INTERRUPTIBLE);
		schedule_timeout(1);
	}
	return 0;
}

static void dsp_reset(void)
{
	unsigned long flags;

	spin_lock_irqsave(&dsp_lock, flags);
	play_reset();
	spin_unlock_irqrestore(&dsp_lock, flags);
	nstage = 0;
	ncarry = 0;
}

/* ---- File operations --------------------------------------------------- */

static unsigned int dsp_poll(struct file *file, poll_table *wait)
{
	unsigned long flags;
	int space;

	poll_wait(file, &dsp_wq, wait);
	spin_lock_irqsave(&dsp_lock, flags);
	space = ring_space();
	spin_unlock_irqrestore(&dsp_lock, flags);
	if (space * frame_bytes() >= (1 << dsp_fragshift))
		return POLLOUT | POLLWRNORM;
	return 0;
}

/* ---- Mixer: VOLUME and PCM, stereo, 0..100 ----------------------------- */

static const mixer_info aica_mixer_info = { "AICA", "Yamaha AICA (Dreamcast)", 0 };

static int mixer_ioctl(unsigned int cmd, unsigned long arg)
{
	int *p = (int *)arg;
	int val, l, r, *target;
	unsigned long flags;

	switch (cmd) {
	case OSS_GETVERSION:
		return put_user(SOUND_VERSION, p);

	case SOUND_MIXER_INFO: {
		mixer_info mi = aica_mixer_info;

		mi.modify_counter = mix_modify;
		return copy_to_user((void *)arg, &mi, sizeof(mi)) ? -EFAULT : 0;
	}

	case SOUND_MIXER_READ_DEVMASK:
	case SOUND_MIXER_READ_STEREODEVS:
		return put_user(SOUND_MASK_VOLUME | SOUND_MASK_PCM, p);

	case SOUND_MIXER_READ_RECMASK:
	case SOUND_MIXER_READ_RECSRC:
	case SOUND_MIXER_READ_CAPS:
		return put_user(0, p);

	case SOUND_MIXER_READ_VOLUME:
		return put_user(mix_vol, p);

	case SOUND_MIXER_READ_PCM:
		return put_user(mix_pcm, p);

	case SOUND_MIXER_WRITE_VOLUME:
		target = &mix_vol;
		break;

	case SOUND_MIXER_WRITE_PCM:
		target = &mix_pcm;
		break;

	default:
		if (aica_debug)
			printk(KERN_INFO DRV_NAME ": mixer ioctl %08x not supported\n", cmd);
		return -EINVAL;
	}

	if (get_user(val, p))
		return -EFAULT;
	l = val & 0xff;
	r = (val >> 8) & 0xff;
	if (l > 100)
		l = 100;
	if (r > 100)
		r = 100;
	val = l | (r << 8);

	spin_lock_irqsave(&dsp_lock, flags);
	*target = val;
	mix_modify++;
	apply_volume();
	spin_unlock_irqrestore(&dsp_lock, flags);
	return put_user(val, p);
}

static int mixer_fop_ioctl(struct inode *inode, struct file *file, unsigned int cmd, unsigned long arg)
{
	return mixer_ioctl(cmd, arg);
}

static int mixer_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int mixer_release(struct inode *inode, struct file *file)
{
	return 0;
}

/* ---- DSP ioctls -------------------------------------------------------- */

static int dsp_ioctl(struct inode *inode, struct file *file, unsigned int cmd, unsigned long arg)
{
	int *p = (int *)arg;
	int val, fb;
	unsigned long flags;

	/* OSS lets programs send mixer ioctls to /dev/dsp too. */
	if (_IOC_TYPE(cmd) == 'M')
		return mixer_ioctl(cmd, arg);

	switch (cmd) {
	case SNDCTL_DSP_RESET:
		dsp_reset();
		return 0;

	case SNDCTL_DSP_SYNC:
		return dsp_sync(file, 1);

	case SNDCTL_DSP_POST:
		return dsp_sync(file, 0);

	case SNDCTL_DSP_SPEED:
		if (get_user(val, p))
			return -EFAULT;
		if (val > 0) {
			dsp_sync(file, 1);
			if (val < 8000)
				val = 8000;
			if (val > 48000)
				val = 48000;
			dsp_rate = val;
		}
		return put_user(dsp_rate, p);

	case SOUND_PCM_READ_RATE:
		return put_user(dsp_rate, p);

	case SNDCTL_DSP_STEREO:
		if (get_user(val, p))
			return -EFAULT;
		dsp_sync(file, 1);
		dsp_channels = val ? 2 : 1;
		return put_user(dsp_channels - 1, p);

	case SNDCTL_DSP_CHANNELS:
		if (get_user(val, p))
			return -EFAULT;
		if (val > 0) {
			dsp_sync(file, 1);
			dsp_channels = (val >= 2) ? 2 : 1;
		}
		return put_user(dsp_channels, p);

	case SOUND_PCM_READ_CHANNELS:
		return put_user(dsp_channels, p);

	case SNDCTL_DSP_GETFMTS:
		return put_user(AFMT_U8 | AFMT_S8 | AFMT_S16_LE, p);

	case SNDCTL_DSP_SETFMT:
		if (get_user(val, p))
			return -EFAULT;
		if (val != AFMT_QUERY &&
		    (val == AFMT_U8 || val == AFMT_S8 || val == AFMT_S16_LE)) {
			dsp_sync(file, 1);
			dsp_fmt = val;
		}
		return put_user(dsp_fmt, p);

	case SOUND_PCM_READ_BITS:
		return put_user(dsp_fmt == AFMT_S16_LE ? 16 : 8, p);

	case SNDCTL_DSP_GETBLKSIZE:
		return put_user(1 << dsp_fragshift, p);

	case SNDCTL_DSP_SETFRAGMENT:
		if (get_user(val, p))
			return -EFAULT;
		fb = (val >> 16) & 0x7fff;		/* number of fragments */
		val &= 0xffff;
		if (val < 8)
			val = 8;
		if (val > 14)
			val = 14;
		dsp_fragshift = val;
		dsp_frags = (fb >= 0x7fff) ? 0 : (fb < 2 ? 2 : fb);
		if (aica_debug)
			printk(KERN_INFO DRV_NAME ": %d fragments of %d bytes\n",
			       dsp_frags, 1 << dsp_fragshift);
		return 0;

	case SNDCTL_DSP_GETOSPACE: {
		audio_buf_info abi;

		fb = frame_bytes();
		spin_lock_irqsave(&dsp_lock, flags);
		val = ring_space() - nstage;
		spin_unlock_irqrestore(&dsp_lock, flags);
		if (val < 0)
			val = 0;
		abi.fragsize = 1 << dsp_fragshift;
		abi.fragstotal = (queue_max() * fb) >> dsp_fragshift;
		abi.bytes = val * fb;
		abi.fragments = abi.bytes >> dsp_fragshift;
		return copy_to_user((void *)arg, &abi, sizeof(abi)) ? -EFAULT : 0;
	}

	case SNDCTL_DSP_GETODELAY:
		spin_lock_irqsave(&dsp_lock, flags);
		val = (int)(written - played) + nstage;
		spin_unlock_irqrestore(&dsp_lock, flags);
		return put_user(val * frame_bytes(), p);

	case SNDCTL_DSP_GETOPTR: {
		count_info ci;

		fb = frame_bytes();
		spin_lock_irqsave(&dsp_lock, flags);
		ci.bytes = played * fb;
		ci.ptr = (played & RING_MASK) * fb;
		spin_unlock_irqrestore(&dsp_lock, flags);
		ci.blocks = 0;
		return copy_to_user((void *)arg, &ci, sizeof(ci)) ? -EFAULT : 0;
	}

	case SNDCTL_DSP_NONBLOCK:
		file->f_flags |= O_NONBLOCK;
		return 0;

	case SNDCTL_DSP_GETCAPS:
		return put_user(DSP_CAP_TRIGGER, p);

	case SNDCTL_DSP_GETTRIGGER:
		return put_user(PCM_ENABLE_OUTPUT, p);

	case SNDCTL_DSP_SETTRIGGER:
		return 0;

	case SNDCTL_DSP_GETISPACE:
	case SNDCTL_DSP_SETDUPLEX:
		return -EINVAL;
	}
	if (aica_debug)
		printk(KERN_INFO DRV_NAME ": ioctl %08x not supported\n", cmd);
	return -EINVAL;
}

static ssize_t dsp_read(struct file *file, char *buf, size_t count, loff_t *ppos)
{
	return -EINVAL;				/* the AICA cannot record */
}

static loff_t dsp_llseek(struct file *file, loff_t offset, int origin)
{
	return -ESPIPE;
}

static struct file_operations mixer_ops;

static int dsp_open(struct inode *inode, struct file *file)
{
	unsigned long flags;

	/* A /dev/mixer node outside devfs reaches the major's (dsp) operations:
	 * hand the file over to the mixer ones (same module owner, so the use
	 * count stays balanced). */
	if (MINOR(inode->i_rdev) == MIXER_MINOR) {
		file->f_op = &mixer_ops;
		return mixer_open(inode, file);
	}
	if (MINOR(inode->i_rdev) != DSP_MINOR)
		return -ENODEV;
	if (dsp_busy)
		return -EBUSY;
	dsp_busy = 1;

	/* OSS defaults on every open. */
	dsp_fmt = AFMT_U8;
	dsp_channels = 1;
	dsp_rate = 8000;
	dsp_fragshift = 12;
	dsp_frags = 0;
	nstage = 0;
	ncarry = 0;

	spin_lock_irqsave(&dsp_lock, flags);
	play_reset();
	timer_on = 1;
	spin_unlock_irqrestore(&dsp_lock, flags);

	init_timer(&dsp_timer);
	dsp_timer.function = dsp_tick;
	dsp_timer.data = 0;
	dsp_timer.expires = jiffies + 1;
	add_timer(&dsp_timer);
	return 0;
}

static int dsp_release(struct inode *inode, struct file *file)
{
	unsigned long flags;

	if (file->f_flags & O_NONBLOCK)
		dsp_reset();
	else
		dsp_sync(file, 1);		/* play what is left */

	spin_lock_irqsave(&dsp_lock, flags);
	timer_on = 0;
	play_reset();
	spin_unlock_irqrestore(&dsp_lock, flags);
	del_timer(&dsp_timer);
	dsp_busy = 0;
	return 0;
}

static struct file_operations dsp_ops = {
	owner:		THIS_MODULE,
	llseek:		dsp_llseek,
	read:		dsp_read,
	write:		dsp_write,
	poll:		dsp_poll,
	ioctl:		dsp_ioctl,
	open:		dsp_open,
	release:	dsp_release,
};

static struct file_operations mixer_ops = {
	owner:		THIS_MODULE,
	llseek:		dsp_llseek,
	ioctl:		mixer_fop_ioctl,
	open:		mixer_open,
	release:	mixer_release,
};

/* ---- Module ------------------------------------------------------------ */

static void aica_hw_init(void)
{
	unsigned long flags;
	int ch;

	local_irq_save(flags);
	aica_w(AICA_ARM_RST, aica_r(AICA_ARM_RST) | 1);	/* ARM7 in reset */
	aica_w(AICA_MASTER, 0);				/* stereo, volume 0 */
	for (ch = 0; ch < 64; ch++) {			/* all channels off */
		aica_w(CHN(ch, 0x00), KYONEX);
		aica_w(CHN(ch, 0x10), 0x1f);
		aica_w(CHN(ch, 0x14), 0x1f);
		aica_w(CHN(ch, 0x2c), 0x1ff8);
		aica_w(CHN(ch, 0x30), 0x1ff8);
		aica_w(CHN(ch, 0x34), 0x1ff8);
		aica_w(CHN(ch, 0x38), 0x1ff8);
		aica_w(CHN(ch, 0x3c), 0x1ff8);
	}
	ring_put(RING_L, 0, NULL, RING);
	ring_put(RING_R, 0, NULL, RING);
	aica_w(AICA_MASTER, 0x000f);			/* stereo, volume max */
	local_irq_restore(flags);
}

static int __init aica_dsp_init(void)
{
	int ret;

	if (aica_volume < 0)
		aica_volume = 0;
	if (aica_volume > 255)
		aica_volume = 255;
	if (aica_latency < 0)
		aica_latency = 0;
	if (aica_latency > 2000)
		aica_latency = 2000;

	aica_hw_init();

	ret = register_chrdev(OSS_MAJOR, "sound", &dsp_ops);
	if (ret < 0) {
		printk(KERN_WARNING DRV_NAME ": major %d is taken (another sound driver?)\n", OSS_MAJOR);
		return ret;
	}
	dsp_devfs = devfs_register(NULL, "dsp", DEVFS_FL_DEFAULT, OSS_MAJOR, DSP_MINOR,
				   S_IFCHR | S_IRUGO | S_IWUGO, &dsp_ops, NULL);
	mixer_devfs = devfs_register(NULL, "mixer", DEVFS_FL_DEFAULT, OSS_MAJOR, MIXER_MINOR,
				     S_IFCHR | S_IRUGO | S_IWUGO, &mixer_ops, NULL);

	printk(KERN_INFO "AICA sound: /dev/dsp and /dev/mixer, %d-sample ring per channel (" DRV_NAME " " DRV_VERSION ")\n", RING);
	return 0;
}

static void __exit aica_dsp_exit(void)
{
	unsigned long flags;

	spin_lock_irqsave(&dsp_lock, flags);
	play_reset();
	spin_unlock_irqrestore(&dsp_lock, flags);
	devfs_unregister(mixer_devfs);
	devfs_unregister(dsp_devfs);
	unregister_chrdev(OSS_MAJOR, "sound");
}

module_init(aica_dsp_init);
module_exit(aica_dsp_exit);

EXPORT_NO_SYMBOLS;
MODULE_AUTHOR("Scrivani DC");
MODULE_DESCRIPTION("OSS /dev/dsp output for the Dreamcast AICA");
MODULE_PARM(aica_volume, "i");
MODULE_PARM_DESC(aica_volume, "Output volume 0-255 (default 255)");
MODULE_PARM(aica_latency, "i");
MODULE_PARM_DESC(aica_latency, "Least sound queued for programs that set fragments, in ms (default 200, max 2000)");
MODULE_PARM(aica_debug, "i");
MODULE_PARM_DESC(aica_debug, "1: print start/stop and unknown ioctls, 2: also the play position every second");
#ifdef MODULE_LICENSE
MODULE_LICENSE("GPL");
#endif
