# Makefile for vmu_flash.o (SEGA VMU memory card), DODCL+.
#
# Build it natively on the Dreamcast:   make
# Load the driver:                      insmod vmu_flash.o
# Install (module):                    make install
#
# The kernel headers are the shared Linux 2.4.5 headers of DODCL+ in
# ../linux-2.4.5-dc/include, which also hold linux/maple.h (the maple bus
# interface of the running kernel) and dodcl/maple_unit.h.

CC      = gcc
KINC    = ../linux-2.4.5-dc/include
CFLAGS  = -D__KERNEL__ -DMODULE -nostdinc -I$(KINC) -iwithprefix include \
          -O2 -fomit-frame-pointer -fno-strict-aliasing -fno-common \
          -m4-nofpu -Wall -Wshadow

all: vmu_flash.o

vmu_flash.o: vmu_flash.c $(KINC)/linux/maple.h $(KINC)/dodcl/maple_unit.h
	$(CC) $(CFLAGS) -c -o $@ vmu_flash.c

install: all
	cp -f vmu_flash.o /lib/modules/2.4.5/misc/vmu_flash.o

clean:
	rm -f vmu_flash.o
