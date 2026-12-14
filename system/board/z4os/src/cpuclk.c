/*
 * cpuclk —— 用 PMU 硬件周期计数器测 CPU 真实频率（2026-12-14 重写）
 *
 * 背景：
 *   旧版 cpuclk 用「固定次数 add 循环的耗时」估频率，把 adds/秒 直接当 GHz。
 *   但循环每轮有 6 条指令 + 访存，按 1 add/cycle 换算 → 读数约为实际频率的 1/4。
 *   结果：健康 2016MHz 读成 ~0.5GHz，让人误以为 CPU 降频。
 *   现改为 perf_event_open(PERF_COUNT_HW_CPU_CYCLES) 直接数周期 / 挂钟时间。
 *
 * 用法：cpuclk [毫秒]      默认 300ms
 * 输出：cpuclk: cycles=... wall=...s -> 实测 XXXX MHz
 *
 * 需要 root（perf_event_paranoid 通常允许 root）。
 * 注意：线程被抢占时（系统繁忙）读数会偏低 —— 校验时要留余量。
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
        fprintf(stderr, "cpuclk: perf_event_open 失败: %s\n", strerror(errno));
        return 2;
    }
    if (ioctl(fd, PERF_EVENT_IOC_RESET, 0) < 0 ||
        ioctl(fd, PERF_EVENT_IOC_ENABLE, 0) < 0) {
        fprintf(stderr, "cpuclk: ioctl 失败: %s\n", strerror(errno));
        close(fd);
        return 2;
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned long long target = (unsigned long long)ms * 1000000ULL;
    for (;;) {
        for (volatile int i = 0; i < 2000; i++) ;
        clock_gettime(CLOCK_MONOTONIC, &t1);
        unsigned long long d = (unsigned long long)(t1.tv_sec - t0.tv_sec) * 1000000000ULL
                             + (unsigned long long)(t1.tv_nsec - t0.tv_nsec);
        if (d >= target) break;
    }

    ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
    unsigned long long cycles = 0;
    if (read(fd, &cycles, sizeof(cycles)) != sizeof(cycles)) {
        fprintf(stderr, "cpuclk: 读取计数器失败\n");
        close(fd);
        return 2;
    }
    close(fd);

    double wall = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
    double mhz = (double)cycles / wall / 1e6;
    printf("cpuclk: cycles=%llu wall=%.3fs -> 实测 %.0f MHz\n", cycles, wall, mhz);
    return 0;
}
