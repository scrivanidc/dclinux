# Makefile for mlcd.o (SEGA VMU LCD display) and text2lcd, DODCL+ edition.
#
# Build it natively on the Dreamcast:   make
# Load the driver:                      insmod mlcd.o
# Install (module and tool):           make install
#
# The kernel headers are the shared Linux 2.4.5 headers of DODCL+ in
# ../linux-2.4.5-dc/include, which also hold linux/maple.h (the maple bus
# interface of the running kernel) and dodcl/maple_unit.h.
#
# Original Makefile: Copyright (C) 2002/2003 Christian Berger, GPL v2 or later.

CC      = gcc
KINC    = ../linux-2.4.5-dc/include
CFLAGS  = -D__KERNEL__ -DMODULE -nostdinc -I$(KINC) -iwithprefix include \
          -O2 -fomit-frame-pointer -fno-strict-aliasing -fno-common \
          -m4-nofpu -Wall -Wshadow

all: mlcd.o text2lcd

mlcd.o: mlcd.c $(KINC)/linux/maple.h $(KINC)/dodcl/maple_unit.h
	$(CC) $(CFLAGS) -c -o $@ mlcd.c

text2lcd: text2lcd.c
	$(CC) -O2 -Wall -o $@ text2lcd.c

install: all
	cp -f mlcd.o /lib/modules/2.4.5/misc/mlcd.o
	cp -f text2lcd /usr/bin/text2lcd

clean:
	rm -f mlcd.o text2lcd
