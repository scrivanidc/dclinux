/*
 * vmu_flash.c - SEGA VMU memory card as a character device, DODCL+ edition
 *
 * Copyright (C) 2026 Scrivani DC (DODCL+). GPL v2 or later.
 *
 * Raw access to the flash of up to eight VMUs (or other maple memory
 * cards): /dev/vmuN, minor N = (port * 2) + (slot - 1), so /dev/vmu0 is
 * the card in slot 1 of the controller in port A. The device is a plain
 * file of numblocks * 512 bytes (128 KB on a standard VMU):
 *
 *     dd if=/dev/vmu0 of=vmu-backup.bin bs=512     (back up)
 *     dd if=vmu-backup.bin of=/dev/vmu0 bs=512     (restore)
 *
 * The block protocol (read, write in phases, function data and media info
 * layout) follows the vmu-flash MTD driver of Linux 2.6, by Adrian
 * McMenamin. The DODCL+ kernel has no MTD layer, and its maple core does
 * not see VMUs in controller slots at all, so this driver talks to the
 * units itself (dodcl/maple_unit.h) and offers a character device.
 *
 * Writes compare each block with the card first and only write the blocks
 * that differ; every written block is read back and checked (vmu_verify).
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/devfs_fs_kernel.h>
#include <asm/uaccess.h>

#define MU_SEND_WORDS	(2 + 128)	/* a whole 512-byte block in one phase */
#include <dodcl/maple_unit.h>

#define DRV_NAME		"vmu"
#define DRV_VERSION		"1.0-dodcl1"

#define VMU_MAJOR_DEFAULT	241	/* "local/experimental use" range */
#define VMU_SLOTS		(MAPLE_PORTS * 2)
#define VMU_BLOCKLEN		512	/* the only block size handled */
#define VMU_BLOCKSHIFT		9
#define VMU_DEFAULT_BLOCKS	256	/* standard VMU: 128 KB */
#define VMU_TRIES		3

static int vmu_major = VMU_MAJOR_DEFAULT;
static int vmu_verify = 1;	/* read every written block back */
static int vmu_sync = 1;	/* finish each block write with BSYNC */
static int vmu_debug;

struct vmu_card {
	struct maple_unit *u;
	int slot;
	unsigned int blocklen, writecnt, readcnt;
	unsigned int phaseshift;	/* phase length = blocklen >> phaseshift */
	unsigned int numblocks, userblocks;
	int cached;			/* block held in cache[], -1 = none */
	unsigned char cache[VMU_BLOCKLEN];
	unsigned char wbuf[VMU_BLOCKLEN];
};

static struct vmu_card *vmu_cards[VMU_SLOTS];
/* /dev/vmu0..7: /dev is devfs on DODCL+ */
static devfs_handle_t vmu_devfs[VMU_SLOTS];

static int vmu_errno(int code)
{
	switch (code) {
	case MAPLE_RESPONSE_NONE:
		return -ENODEV;
	case MU_TIMEOUT:
		return -ETIMEDOUT;
	default:
		return -EIO;
	}
}

static unsigned long vmu_location(unsigned int phase, unsigned int block)
{
	/* partition 0 in bits 31-24, phase in 23-16, block in 15-0 */
	return cpu_to_be32((phase << 16) | (block & 0xffff));
}

/* Send with retries on "again" and timeouts. Caller holds mu_lock(). */
static int vmu_xfer(struct vmu_card *c, int command, int length)
{
	int code = MU_TIMEOUT, n;

	for (n = 0; n < VMU_TRIES; n++) {
		code = mu_xfer(c->u, command, length);
		if (code != MAPLE_RESPONSE_AGAIN && code != MU_TIMEOUT)
			break;
	}
	if (vmu_debug)
		printk(KERN_DEBUG "vmu%d: command %d answered %d\n",
		       c->slot, command, code);
	return code;
}

