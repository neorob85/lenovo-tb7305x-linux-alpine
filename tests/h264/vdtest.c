// SPDX-License-Identifier: GPL-2.0
/*
 * Test of a stateful V4L2 H.264 decoder: vdtest [options] file.h264 > frames.nv12
 *   -d dev   device (default: the one whose driver is mt6739-vdec)
 *   -l       low delay (DISPLAY_DELAY 0)
 *   -s n     after n access units, flush the input queue and restart from the beginning (seek)
 *   -z       fuzz: damages some bytes of the slices (option -r seed)
 *   -q       no output, only timing
 *   -t       print the delay, in access units, between input and output
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#include <linux/videodev2.h>

#define OUT V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE
#define CAP V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE
struct buf { unsigned char *p; size_t n; int busy; } o[8], c[32];
static int fd, no, nc, W, H, quiet, delays, frames, errors, changes, maxdelay;
static struct v4l2_rect r;


static int io(unsigned long q, void *a, const char *n)
{
	int e;

	do e = ioctl(fd, q, a); while (e && errno == EINTR);
	if (e && n && errno != EAGAIN)
		fprintf(stderr, "%s: %s\n", n, strerror(errno));
	return e;
}

static int buffers(int type, int count, struct buf *b)
{
	struct v4l2_requestbuffers q = { .count = count, .type = type, .memory = V4L2_MEMORY_MMAP };

	if (io(VIDIOC_REQBUFS, &q, "REQBUFS"))
		exit(1);
	for (unsigned i = 0; i < q.count; i++) {
		struct v4l2_plane pl = { 0 };
		struct v4l2_buffer v = { .type = type, .memory = V4L2_MEMORY_MMAP, .index = i, .length = 1, .m.planes = &pl };

		io(VIDIOC_QUERYBUF, &v, "QUERYBUF");
		b[i].n = pl.length;
		b[i].p = mmap(0, pl.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, pl.m.mem_offset);
		if (b[i].p == MAP_FAILED) { perror("mmap"); exit(1); }
		b[i].busy = 0;
	}
	return q.count;
}

static void queue(int type, int i, size_t used, long ts)
{
	struct v4l2_plane pl = { .bytesused = used, .length = type == OUT ? o[i].n : c[i].n };
	struct v4l2_buffer v = { .type = type, .memory = V4L2_MEMORY_MMAP, .index = i, .length = 1, .m.planes = &pl, .timestamp.tv_sec = ts };

	if (!io(VIDIOC_QBUF, &v, "QBUF"))
		(type == OUT ? o : c)[i].busy = 1;
}

static void capture_setup(void)
{
	struct v4l2_format f = { .type = CAP };
	struct v4l2_selection s = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .target = V4L2_SEL_TGT_COMPOSE };
	struct v4l2_control m = { .id = V4L2_CID_MIN_BUFFERS_FOR_CAPTURE };
	int t = CAP;

	if (nc) {
		io(VIDIOC_STREAMOFF, &t, "STREAMOFF");
		for (int i = 0; i < nc; i++)
			munmap(c[i].p, c[i].n);
		struct v4l2_requestbuffers q = { .type = CAP, .memory = V4L2_MEMORY_MMAP };
		io(VIDIOC_REQBUFS, &q, "REQBUFS 0");
	}
	io(VIDIOC_G_FMT, &f, "G_FMT");
	io(VIDIOC_G_SELECTION, &s, "G_SELECTION");
	io(VIDIOC_G_CTRL, &m, "G_CTRL");
	r = s.r; W = f.fmt.pix_mp.plane_fmt[0].bytesperline; H = f.fmt.pix_mp.height;
	fprintf(stderr, "size %dx%d, visible %ux%u+%d+%d\n", W, H, r.width, r.height, r.left, r.top);
	nc = buffers(CAP, m.value + 3, c);
	for (int i = 0; i < nc; i++)
		queue(CAP, i, 0, 0);
	io(VIDIOC_STREAMON, &t, "STREAMON capture");
	changes++;
}

static long sent;
/* 1 = last */
static int output(void)
{
	struct v4l2_plane pl = { 0 };
	struct v4l2_buffer v = { .type = CAP, .memory = V4L2_MEMORY_MMAP, .length = 1, .m.planes = &pl };

	if (io(VIDIOC_DQBUF, &v, "DQBUF capture"))
		return errno == EPIPE;
	c[v.index].busy = 0;
	if (pl.bytesused) {
		unsigned char *p = c[v.index].p;

		frames++;
		if (v.flags & V4L2_BUF_FLAG_ERROR)
			errors++;
		if (sent - v.timestamp.tv_sec > maxdelay)
			maxdelay = sent - v.timestamp.tv_sec;
		if (delays)
			fprintf(stderr, "%ld ", (long)(sent - v.timestamp.tv_sec));
		if (!quiet) {
			for (unsigned y = 0; y < r.height; y++)
				fwrite(p + (r.top + y) * W + r.left, 1, r.width, stdout);
			for (unsigned y = 0; y < r.height / 2; y++)
				fwrite(p + W * H + (r.top / 2 + y) * W + r.left, 1, r.width, stdout);
		}
	}
	if (v.flags & V4L2_BUF_FLAG_LAST)
		return 1;
	queue(CAP, v.index, 0, 0);
	return 0;
}

