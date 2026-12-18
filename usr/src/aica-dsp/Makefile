# Makefile for aica_dsp.o (OSS /dev/dsp for the Dreamcast AICA) and the
# aicaplay test tool, DODCL+.
#
# Build it natively on the Dreamcast:   make
# Load the driver:                      insmod aica_dsp.o
# Install (module and tool):           make install
#
# The kernel headers are the shared Linux 2.4.5 headers of DODCL+ in
# ../linux-2.4.5-dc/include.

CC      = gcc
KINC    = ../linux-2.4.5-dc/include
CFLAGS  = -D__KERNEL__ -DMODULE -nostdinc -I$(KINC) -iwithprefix include \
          -O2 -fomit-frame-pointer -fno-strict-aliasing -fno-common \
          -m4-nofpu -Wall -Wshadow

all: aica_dsp.o aicaplay

aica_dsp.o: aica_dsp.c
	$(CC) $(CFLAGS) -c -o $@ aica_dsp.c

aicaplay: aicaplay.c
	$(CC) -O2 -Wall -o $@ aicaplay.c

install: all
	cp -f aica_dsp.o /lib/modules/2.4.5/misc/aica_dsp.o
	cp -f aicaplay /usr/bin/aicaplay

clean:
	rm -f aica_dsp.o aicaplay
