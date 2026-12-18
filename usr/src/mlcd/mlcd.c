/* mlcd.c: A VMU LCD display device driver for Linux, DODCL+ edition. */

/*
    Written Oct. 2003 by Christian Berger <c.berger@tu-braunschweig.de>.
    DODCL+ edition 2026 by Scrivani DC.

    This software may be used and distributed according to the
    terms of the GNU General Public License (GPL), incorporated
    herein by reference.  Drivers based on or derived from this
    code fall under the GPL and must retain the authorship,
    copyright and license notice.  This file is not a complete
    program and may only be used when the entire operating
    system is licensed under the GPL. See the file "COPYING" in
    the main directory of this archive for more details.

    Dreamcast is a registered trademark of Sega, Inc.

   ChangeLog:
    2026        Scrivani DC (DODCL+)
                Ported to the maple core of the DODCL+ kernel (2.4.5, 2001),
                which only knows unit 0 of each port: the VMUs in controller
                slots are now addressed directly (dodcl/maple_unit.h).
                Up to eight displays (/dev/mlcd0..7 = port A slot 1 ..
                port D slot 2), checked on open, so VMUs can be swapped.
                Fixed: memory leak on every write, use after free on
                disconnect, unchecked copy_from_user.
                Device nodes registered in devfs (/dev is devfs on DODCL+).
                New parameters: mlcd_flip (rotate 180 degrees), mlcd_tux.

    10-15-2003  Christian Berger <c.berger@tu-braunschweig.de>
                Code cleanup.

    10-12-2003  Christian Berger <c.berger@tu-braunschweig.de>
                Implementation of the mlcd_draw function.
*/

#include <linux/config.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/devfs_fs_kernel.h>
#include <asm/uaccess.h>

#include <dodcl/maple_unit.h>

#define DRV_NAME		"mlcd"
#define DRV_VERSION		"0.0.4-dodcl1"

#define MLCD_MAJOR_DEFAULT	65	/* as in mlcd 0.0.4 */
#define MLCD_SLOTS		(MAPLE_PORTS * 2)
#define MLCD_BYTES		192	/* 48 x 32 pixels, 1 bit each */

#define MLCD_NO_DEBUG		0
#define MLCD_INFO		2
#define MLCD_FULL_DEBUG		5

static int mlcd_major = MLCD_MAJOR_DEFAULT;
static int mlcd_debug = MLCD_NO_DEBUG;
static int mlcd_flip;		/* 1: rotate every image by 180 degrees */
static int mlcd_tux = 1;	/* 1: show Tux on every display at load time */

/* Initial image "Tux Linux", by Christian Berger :) */
static const unsigned char tuximg48x32[MLCD_BYTES] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xc0, 0x88, 0x00, 0x00,
	0x00, 0x3f, 0xe0, 0x80, 0x00, 0x00, 0x00, 0x6e, 0xe0, 0x8a, 0x94, 0xa0,
	0x00, 0x5d, 0x60, 0x8b, 0x54, 0x40, 0x00, 0x5f, 0x60, 0x8a, 0x54, 0xa0,
	0x00, 0x3f, 0xe0, 0xea, 0x4a, 0xa0, 0x00, 0x3f, 0xf0, 0x00, 0x00, 0x00,
	0x00, 0x3f, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x3e, 0x70, 0x00, 0x00, 0x00,
	0x00, 0x40, 0x38, 0x00, 0x00, 0x00, 0x00, 0xc0, 0x3c, 0x00, 0x00, 0x00,
	0x01, 0x80, 0x3c, 0x00, 0x00, 0x00, 0x01, 0x80, 0x1e, 0x00, 0x00, 0x00,
	0x03, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x03, 0x00, 0x0f, 0x00, 0x00, 0x00,
	0x02, 0x00, 0x0f, 0x80, 0x00, 0x00, 0x06, 0x00, 0x0f, 0x80, 0x00, 0x00,
	0x06, 0x00, 0x0f, 0x80, 0x00, 0x00, 0x0e, 0x00, 0x0f, 0x80, 0x00, 0x00,
	0x0e, 0x00, 0x0f, 0x80, 0x00, 0x00, 0x0f, 0x00, 0x1f, 0x80, 0x00, 0x00,
	0x3f, 0x80, 0x3f, 0x80, 0x00, 0x00, 0x7f, 0xe0, 0x3f, 0xc0, 0x00, 0x00,
	0x7f, 0xe0, 0x3f, 0xe0, 0x00, 0x00, 0x7f, 0xc0, 0x7f, 0xf0, 0x00, 0x00,
	0xff, 0xe1, 0xff, 0xe0, 0x00, 0x00, 0xff, 0xff, 0xff, 0xc0, 0x00, 0x00,
	0x3f, 0xff, 0xff, 0x00, 0x00, 0x00, 0x03, 0xe0, 0x3c, 0x00, 0x00, 0x00
};