static int event(void)
{
	struct v4l2_event e;

	if (io(VIDIOC_DQEVENT, &e, "DQEVENT"))
		return 0;
	return e.type;
}

/* end of the access unit that starts at p */
static size_t unit(const unsigned char *d, size_t p, size_t n)
{
	int slice = 0;
	size_t i, z;

	for (i = p; i + 4 < n; i++) {
		if (d[i] || d[i + 1] || d[i + 2] != 1)
			continue;
		int t = d[i + 3] & 31, first = d[i + 4] & 0x80;

		if (slice && ((t >= 6 && t <= 9) || ((t == 1 || t == 5 || t == 2) && first))) {
			z = i;
			while (z > p && !d[z - 1])
				z--;
			return z > p ? z : i;
		}
		if (t == 1 || t == 5 || t == 2)
			slice = 1;
		i += 3;
	}
	return n;
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(int ac, char **av)
{
	const char *dev = NULL; char name[32]; int low = 0, seek = 0, fuzz = 0, a, t, size = 0;

	while ((a = getopt(ac, av, "d:ls:zr:qt")) > 0)
		switch (a) {
		case 'd': dev = optarg; break;
		case 'l': low = 1; break;
		case 's': seek = atoi(optarg); break;
		case 'z': fuzz = 1; break;
		case 'r': srand(atoi(optarg)); break;
		case 'q': quiet = 1; break;
		case 't': delays = 1; break;
		}
	FILE *f = fopen(av[optind], "rb"); fseek(f, 0, SEEK_END); size_t n = ftell(f), pos = 0; rewind(f);
	unsigned char *d = malloc(n); if (fread(d, 1, n, f) != n) return 1;
	for (int i = 0; i < 16 && !dev; i++) {
		struct v4l2_capability k = { 0 };
		snprintf(name, sizeof(name), "/dev/video%d", i);
		if ((fd = open(name, O_RDWR | O_NONBLOCK)) < 0) continue;
		ioctl(fd, VIDIOC_QUERYCAP, &k); close(fd);
		if (!strcmp((char *)k.driver, "mt6739-vdec")) dev = name;
	}
	if (!dev || (fd = open(dev, O_RDWR | O_NONBLOCK)) < 0) { perror("device"); return 1; }
	for (size_t p = 0; p < n; ) { size_t e = unit(d, p, n); if ((int)(e - p) > size) size = e - p; p = e; }
	struct v4l2_format of = { .type = OUT }; of.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_H264; of.fmt.pix_mp.num_planes = 1; of.fmt.pix_mp.plane_fmt[0].sizeimage = size;
	io(VIDIOC_S_FMT, &of, "S_FMT");
	struct v4l2_event_subscription s = { .type = V4L2_EVENT_SOURCE_CHANGE }; io(VIDIOC_SUBSCRIBE_EVENT, &s, "SUBSCRIBE");
	s.type = V4L2_EVENT_EOS; io(VIDIOC_SUBSCRIBE_EVENT, &s, "SUBSCRIBE");
	if (low) {
		struct v4l2_control k = { V4L2_CID_MPEG_VIDEO_DEC_DISPLAY_DELAY_ENABLE, 1 }; io(VIDIOC_S_CTRL, &k, "delay enable");
		k = (struct v4l2_control) { V4L2_CID_MPEG_VIDEO_DEC_DISPLAY_DELAY, 0 }; io(VIDIOC_S_CTRL, &k, "delay");
	}
	no = buffers(OUT, low || delays ? 1 : 4, o); t = OUT; io(VIDIOC_STREAMON, &t, "STREAMON output");
	double start = now(); int stop = 0, idle = 0, change = 0;
	for (;;) {
		for (int i = 0; i < no && pos < n; i++)
			if (!o[i].busy) {
				size_t e = unit(d, pos, n);
				memcpy(o[i].p, d + pos, e - pos);
				if (fuzz && !(rand() % 3))
					for (int k = rand() % 6 + 1; k; k--)
						if (e - pos > 40)
							o[i].p[(rand() % 4 ? 30 : 5) + rand() % (e - pos - 35)] = rand();
				queue(OUT, i, e - pos, ++sent);
				pos = e;
				if (seek && sent == seek) {
					int fr = frames;
					t = OUT; io(VIDIOC_STREAMOFF, &t, "STREAMOFF"); io(VIDIOC_STREAMON, &t, "STREAMON");
					errno = 0;
					while (!output() && errno != EAGAIN && c[0].p) errno = 0;
					fprintf(stderr, "seek after %d units, %d frames\n", seek, fr);
					for (int k = 0; k < no; k++) o[k].busy = 0;
					pos = 0; frames = 0; seek = 0; if (!quiet) { fflush(stdout); if (ftruncate(1, 0)) {} lseek(1, 0, SEEK_SET); }
				}
			}
		if (pos >= n && !stop) {
			struct v4l2_decoder_cmd k = { .cmd = V4L2_DEC_CMD_STOP };
			io(VIDIOC_DECODER_CMD, &k, "STOP"); stop = 1;
		}
		struct pollfd p = { .fd = fd, .events = POLLIN | POLLPRI | (pos < n ? POLLOUT : 0) };
		if (poll(&p, 1, 1500) == 0 && idle++ > 1) { fprintf(stderr, "STUCK: sent %ld, frames %d\n", sent, frames); return 2; }
		if (p.revents & POLLPRI) {
			int e = event();
			if (e == V4L2_EVENT_SOURCE_CHANGE) {
				if (!nc) capture_setup(); else change = 1;
			}
		}
		if (p.revents & (POLLOUT | POLLERR)) {
			struct v4l2_plane pl; struct v4l2_buffer v;
			for (;;) {
				v = (struct v4l2_buffer) { .type = OUT, .memory = V4L2_MEMORY_MMAP, .length = 1, .m.planes = &pl };
				if (io(VIDIOC_DQBUF, &v, "DQBUF output")) break;
				o[v.index].busy = 0;
			}
		}
		if (p.revents & POLLIN && output()) {
			if (change) { change = 0; capture_setup(); continue; }
			break;
		}
		if (p.revents & POLLIN) idle = 0;
	}
	double e = now() - start; struct rusage u; getrusage(RUSAGE_SELF, &u);
	fprintf(stderr, "%s%d frames, %d errors, %d formats, max delay %d, %.2f s, %.1f fps\n", delays ? "\n" : "", frames, errors, changes, maxdelay, e, frames / e);
	return 0;
}
