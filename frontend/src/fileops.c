/* fileops —— 文件管理器的文件系统操作（只用于 ROM 卡） */
#include "z4os.h"

atomic_int fops_cancel;   /* 1 = 请求取消复制（C11 原子：主线程/UI 写，复制线程读） */

int fops_isdir(const char *path)
{
    struct stat st;
    return (path && lstat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? 1 : 0;
}


int fops_mkdir(const char *path)
{
    if (!path || !path[0]) { errno = EINVAL; return -1; }
    if (mkdir(path, 0775) == 0) return 0;
    return -1;
}


static int del_rec(const char *path, int depth)
{
    if (depth > 32) { errno = ELOOP; return -1; }
    struct stat st;
    if (lstat(path, &st) != 0) return -1;
    if (!S_ISDIR(st.st_mode)) return unlink(path);

    DIR *d = opendir(path);
    if (!d) return -1;
    struct dirent *e;
    int rc = 0;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char sub[1024];
        snprintf(sub, sizeof(sub), "%s/%s", path, e->d_name);
        if (del_rec(sub, depth + 1) != 0) rc = -1;   /* 尽量删完 */
    }
    closedir(d);
    if (rc == 0 && rmdir(path) != 0) rc = -1;
    return rc;
}


int fops_delete(const char *path)
{
    if (!path || !path[0]) { errno = EINVAL; return -1; }
    return del_rec(path, 0);
}


int fops_rename(const char *from, const char *to)
{
    if (!from || !to) { errno = EINVAL; return -1; }
    return rename(from, to);
}


static unsigned long long total_size(const char *path, int depth)
{
    if (depth > 32) return 0;
    struct stat st;
    if (lstat(path, &st) != 0) return 0;
    if (!S_ISDIR(st.st_mode)) return (unsigned long long)st.st_size;
    DIR *d = opendir(path);
    if (!d) return 0;
    unsigned long long sum = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char sub[1024];
        snprintf(sub, sizeof(sub), "%s/%s", path, e->d_name);
        sum += total_size(sub, depth + 1);
    }
    closedir(d);
    return sum;
}


static int copy_file_p(const char *src, const char *dst, FopsProg cb, void *ud,
                       unsigned long long *done, unsigned long long total, const char *disp)
{
    int in = open(src, O_RDONLY);
    if (in < 0) return -1;
    struct stat st;
    if (fstat(in, &st) != 0) { close(in); return -1; }
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, st.st_mode & 0777);
    if (out < 0) { close(in); return -1; }

    static unsigned char buf[256 * 1024];
    int rc = 0;
    for (;;) {
        if (fops_cancel) { rc = -2; break; }
        ssize_t n = read(in, buf, sizeof(buf));
        if (n == 0) break;
        if (n < 0) { rc = -1; break; }
        ssize_t off = 0;
        while (off < n) {
            ssize_t w = write(out, buf + off, (size_t)(n - off));
            if (w <= 0) { rc = -1; break; }
            off += w;
        }
        if (rc != 0) break;
        *done += (unsigned long long)n;
        if (cb) cb(disp, *done, total, ud);
    }
    close(in);
    if (close(out) != 0) rc = -1;
    return rc;
}


static int copy_file(const char *src, const char *dst)
{
    unsigned long long done = 0;
    return copy_file_p(src, dst, NULL, NULL, &done, 1, src);
}


static int copy_rec(const char *src, const char *dst, int depth)
{
    if (depth > 32) { errno = ELOOP; return -1; }
    struct stat st;
    if (lstat(src, &st) != 0) return -1;
    if (!S_ISDIR(st.st_mode)) return copy_file(src, dst);

    if (mkdir(dst, 0775) != 0 && errno != EEXIST) return -1;
    DIR *d = opendir(src);
    if (!d) return -1;
    struct dirent *e;
    int rc = 0;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char s[1024], t[1024];
        snprintf(s, sizeof(s), "%s/%s", src, e->d_name);
        snprintf(t, sizeof(t), "%s/%s", dst, e->d_name);
        if (copy_rec(s, t, depth + 1) != 0) { rc = -1; break; }
    }
    closedir(d);
    return rc;
}


static int copy_rec_p(const char *src, const char *dst, int depth, FopsProg cb, void *ud,
                      unsigned long long *done, unsigned long long total, const char *disp)
{
    if (depth > 32) { errno = ELOOP; return -1; }
    if (fops_cancel) return -2;
    struct stat st;
    if (lstat(src, &st) != 0) return -1;
    if (!S_ISDIR(st.st_mode)) return copy_file_p(src, dst, cb, ud, done, total, disp);

    if (mkdir(dst, 0775) != 0 && errno != EEXIST) return -1;
    DIR *d = opendir(src);
    if (!d) return -1;
    struct dirent *e;
    int rc = 0;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char s[1024], t[1024], disp2[1024];
        snprintf(s, sizeof(s), "%s/%s", src, e->d_name);
        snprintf(t, sizeof(t), "%s/%s", dst, e->d_name);
        snprintf(disp2, sizeof(disp2), "%s/%s", disp, e->d_name);
        if (copy_rec_p(s, t, depth + 1, cb, ud, done, total, disp2) != 0) { rc = -1; break; }
    }
    closedir(d);
    return rc;
}


int fops_copy(const char *src, const char *dst)
{
    if (!src || !dst) { errno = EINVAL; return -1; }
    return copy_rec(src, dst, 0);
}


int fops_copy_p(const char *src, const char *dst, FopsProg cb, void *ud)
{
    if (!src || !dst) { errno = EINVAL; return -1; }
    unsigned long long total = total_size(src, 0);
    unsigned long long done = 0;
    const char *disp = src;
    if (cb) cb(disp, 0, total ? total : 1, ud);
    int rc = copy_rec_p(src, dst, 0, cb, ud, &done, total ? total : 1, disp);
    if (cb) cb(disp, done, total ? total : 1, ud);
    return rc;
}


int fops_move(const char *src, const char *dst)
{
    return fops_move_p(src, dst, NULL, NULL);
}


int fops_move_p(const char *src, const char *dst, FopsProg cb, void *ud)
{
    if (!src || !dst) { errno = EINVAL; return -1; }
    if (rename(src, dst) == 0) return 0;
    if (errno != EXDEV) return -1;
    if (fops_copy_p(src, dst, cb, ud) != 0) return -1;
    return fops_delete(src);
}