/* Read one block into c->cache. Caller holds mu_lock(). */
static int vmu_read_block(struct vmu_card *c, unsigned int block)
{
	int code;

	if (c->cached == (int)block)
		return 0;
	c->cached = -1;
	c->u->sendbuf[0] = cpu_to_be32(MAPLE_FUNC_MEMCARD);
	c->u->sendbuf[1] = vmu_location(0, block);
	code = vmu_xfer(c, MAPLE_COMMAND_BREAD, 2);
	if (code != MAPLE_RESPONSE_DATATRF)
		return vmu_errno(code);
	/* answer: frame header, function, location, then the data */
	memcpy(c->cache, (char *)c->u->mq.recvbuf + 12, c->blocklen);
	c->cached = block;
	return 0;
}

/* Write c->wbuf to one block. Caller holds mu_lock(). */
static int vmu_write_block(struct vmu_card *c, unsigned int block)
{
	unsigned int phaselen = c->blocklen >> c->phaseshift, phase;
	int code;

	c->cached = -1;
	for (phase = 0; phase < c->writecnt; phase++) {
		c->u->sendbuf[0] = cpu_to_be32(MAPLE_FUNC_MEMCARD);
		c->u->sendbuf[1] = vmu_location(phase, block);
		memcpy(&c->u->sendbuf[2], c->wbuf + phase * phaselen, phaselen);
		code = vmu_xfer(c, MAPLE_COMMAND_BWRITE, 2 + phaselen / 4);
		if (code != MAPLE_RESPONSE_OK) {
			printk(KERN_WARNING "vmu%d: block %u phase %u: write "
			       "failed (%d)\n", c->slot, block, phase, code);
			return vmu_errno(code);
		}
	}
	if (vmu_sync) {
		/* "write done", phase = number of phases, as the official
		   library does; some cards need it to commit the block */
		c->u->sendbuf[0] = cpu_to_be32(MAPLE_FUNC_MEMCARD);
		c->u->sendbuf[1] = vmu_location(c->writecnt, block);
		code = vmu_xfer(c, MAPLE_COMMAND_BSYNC, 2);
		if (code == MAPLE_RESPONSE_NONE || code == MU_TIMEOUT)
			return vmu_errno(code);
	}
	if (vmu_verify) {
		code = vmu_read_block(c, block);
		if (code)
			return code;
		if (memcmp(c->cache, c->wbuf, c->blocklen)) {
			printk(KERN_WARNING "vmu%d: block %u: verify failed\n",
			       c->slot, block);
			c->cached = -1;
			return -EIO;
		}
	} else {
		memcpy(c->cache, c->wbuf, c->blocklen);
		c->cached = block;
	}
	return 0;
}

/*
 * Look at the slot: is there a memory card, and how is it built?
 * Caller holds mu_lock(). Returns 0 when the card is ready to use.
 */
