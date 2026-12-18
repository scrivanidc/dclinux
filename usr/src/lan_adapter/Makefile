# Makefile for lan_adapter.o (SEGA LAN adapter HIT-0300), DODCL+ edition.
#
# Build it natively on the Dreamcast:   make
# Then load it:                         insmod lan_adapter.o [hit_debug=2]
#
# The headers in ../linux-2.4.5-dc/include are the Linux 2.4.5 headers whose struct layouts
# (net_device, sk_buff) match the running Dreamcast Linux kernel. Do NOT build
# against /usr/include/linux (2.4.1, wrong sk_buff layout) or any other kernel
# version: the module would load, but packets would be corrupted.
#
# Original Makefile: Copyright (C) 2002/2003 Christian Berger, GPL v2 or later.

CC       = gcc
KINC     = ../linux-2.4.5-dc/include
CFLAGS   = -D__KERNEL__ -DMODULE -nostdinc -I$(KINC) -iwithprefix include \
           -O2 -fomit-frame-pointer -fno-strict-aliasing -fno-common \
           -m4-nofpu -Wall -Wshadow

all: lan_adapter.o

lan_adapter.o: lan_adapter.c lan_adapter.h
	$(CC) $(CFLAGS) -c -o $@ lan_adapter.c

clean:
	rm -f lan_adapter.o
