/* fieldwatch.c (from the MBAACC port, mbaacc-decomp port/tools/fieldwatch.c, 638149b1d; Pinedra's driver/tools/framepace.c
 * cut down for a whole game run): what the screen really took.
 * Build: mister/build-arm.sh's image, arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a9 -o fieldwatch mister/fieldwatch.c.
 * Run beside the game on CPU1 (taskset 2); mister/fieldstats.py reads its output with the game's TH07_FRAMELOG.
 * Polls the Pinedra core's control block from /dev/mem:
 * R abs_us refresh screen base frames   a refresh of the screen the vertical sync follows began, the framebuffer it took
 *                                       (0x2008 [63:32]) and the core's count of finished frames read in the same poll (0x08)
 * F abs_us frames clocks                the core's count of finished frames changed
 * S abs_us end_us                       an injected stall: the game (PID) stopped (SIGSTOP) from abs_us to end_us
 * abs_us is CLOCK_MONOTONIC (the driver's PND_FRAMELOG t_s clock). fieldwatch SECONDS POLL_US OUT [PID STALLS]; ends at
 * SIGTERM too. STALLS (fieldstats.py's break test): "FIRST_S:EVERY_S:MS/MS/..": the
 * game stopped for each MS in turn, the first FIRST_S seconds after the start, then every EVERY_S seconds. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#define CTRL 0x31000000u
#define MAXEV (1u << 18)
typedef struct { uint64_t t; char kind; uint32_t a, b, c, d; } event;
static event ev[MAXEV];
static unsigned nev;
static volatile sig_atomic_t stop;
static void on_term(int s) { (void)s; stop = 1; }
static uint64_t now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
int main(int argc, char **argv)
{
    double secs = argc > 1 ? atof(argv[1]) : 10.0;
    long poll = argc > 2 ? atol(argv[2]) : 1000;
    FILE *out = argc > 3 ? fopen(argv[3], "w") : stdout;
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    if (fd < 0 || !out) { perror("fieldwatch"); return 1; }
    volatile uint32_t *c = mmap(0, 0x3000, PROT_READ, MAP_SHARED, fd, CTRL);
    if (c == MAP_FAILED) { perror("mmap"); return 1; }
    if (c[0x10 / 4] != 0x52444E50u) { fprintf(stderr, "fieldwatch: no Pinedra core\n"); return 1; }
    struct sched_param sp = { .sched_priority = 50 };
    if (sched_setscheduler(0, SCHED_FIFO, &sp) != 0 || mlockall(MCL_CURRENT | MCL_FUTURE) != 0)
        perror("fieldwatch: SCHED_FIFO");
    signal(SIGTERM, on_term);
    int pid = argc > 4 ? atoi(argv[4]) : 0;
    double st_first = 0, st_every = 0; long st_ms[64]; int st_n = 0, st_i = 0, stopped = 0; uint64_t stop_t0 = 0, stop_end = 0;
    if (pid > 0 && argc > 5) {
        char *q = argv[5];
        st_first = strtod(q, &q); if (*q == ':') q++;
        st_every = strtod(q, &q); if (*q == ':') q++;
        while (*q && st_n < 64) { st_ms[st_n++] = strtol(q, &q, 10); if (*q == '/' || *q == ',') q++; else break; }
    }
    uint32_t refresh = c[0x2008 / 4], frames = c[0x08 / 4];
    struct timespec dt = { 0, poll * 1000 };
    uint64_t t0 = now_us(), t, slip = 0, polls = 0, over = 0;
    while (!stop && (t = now_us()) - t0 < (uint64_t)(secs * 1e6)) {
        uint32_t r = c[0x2008 / 4], f = c[0x08 / 4];
        if (r != refresh) {
            uint32_t base = c[0x200C / 4], r2;
            while ((r2 = c[0x2008 / 4]) != r)
                r = r2, base = c[0x200C / 4];
            if (nev < MAXEV) ev[nev++] = (event){ t, 'R', r & 0xFFFF, r >> 16 & 1, base, c[0x08 / 4] };
            refresh = r;
        }
        if (f != frames) {
            if (nev < MAXEV) ev[nev++] = (event){ t, 'F', f, c[0x0C / 4], 0, 0 };
            frames = f;
        }
        if (stopped && t >= stop_end) {             /* the injected stall ends: polls go on through it */
            kill(pid, SIGCONT);
            if (nev < MAXEV) ev[nev++] = (event){ stop_t0, 'S', (uint32_t)(now_us() - stop_t0), 0, 0, 0 };
            stopped = 0;
        } else if (!stopped && st_n && t - t0 >= (uint64_t)((st_first + st_every * st_i) * 1e6)) {
            stop_t0 = now_us();
            stop_end = stop_t0 + (uint64_t)st_ms[st_i % st_n] * 1000u;
            stopped = kill(pid, SIGSTOP) == 0;
            st_i++;
        }
        nanosleep(&dt, NULL);
        uint64_t late = now_us() - t - (uint64_t)poll;
        polls++;
        if (late > 3000) over++;
        if (late > slip) slip = late;
    }
    if (stopped)
        kill(pid, SIGCONT);
    fprintf(out, "# poll %ld us, %llu polls, longest oversleep %llu us, %llu over 3 ms, %u events\n", poll,
            (unsigned long long)polls, (unsigned long long)slip, (unsigned long long)over, nev);
    for (unsigned i = 0; i < nev; i++)
        if (ev[i].kind == 'R')
            fprintf(out, "R %llu %u %u %08x %u\n", (unsigned long long)ev[i].t, ev[i].a, ev[i].b, ev[i].c, ev[i].d);
        else if (ev[i].kind == 'S')
            fprintf(out, "S %llu %llu\n", (unsigned long long)ev[i].t, (unsigned long long)(ev[i].t + ev[i].a));
        else
            fprintf(out, "F %llu %u %u\n", (unsigned long long)ev[i].t, ev[i].a, ev[i].b);
    fclose(out);
    return 0;
}
