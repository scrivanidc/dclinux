/*
 * aicaplay - test tones and WAV playback through /dev/dsp (DODCL+)
 *
 * Copyright (C) 2026 Scrivani DC. GPL v2 or later.
 *
 *   aicaplay                 test tones: left, right, both (16-bit stereo,
 *                            44100 Hz), then 8-bit mono at 22050 Hz
 *   aicaplay FILE.wav        play a PCM WAV file (8 or 16 bit, mono/stereo)
 *   aicaplay -v ...          print what is done
 *   aicaplay -m              show the mixer volume (/dev/mixer)
 *   aicaplay -m 80           set the volume, 0-100, both sides
 *   aicaplay -m 80,60        set left and right
 *
 * Uses the same OSS ioctls as other programs (SETFMT, CHANNELS, SPEED).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

static int verbose;

static int dsp_open(int fmt, int channels, int rate)
{
	int fd = open("/dev/dsp", O_WRONLY), v;

	if (fd < 0) {
		perror("/dev/dsp");
		exit(1);
	}
	v = fmt;
	if (ioctl(fd, SNDCTL_DSP_SETFMT, &v) < 0 || v != fmt) {
		fprintf(stderr, "format %#x not supported\n", fmt);
		exit(1);
	}
	v = channels;
	if (ioctl(fd, SNDCTL_DSP_CHANNELS, &v) < 0 || v != channels) {
		fprintf(stderr, "%d channels not supported\n", channels);
		exit(1);
	}
	v = rate;
	if (ioctl(fd, SNDCTL_DSP_SPEED, &v) < 0) {
		perror("SNDCTL_DSP_SPEED");
		exit(1);
	}
	if (verbose)
		fprintf(stderr, "dsp: format %#x, %d channel(s), %d Hz\n", fmt, channels, v);
	return fd;
}

static void put(int fd, const void *buf, int n)
{
	const char *p = buf;
	int r;

	while (n > 0) {
		r = write(fd, p, n);
		if (r < 0) {
			perror("write");
			exit(1);
		}
		p += r;
		n -= r;
	}
}

/* Triangle wave, integer only: phase is 16.16 fixed point of one period. */
static int tri(unsigned int *phase, unsigned int step, int amp)
{
	unsigned int ph = (*phase += step) & 0xffff;
	int v = (ph < 0x8000) ? (int)ph : (int)(0xffff - ph);	/* 0..0x7fff */

	return ((v - 0x4000) * amp) >> 14;
}

static void tones(void)
{
	short buf[2 * 1024];
	unsigned char b8[1024];
	unsigned int p1 = 0, p2 = 0;
	int fd, sec, i, part;
	/* step = freq * 65536 / rate */
	unsigned int s440 = 440 * 65536 / 44100, s660 = 660 * 65536 / 44100;

	fd = dsp_open(AFMT_S16_LE, 2, 44100);
	for (part = 0; part < 3; part++) {
		if (verbose)
			fprintf(stderr, "%s\n", part == 0 ? "left 440 Hz" : part == 1 ? "right 660 Hz" : "both");
		for (sec = 0; sec < 44100; sec += 1024) {
			for (i = 0; i < 1024; i++) {
				int l = tri(&p1, s440, 12000), r = tri(&p2, s660, 12000);

				buf[2 * i] = (part != 1) ? l : 0;
				buf[2 * i + 1] = (part != 0) ? r : 0;
			}
			put(fd, buf, sizeof(buf));
		}
	}
	close(fd);				/* waits until played */

	if (verbose)
		fprintf(stderr, "8-bit mono 22050 Hz, 330 Hz\n");
	fd = dsp_open(AFMT_U8, 1, 22050);
	p1 = 0;
	for (sec = 0; sec < 22050; sec += 1024) {
		for (i = 0; i < 1024; i++)
			b8[i] = 128 + (tri(&p1, 330 * 65536 / 22050, 12000) >> 8);
		put(fd, b8, sizeof(b8));
	}
	close(fd);
}