/* One maple unit per display slot, allocated on first use. */
static struct maple_unit *mlcd_units[MLCD_SLOTS];
/* /dev/mlcd0..7: /dev is devfs on DODCL+ */
static devfs_handle_t mlcd_devfs[MLCD_SLOTS];

static unsigned char mlcd_bitrev(unsigned char b)
{
	b = (b >> 4) | (b << 4);
	b = ((b & 0xcc) >> 2) | ((b & 0x33) << 2);
	return ((b & 0xaa) >> 1) | ((b & 0x55) << 1);
}

/* Is there a display in this slot? 0 if so. Caller holds mu_lock(). */
static int mlcd_probe(int slot)
{
	struct maple_unit *u = mlcd_units[slot];

	if (!u) {
		u = mu_alloc(slot / 2, slot % 2 + 1);
		if (!u)
			return -ENOMEM;
		mlcd_units[slot] = u;
	}
	if (mu_probe(u) == MAPLE_RESPONSE_DEVINFO &&
	    (u->function & MAPLE_FUNC_LCD))
		return 0;
	return -ENODEV;
}

/* Send one 48x32 image to the display. Caller holds mu_lock(). */
static int mlcd_draw(int slot, const unsigned char *bitmap)
{
	struct maple_unit *u = mlcd_units[slot];
	unsigned char *dst;
	int i, code;

	if (!u)
		return -ENODEV;
	u->sendbuf[0] = cpu_to_be32(MAPLE_FUNC_LCD);
	u->sendbuf[1] = 0;	/* partition 0, phase 0, block 0 */
	dst = (unsigned char *)&u->sendbuf[2];
	if (mlcd_flip)
		for (i = 0; i < MLCD_BYTES; i++)
			dst[i] = mlcd_bitrev(bitmap[MLCD_BYTES - 1 - i]);
	else
		memcpy(dst, bitmap, MLCD_BYTES);

	code = mu_xfer(u, MAPLE_COMMAND_BWRITE, 2 + MLCD_BYTES / 4);
	if (mlcd_debug >= MLCD_FULL_DEBUG)
		printk(KERN_DEBUG "MLCD: slot %d: write answered %d\n",
		       slot, code);
	switch (code) {
	case MAPLE_RESPONSE_OK:
		return 0;
	case MAPLE_RESPONSE_NONE:
		return -ENODEV;
	case MU_TIMEOUT:
		return -ETIMEDOUT;
	default:
		return -EIO;
	}
}

/*
 * Character device: /dev/mlcdN, minor N = (port * 2) + (slot - 1).
 * Each write must hold one whole image: 192 bytes, 6 bytes per row,
 * top row first, most significant bit = leftmost pixel.
 */
static int mlcd_open(struct inode *inode, struct file *file)
{
	int slot = MINOR(inode->i_rdev);
	int err;

	if (slot >= MLCD_SLOTS)
		return -ENODEV;
	mu_lock();
	err = mlcd_probe(slot);
	mu_unlock();
	if (err)
		return err;
	file->private_data = (void *)slot;
	return 0;
}

static int mlcd_release(struct inode *inode, struct file *file)
{
	return 0;
}