static int vmu_probe(int slot)
{
	struct vmu_card *c = vmu_cards[slot];
	unsigned long fd;
	unsigned short *minfo;
	unsigned int root;
	int code;

	if (!c) {
		c = kmalloc(sizeof(*c), GFP_KERNEL);
		if (!c)
			return -ENOMEM;
		memset(c, 0, sizeof(*c));
		c->slot = slot;
		c->u = mu_alloc(slot / 2, slot % 2 + 1);
		if (!c->u) {
			kfree(c);
			return -ENOMEM;
		}
		vmu_cards[slot] = c;
	}
	c->cached = -1;

	code = mu_probe(c->u);
	if (code != MAPLE_RESPONSE_DEVINFO)
		return code == MAPLE_RESPONSE_NONE ? -ENODEV : vmu_errno(code);
	if (!(c->u->function & MAPLE_FUNC_MEMCARD))
		return -ENODEV;

	/* Geometry from the function data of the memory card function */
	fd = mu_function_data(c->u, MAPLE_FUNC_MEMCARD);
	c->blocklen = (((fd >> 16) & 0xff) + 1) << 5;
	c->writecnt = (fd >> 12) & 0xf;
	c->readcnt = (fd >> 8) & 0xf;
	if (fd == 0) {
		c->blocklen = VMU_BLOCKLEN;
		c->writecnt = 4;
		c->readcnt = 1;
	}
	/* no division in here: the kernel exports no libgcc helpers */
	for (c->phaseshift = 0; c->phaseshift < 4 &&
	     (1U << c->phaseshift) < c->writecnt; c->phaseshift++)
		;
	if (c->blocklen != VMU_BLOCKLEN || c->readcnt != 1 ||
	    (1U << c->phaseshift) != c->writecnt) {
		printk(KERN_WARNING "vmu%d: unsupported card (function data "
		       "0x%08lx)\n", slot, fd);
		return -ENODEV;
	}

	/* Size from the media info (GETMINFO) of partition 0 */
	c->numblocks = VMU_DEFAULT_BLOCKS;
	c->userblocks = 0;
	c->u->sendbuf[0] = cpu_to_be32(MAPLE_FUNC_MEMCARD);
	c->u->sendbuf[1] = 0;
	code = vmu_xfer(c, MAPLE_COMMAND_GETMINFO, 2);
	if (code == MAPLE_RESPONSE_DATATRF) {
		minfo = (unsigned short *)c->u->mq.recvbuf;
		root = minfo[6];	/* root block: the last block */
		if (root > 0 && root < 4096) {
			c->numblocks = root + 1;
			c->userblocks = minfo[12];
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ */

static int vmu_open(struct inode *inode, struct file *file)
{
	int slot = MINOR(inode->i_rdev);
	int err;

	if (slot >= VMU_SLOTS)
		return -ENODEV;
	mu_lock();
	err = vmu_probe(slot);
	mu_unlock();
	if (err)
		return err;
	file->private_data = vmu_cards[slot];
	return 0;
}

static int vmu_release(struct inode *inode, struct file *file)
{
	return 0;
}

static loff_t vmu_llseek(struct file *file, loff_t offset, int whence)
{
	struct vmu_card *c = file->private_data;
	loff_t size = (unsigned long)(c->numblocks * c->blocklen);

	switch (whence) {
	case 1:
		offset += file->f_pos;
		break;
	case 2:
		offset += size;
		break;
	case 0:
		break;
	default:
		return -EINVAL;
	}
	if (offset < 0 || offset > size)
		return -EINVAL;
	file->f_pos = offset;
	return offset;
}

static ssize_t vmu_read(struct file *file, char *buf, size_t count,
			loff_t *ppos)
{
	struct vmu_card *c = file->private_data;
	loff_t size = (unsigned long)(c->numblocks * c->blocklen);
	unsigned long pos;
	unsigned int block, off, n;
	size_t done = 0;
	int err = 0;

	if (*ppos >= size)
		return 0;
	pos = (unsigned long)*ppos;	/* < 2 MB: no 64-bit division */
	if (count > size - pos)
		count = size - pos;

	while (done < count) {
		if (signal_pending(current)) {
			err = -EINTR;
			break;
		}
		block = pos >> VMU_BLOCKSHIFT;
		off = pos & (VMU_BLOCKLEN - 1);
		n = c->blocklen - off;
		if (n > count - done)
			n = count - done;

		mu_lock();
		err = vmu_read_block(c, block);
		if (!err && copy_to_user(buf + done, c->cache + off, n))
			err = -EFAULT;
		mu_unlock();
		if (err)
			break;
		done += n;
		pos += n;
	}
	*ppos = pos;
	return done ? done : err;
}

static ssize_t vmu_write(struct file *file, const char *buf, size_t count,
			 loff_t *ppos)
{
	struct vmu_card *c = file->private_data;
	loff_t size = (unsigned long)(c->numblocks * c->blocklen);
	unsigned long pos;
	unsigned int block, off, n;
	size_t done = 0;
	int err = 0;

	if (count == 0)
		return 0;
	if (*ppos >= size)
		return -ENOSPC;
	pos = (unsigned long)*ppos;
	if (count > size - pos)
		count = size - pos;

	while (done < count) {
		if (signal_pending(current)) {
			err = -EINTR;
			break;
		}
		block = pos >> VMU_BLOCKSHIFT;
		off = pos & (VMU_BLOCKLEN - 1);
		n = c->blocklen - off;
		if (n > count - done)
			n = count - done;

		mu_lock();
		err = vmu_read_block(c, block);
		if (!err) {
			memcpy(c->wbuf, c->cache, c->blocklen);
			if (copy_from_user(c->wbuf + off, buf + done, n))
				err = -EFAULT;
		}
		if (!err && memcmp(c->wbuf, c->cache, c->blocklen))
			err = vmu_write_block(c, block);
		mu_unlock();
		if (err)
			break;
		done += n;
		pos += n;
	}
	*ppos = pos;
	return done ? done : err;
}

static struct file_operations vmu_ops = {
	owner:		THIS_MODULE,
	llseek:		vmu_llseek,
	read:		vmu_read,
	write:		vmu_write,
	open:		vmu_open,
	release:	vmu_release,
};

static void vmu_free(int slot)
{
	struct vmu_card *c = vmu_cards[slot];

	if (!c)
		return;
	mu_free(c->u);
	kfree(c);
	vmu_cards[slot] = NULL;
}

static int __init vmu_init(void)
{
	struct vmu_card *c;
	int slot, result, found = 0;

	printk(KERN_INFO "SEGA VMU memory card driver v" DRV_VERSION
	       " (DODCL+)\n");

	result = register_chrdev(vmu_major, DRV_NAME, &vmu_ops);
	if (result < 0) {
		printk(KERN_WARNING "vmu: cannot get major %d\n", vmu_major);
		return result;
	}
	if (vmu_major == 0)
		vmu_major = result;

	for (slot = 0; slot < VMU_SLOTS; slot++) {
		char name[] = "vmu0";

		name[3] = '0' + slot;
		vmu_devfs[slot] = devfs_register(NULL, name, DEVFS_FL_DEFAULT,
						 vmu_major, slot, S_IFCHR |
						 S_IRUSR | S_IWUSR,
						 &vmu_ops, NULL);
	}

	mu_lock();
	for (slot = 0; slot < VMU_SLOTS; slot++) {
		if (vmu_probe(slot) == 0) {
			c = vmu_cards[slot];
			found++;
			printk(KERN_INFO "vmu: %s at port %c slot %d: /dev/vmu%d, "
			       "%u blocks of %u bytes, %u user blocks, %u "
			       "write phases\n", c->u->product_name,
			       mu_port_name[slot / 2], slot % 2 + 1, slot,
			       c->numblocks, c->blocklen, c->userblocks,
			       c->writecnt);
		} else {
			vmu_free(slot);		/* nothing there */
		}
	}
	mu_unlock();

	if (!found)
		printk(KERN_INFO "vmu: no memory card found yet; plug one in "
		       "and open /dev/vmuN\n");
	return 0;
}

static void __exit vmu_exit(void)
{
	int slot;

	for (slot = 0; slot < VMU_SLOTS; slot++)
		devfs_unregister(vmu_devfs[slot]);
	unregister_chrdev(vmu_major, DRV_NAME);
	mu_lock();
	for (slot = 0; slot < VMU_SLOTS; slot++)
		vmu_free(slot);
	mu_unlock();
	printk(KERN_INFO "vmu: unloaded\n");
}

MODULE_PARM(vmu_major, "i");
MODULE_PARM_DESC(vmu_major, "Character device major number, 0 for a free "
		 "one (default 241)");
MODULE_PARM(vmu_verify, "i");
MODULE_PARM_DESC(vmu_verify, "1: read every written block back (default)");
MODULE_PARM(vmu_sync, "i");
MODULE_PARM_DESC(vmu_sync, "1: send BSYNC after each block write (default)");
MODULE_PARM(vmu_debug, "i");
MODULE_PARM_DESC(vmu_debug, "1: log every maple answer");
MODULE_AUTHOR("Scrivani DC (DODCL+)");
MODULE_DESCRIPTION("SEGA VMU memory card as a character device");
#ifdef MODULE_LICENSE
MODULE_LICENSE("GPL");
#endif
EXPORT_NO_SYMBOLS;

module_init(vmu_init);
module_exit(vmu_exit);
