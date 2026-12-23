/* z4os-gamma-wl ?? ? sway(Wayland) ?? wlr-gamma-control ???? gamma
 * ??: z4os-gamma-wl R G B      (??? 50..150??????????)
 * ??: gamma control ????/????????????? gamma ? ?????
 */
#define _GNU_SOURCE
#include <wayland-client.h>
#include "wlr-gamma-control-unstable-v1-client-protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <math.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <signal.h>

#define MAX_OUT 8
struct out_t {
    struct wl_output *output;
    struct zwlr_gamma_control_v1 *gc;
    uint32_t size;
};
static struct out_t outs[MAX_OUT];
static int nouts = 0;
static struct zwlr_gamma_control_manager_v1 *manager;

static void out_geometry(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sub, const char *make, const char *model, int32_t trans) { (void)d;(void)o;(void)x;(void)y;(void)pw;(void)ph;(void)sub;(void)make;(void)model;(void)trans; }
static void out_mode(void *d, struct wl_output *o, uint32_t f, int32_t w, int32_t h, int32_t r) { (void)d;(void)o;(void)f;(void)w;(void)h;(void)r; }
static void out_done(void *d, struct wl_output *o) { (void)d;(void)o; }
static void out_scale(void *d, struct wl_output *o, int32_t s) { (void)d;(void)o;(void)s; }
static void out_name(void *d, struct wl_output *o, const char *n) { (void)d;(void)o;(void)n; }
static void out_desc(void *d, struct wl_output *o, const char *s) { (void)d;(void)o;(void)s; }
static const struct wl_output_listener out_listener = {
    .geometry = out_geometry, .mode = out_mode, .done = out_done,
    .scale = out_scale, .name = out_name, .description = out_desc,
};

static void reg_global(void *data, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver)
{
    (void)data;
    if (!strcmp(iface, "zwlr_gamma_control_manager_v1")) {
        manager = wl_registry_bind(reg, name, &zwlr_gamma_control_manager_v1_interface, 1);
    } else if (!strcmp(iface, wl_output_interface.name) && nouts < MAX_OUT) {
        struct wl_output *o = wl_registry_bind(reg, name, &wl_output_interface, ver < 4 ? ver : 4);
        wl_output_add_listener(o, &out_listener, NULL);
        outs[nouts].output = o;
        outs[nouts].size = 0;
        nouts++;
    }
}
static void reg_remove(void *data, struct wl_registry *reg, uint32_t name) { (void)data;(void)reg;(void)name; }
static const struct wl_registry_listener reg_listener = { .global = reg_global, .global_remove = reg_remove };

static void gc_gamma_size(void *data, struct zwlr_gamma_control_v1 *gc, uint32_t size)
{
    struct out_t *e = data;
    e->gc = gc;
    e->size = size;
}
static void gc_failed(void *data, struct zwlr_gamma_control_v1 *gc)
{
    struct out_t *e = data;
    (void)gc;
    e->size = 0;
    fprintf(stderr, "z4os-gamma-wl: gamma control failed\n");
}
static const struct zwlr_gamma_control_v1_listener gc_listener = { .gamma_size = gc_gamma_size, .failed = gc_failed };

static int apply_one(struct out_t *e, int R, int G, int B)
{
    uint32_t n = e->size;
    if (n < 2 || !e->gc) return -1;
    size_t bytes = (size_t)n * 3 * sizeof(uint16_t);
    int fd = memfd_create("z4os-gamma", MFD_CLOEXEC);
    if (fd < 0) return -1;
    if (ftruncate(fd, (off_t)bytes) < 0) { close(fd); return -1; }
    uint16_t *t = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (t == MAP_FAILED) { close(fd); return -1; }
    int gains[3] = { R, G, B };
    for (uint32_t i = 0; i < n; i++) {
        double x = (double)i / (double)(n - 1);
        for (int c = 0; c < 3; c++) {
            double gamma = 100.0 / (double)gains[c];
            if (gamma < 0.3) gamma = 0.3;
            if (gamma > 3.0) gamma = 3.0;
            double y = pow(x, gamma) * 65535.0;
            if (y < 0) y = 0;
            if (y > 65535.0) y = 65535.0;
            t[i + (uint32_t)c * n] = (uint16_t)(y + 0.5);
        }
    }
    munmap(t, bytes);
    zwlr_gamma_control_v1_set_gamma(e->gc, fd);
    close(fd);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "??: %s R G B\n", argv[0]); return 2; }
    int R = atoi(argv[1]), G = atoi(argv[2]), B = atoi(argv[3]);
    struct wl_display *dpy = wl_display_connect(NULL);
    if (!dpy) { fprintf(stderr, "z4os-gamma-wl: wl_display_connect ??: %s\n", strerror(errno)); return 1; }
    struct wl_registry *reg = wl_display_get_registry(dpy);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(dpy);
    if (!manager) { fprintf(stderr, "z4os-gamma-wl: ?? zwlr_gamma_control_manager_v1\n"); return 1; }
    for (int i = 0; i < nouts; i++) {
        outs[i].gc = zwlr_gamma_control_manager_v1_get_gamma_control(manager, outs[i].output);
        zwlr_gamma_control_v1_add_listener(outs[i].gc, &gc_listener, &outs[i]);
    }
    wl_display_roundtrip(dpy);
    int ok = 0;
    for (int i = 0; i < nouts; i++) {
        if (outs[i].size >= 2 && apply_one(&outs[i], R, G, B) == 0) ok++;
    }
    wl_display_roundtrip(dpy);
    if (!ok) { fprintf(stderr, "z4os-gamma-wl: ????? gamma ??\n"); return 1; }
    /* ???gamma control ?????gamma ??? */
    while (wl_display_dispatch(dpy) >= 0) { }
    return 0;
}