static ssize_t mlcd_write(struct file *file, const char *buffer,
			  size_t count, loff_t *pos)
{
	unsigned char image[MLCD_BYTES];
	int slot = (int)file->private_data;
	int err;

	if (count != MLCD_BYTES)
		return -EINVAL;
	if (copy_from_user(image, buffer, MLCD_BYTES))
		return -EFAULT;
	mu_lock();
	err = mlcd_draw(slot, image);
	mu_unlock();
	return err ? err : count;
}

static struct file_operations mlcd_ops = {
	owner:		THIS_MODULE,
	write:		mlcd_write,
	open:		mlcd_open,
	release:	mlcd_release,
};

static int __init mlcd_init(void)
{
	int slot, result, found = 0;

	printk(KERN_INFO "SEGA VMU LCD display driver (" DRV_NAME ".c, v"
	       DRV_VERSION ", C. Berger, DODCL+ edition)\n");

	result = register_chrdev(mlcd_major, DRV_NAME, &mlcd_ops);
	if (result < 0) {
		printk(KERN_WARNING "MLCD: cannot get major %d\n", mlcd_major);
		return result;
	}
	if (mlcd_major == 0)
		mlcd_major = result;

	for (slot = 0; slot < MLCD_SLOTS; slot++) {
		char name[] = "mlcd0";

		name[4] = '0' + slot;
		mlcd_devfs[slot] = devfs_register(NULL, name, DEVFS_FL_DEFAULT,
						  mlcd_major, slot, S_IFCHR |
						  S_IRUSR | S_IWUSR | S_IWGRP,
						  &mlcd_ops, NULL);
	}

	mu_lock();
	for (slot = 0; slot < MLCD_SLOTS; slot++) {
		if (mlcd_probe(slot) == 0) {
			found++;
			printk(KERN_INFO "MLCD: %s at port %c slot %d: "
			       "/dev/mlcd%d\n", mlcd_units[slot]->product_name,
			       mu_port_name[slot / 2], slot % 2 + 1, slot);
			if (mlcd_tux)
				mlcd_draw(slot, tuximg48x32);
		} else if (mlcd_units[slot]) {
			mu_free(mlcd_units[slot]);	/* nothing there */
			mlcd_units[slot] = NULL;
		}
	}
	mu_unlock();

	if (!found)
		printk(KERN_INFO "MLCD: no VMU found yet; plug one in and "
		       "open /dev/mlcdN\n");
	return 0;
}

static void __exit mlcd_exit(void)
{
	int slot;

	for (slot = 0; slot < MLCD_SLOTS; slot++)
		devfs_unregister(mlcd_devfs[slot]);
	unregister_chrdev(mlcd_major, DRV_NAME);
	mu_lock();
	for (slot = 0; slot < MLCD_SLOTS; slot++) {
		mu_free(mlcd_units[slot]);
		mlcd_units[slot] = NULL;
	}
	mu_unlock();
	printk(KERN_INFO "MLCD: unloaded\n");
}

MODULE_PARM(mlcd_major, "i");
MODULE_PARM_DESC(mlcd_major, "Character device major number, 0 for a free "
		 "one (default 65)");
MODULE_PARM(mlcd_debug, "i");
MODULE_PARM_DESC(mlcd_debug, "Debug level: 0, 2, 5");
MODULE_PARM(mlcd_flip, "i");
MODULE_PARM_DESC(mlcd_flip, "1: rotate every image by 180 degrees");
MODULE_PARM(mlcd_tux, "i");
MODULE_PARM_DESC(mlcd_tux, "1: show Tux on every display at load time");
MODULE_AUTHOR("Christian Berger <c.berger@tu-braunschweig.de>, "
	      "Scrivani DC (DODCL+)");
MODULE_DESCRIPTION("Device driver for the SEGA VMU LCD display.");
#ifdef MODULE_LICENSE
MODULE_LICENSE("GPL");
#endif
EXPORT_NO_SYMBOLS;

module_init(mlcd_init);
module_exit(mlcd_exit);