static unsigned int le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24; }
static unsigned int le16(const unsigned char *p) { return p[0] | p[1] << 8; }

static void wav(const char *name)
{
	unsigned char h[8], fmt[16], buf[8192];
	unsigned int len, rate = 0, channels = 0, bits = 0, n;
	FILE *f = fopen(name, "rb");
	int fd = -1;

	if (!f) {
		perror(name);
		exit(1);
	}
	if (fread(h, 1, 8, f) != 8 || memcmp(h, "RIFF", 4) || fread(h, 1, 4, f) != 4 || memcmp(h, "WAVE", 4)) {
		fprintf(stderr, "%s: not a WAV file\n", name);
		exit(1);
	}
	while (fread(h, 1, 8, f) == 8) {
		len = le32(h + 4);
		if (!memcmp(h, "fmt ", 4)) {
			if (len < 16 || fread(fmt, 1, 16, f) != 16) {
				fprintf(stderr, "%s: bad fmt chunk\n", name);
				exit(1);
			}
			if (le16(fmt) != 1) {
				fprintf(stderr, "%s: not PCM (format %u)\n", name, le16(fmt));
				exit(1);
			}
			channels = le16(fmt + 2);
			rate = le32(fmt + 4);
			bits = le16(fmt + 14);
			fseek(f, (len - 16 + 1) & ~1, SEEK_CUR);
		}
		else if (!memcmp(h, "data", 4)) {
			if (!rate || (bits != 8 && bits != 16) || channels < 1 || channels > 2) {
				fprintf(stderr, "%s: unsupported (%u bit, %u channels)\n", name, bits, channels);
				exit(1);
			}
			fd = dsp_open(bits == 16 ? AFMT_S16_LE : AFMT_U8, channels, rate);
			while (len > 0 && (n = fread(buf, 1, len < sizeof(buf) ? len : sizeof(buf), f)) > 0) {
				put(fd, buf, n);
				len -= n;
			}
			close(fd);
			break;
		}
		else
			fseek(f, (len + 1) & ~1, SEEK_CUR);
	}
	fclose(f);
	if (fd < 0) {
		fprintf(stderr, "%s: no data\n", name);
		exit(1);
	}
}

static void mixer(const char *arg)
{
	int fd = open("/dev/mixer", O_RDWR), vol, pcm, l, r;

	if (fd < 0) {
		perror("/dev/mixer");
		exit(1);
	}
	if (arg) {
		l = r = atoi(arg);
		if (strchr(arg, ','))
			r = atoi(strchr(arg, ',') + 1);
		if (l < 0 || l > 100 || r < 0 || r > 100) {
			fprintf(stderr, "volume must be 0-100\n");
			exit(1);
		}
		vol = l | (r << 8);
		if (ioctl(fd, SOUND_MIXER_WRITE_VOLUME, &vol) < 0) {
			perror("SOUND_MIXER_WRITE_VOLUME");
			exit(1);
		}
	}
	if (ioctl(fd, SOUND_MIXER_READ_VOLUME, &vol) < 0 || ioctl(fd, SOUND_MIXER_READ_PCM, &pcm) < 0) {
		perror("SOUND_MIXER_READ");
		exit(1);
	}
	printf("volume %d,%d  pcm %d,%d\n", vol & 0xff, (vol >> 8) & 0xff, pcm & 0xff, (pcm >> 8) & 0xff);
	close(fd);
}

int main(int argc, char **argv)
{
	int i = 1;

	if (i < argc && !strcmp(argv[i], "-m")) {
		mixer(i + 1 < argc ? argv[i + 1] : NULL);
		return 0;
	}
	if (i < argc && !strcmp(argv[i], "-v")) {
		verbose = 1;
		i++;
	}
	if (i < argc && argv[i][0] == '-') {
		fprintf(stderr, "usage: %s [-v] [FILE.wav]\n       %s -m [VOLUME | LEFT,RIGHT]\n", argv[0], argv[0]);
		return 1;
	}
	if (i < argc)
		wav(argv[i]);
	else
		tones();
	return 0;
}
