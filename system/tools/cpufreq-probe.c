/*
 * cpufreq-probe —— 用 PMU 硬件周期计数器测 CPU 真实频率
 *
 * 背景：RK3562 上 cpufreq/SCMI 报告的频率可能与硬件实际不符
 *      （2026-12-06 整机劣化：报告 2016/2208，实际约 480MHz）。
 *      这里用 perf_event_open(PERF_COUNT_HW_CPU_CYCLES) 直接数周期，
 *      配合 CLOCK_MONOTONIC 算真实 MHz。
 *
 * 用法：cpufreq-probe [毫秒]     默认 300ms
 * 输出：cycles=... wall=... ms -> 实测 XXXX MHz
 * 需要 root（perf_event_paranoid 通常允许 root）。
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>

static int perf_open_cycles(void)
{
    struct perf_event_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.type = PERF_TYPE_HARDWARE;
    attr.size = sizeof(attr);
    attr.config = PERF_COUNT_HW_CPU_CYCLES;
    attr.disabled = 1;
    attr.exclude_kernel = 0;
    attr.exclude_hv = 1;
    return (int)syscall(__NR_perf_event_open, &attr, 0, -1, -1, 0);
}

int main(int argc, char **argv)
{
    int ms = (argc > 1) ? atoi(argv[1]) : 300;
    if (ms < 20) ms = 20;
    if (ms > 5000) ms = 5000;

    int fd = perf_open_cycles();
    if (fd < 0) {
        fprintf(stderr, "perf_event_open 失败: %s\n", strerror(errno));
        return 2;
    }
    if (ioctl(fd, PERF_EVENT_IOC_RESET, 0) < 0 ||
        ioctl(fd, PERF_EVENT_IOC_ENABLE, 0) < 0) {
        fprintf(stderr, "ioctl 失败: %s\n", strerror(errno));
        close(fd);
        return 2;
    }

    /* 忙等 ms 毫秒（避免被调度出去，测量更准） */
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned long long target = (unsigned long long)ms * 1000000ULL;
    for (;;) {
        /* 做点有用的工作，同时保证不被完全优化掉 */
        for (volatile int i = 0; i < 2000; i++) ;
        clock_gettime(CLOCK_MONOTONIC, &t1);
        unsigned long long d = (unsigned long long)(t1.tv_sec - t0.tv_sec) * 1000000000ULL
                             + (unsigned long long)(t1.tv_nsec - t0.tv_nsec);
        if (d >= target) break;
    }

    ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
    unsigned long long cycles = 0;
    if (read(fd, &cycles, sizeof(cycles)) != sizeof(cycles)) {
        fprintf(stderr, "读取计数器失败\n");
        close(fd);
        return 2;
    }
    close(fd);

    double wall = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
    double mhz = (double)cycles / wall / 1e6;
    printf("cycles=%llu wall=%.3fms -> 实测 %.0f MHz（cpufreq 报告 %s）\n",
           cycles, wall * 1000.0, mhz,
           (access("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", R_OK) == 0) ?
               "见 scaling_cur_freq" : "?");
    return 0;
}
