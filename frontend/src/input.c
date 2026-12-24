/* input —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "osd_client.h"

/* 输入设备状态（原 app.c 全局 → input.c 私有）：
 * pad/power/volume 的 evdev fd、原始按键/摇杆状态、电源长按起点、音量 OSD 截止时间。
 * 其他模块通过 proto_sys.h 的 input_* API 访问（poll、inputtest、OSD、debug）。 */
static int pad_fd = -1;
static int pwr_fd = -1;
static int  pad_raw[KEY_MAX + 1];      /* 原始按键状态（按键测试页用） */
static int  pad_ax[4];                 /* ABS_X/Y/RX/RY */
static Uint32 pwr_down_at;
static Uint32 vol_osd_until;
static int g_osd_global;   /* 统一 OSD 守护可用（v0.3.6；sway） */

static int h_code, h_dx, h_dy, h_count;
static Uint32 h_start, h_next;

static int dpad_dir(int code, int *dx, int *dy)
{
    *dx = 0; *dy = 0;
    if (code == 103 || code == 544) *dy = -1;
    else if (code == 108 || code == 545) *dy = 1;
    else if (code == 105 || code == 546) *dx = -1;
    else if (code == 106 || code == 547) *dx = 1;
    else return 0;
    return 1;
}


void pad_repeat_tick(void)
{
    if (!h_code) return;
    if (ui_pages_state()->cardinit_open) return;   /* modal 期间不连发：方向键只切一次选择 */
    Uint32 now = SDL_GetTicks();
    if ((Sint32)(now - h_next) < 0) return;
    (void)h_start;
    Uint32 interval = 180;              /* 2026-12-15: 110/70 太快，改恒定 180ms */
    h_next = now + interval;
    h_count++;
    if (nav(h_dx, h_dy)) sfx_move_play();
    last_input = now;
}


void pad_open(void)
{
    if (pad_fd < 0) pad_fd = open(P.gamepad, O_RDONLY | O_NONBLOCK);
}


void pad_read(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    WifiState *z4s_wifi = wifi_ctx();
    if (pad_fd < 0) return;
    struct input_event ev[64];
    ssize_t n;
    while ((n = read(pad_fd, ev, sizeof(ev))) > 0) {
        int cnt = (int)(n / sizeof(ev[0]));
        for (int i = 0; i < cnt; i++) {
            /* 原始状态记录（按键测试页） */
            if (ev[i].type == EV_KEY && ev[i].code <= KEY_MAX) {
                pad_raw[ev[i].code] = ev[i].value;
                if (z4s_ui->input_test_open) { dirty = 1; page_dirty = 1; }
            } else if (ev[i].type == EV_ABS && z4s_ui->input_test_open) {
                if (ev[i].code == ABS_X) pad_ax[0] = ev[i].value;
                else if (ev[i].code == ABS_Y) pad_ax[1] = ev[i].value;
                else if (ev[i].code == ABS_RX) pad_ax[2] = ev[i].value;
                else if (ev[i].code == ABS_RY) pad_ax[3] = ev[i].value;
                dirty = 1; page_dirty = 1;
            }
            /* 按键测试页：独享输入（不驱动前端），只响应 SELECT+START 退出 */
            if (z4s_ui->input_test_open) {
                if (pad_raw[314] && pad_raw[315]) {
                    z4s_ui->input_test_open = 0;
                    dirty = 1; page_dirty = 1;
                }
                continue;
            }
            if (ev[i].type == EV_KEY && ev[i].value == 0 && ev[i].code == h_code) {
                /* 松手：若还有别的方向键按着，切换到它继续连发 */
                int nc = 0, nx = 0, ny = 0;
                for (int k = 0; k < 8 && !nc; k++) {
                    static const int codes[8] = { 103, 108, 105, 106, 544, 545, 546, 547 };
                    if (codes[k] != h_code && codes[k] <= KEY_MAX && pad_raw[codes[k]] == 1 &&
                        dpad_dir(codes[k], &nx, &ny)) nc = codes[k];
                }
                if (nc) h_code = nc, h_dx = nx, h_dy = ny;
                else h_code = 0;
                continue;
            }
            if (ev[i].type != EV_KEY || ev[i].value != 1) continue;
            if (z4s_ui->power_open) {
                int pc = ev[i].code;
                if (!(pc == 304 || pc == 305 || pc == 103 || pc == 108 || pc == 105 || pc == 106 ||
                      pc == 544 || pc == 545 || pc == 546 || pc == 547)) continue;
            }
            /* 新 TF 卡确认框是真正 modal：只放行 A(305)/B(304) 与方向键（走受守卫的 activate/go_back/nav）；
             * 其余硬件快捷键（X=307/Y=308/L1=310/R1=311/L2=312/R2=313/GUIDE=314/SELECT=315 等）
             * 一律忽略，避免弹框期间改收藏/开搜索/切页/切 overlay（2026-12-24 仓库 review 发现）。 */
            if (z4s_ui->cardinit_open) {
                int cc = ev[i].code;
                int adir = (cc == 103 || cc == 108 || cc == 105 || cc == 106 ||
                            cc == 544 || cc == 545 || cc == 546 || cc == 547);
                if (cc != 305 && cc != 304 && !adir) continue;
            }
            last_input = SDL_GetTicks();
            if (!z4s_ui->cardinit_open) {
                int ddx = 0, ddy = 0;
                if (dpad_dir(ev[i].code, &ddx, &ddy)) {
                    h_code = ev[i].code; h_dx = ddx; h_dy = ddy;
                    h_start = last_input; h_next = last_input + 400; h_count = 0;
                }
            }
            switch (ev[i].code) {
            case 305: activate(); sfx_ok_play(); break;     /* 物理 A */
            case 304: go_back(); sfx_back_play(); break;    /* 物理 B */
            case 307:
                if (z4s_osk->open) { z4s_osk->layer = !z4s_osk->layer; dirty = 1; break; }
                if (z4s_ui->files_open) { files_menu_key(); break; }
                if (z4s_core->core_open) {
                    z4s_core->core_view = !z4s_core->core_view;
                    coreopts_visible();
                    z4s_core->core_sel = 0; z4s_core->core_top = 0;
                    toast_set(z4s_core->core_view ? ui_tr("核心设置（全部核心选项）") : ui_tr("通用设置"));
                    dirty = 1; page_dirty = 1;
                    break;
                }
                fav_toggle_focused();
                break;
            case 308:
                if (z4s_core->core_open) { coreopts_reset(); break; }
                if (z4s_osk->open && z4s_osk->purpose == 1) {      /* Wi-Fi 密码：Y = 完成 */
                    wifi_connect(z4s_wifi->wifi_pending, z4s_osk->text);
                    z4s_osk->open = 0; z4s_osk->purpose = 0;
                    dirty = 1; page_dirty = 1;
                    break;
                }
                if (z4s_osk->open) { z4s_osk->open = 0; z4s_osk->purpose = 0; dirty = 1; page_dirty = 1; }
                else if (z4s_ui->files_open) { files_new_folder(); }
                else { search_open_osk(); }
                break;
            case 310: if (z4s_osk->open) break; if (z4s_ui->viewer_open) { viewer_page(-1); sfx_move_play(); break; } if (z4s_ui->files_open) { files_root_step(-1); sfx_move_play(); break; } z4s_nav->tab = (z4s_nav->tab + NTABS - 1) % NTABS; tab_focus_sync(); sfx_move_play(); dirty = 1; break;  /* L1 循环 */
            case 311: if (z4s_osk->open) break; if (z4s_ui->viewer_open) { viewer_page(1); sfx_move_play(); break; } if (z4s_ui->files_open) { files_root_step(1); sfx_move_play(); break; } z4s_nav->tab = (z4s_nav->tab + 1) % NTABS; tab_focus_sync(); sfx_move_play(); dirty = 1; break;          /* R1 循环 */
            case 312: if (z4s_nav->tab == 1) jump_chips(); break;
            case 313: if (z4s_nav->tab == 1) cycle_system(1); break;
            case 314: if (z4s_ui->files_open || z4s_ui->viewer_open) break; z4s_set->overlay = !z4s_set->overlay; if (z4s_set->overlay) { nav_cat_req_set(z4s_set->set_cat); z4s_wifi->net_state_t = 0; z4s_wifi->net_hold_until = 0; z4s_wifi->wifi_status_t = 0; page_dirty = 1; } dirty = 1; break;
            case 315:
                if (z4s_osk->open) { z4s_osk->open = 0; z4s_osk->purpose = 0; dirty = 1; page_dirty = 1; }
                break;
            case 103: case 544: if (nav(0, -1)) sfx_move_play(); break;
            case 108: case 545: if (nav(0, 1)) sfx_move_play(); break;
            case 105: case 546: if (nav(-1, 0)) sfx_move_play(); break;
            case 106: case 547: if (nav(1, 0)) sfx_move_play(); break;
            default: break;
            }
        }
    }
}


void power_open_dev(void)
{
    const char *dev = (P.power[0]) ? P.power : "/dev/input/event0";
    if (pwr_fd < 0) pwr_fd = open(dev, O_RDONLY | O_NONBLOCK);
}


void power_tick(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!pwr_down_at || z4s_ui->power_open) return;
    Uint32 now = SDL_GetTicks();
    if (now - pwr_down_at >= 1800) {
        z4s_ui->power_open = 1;
        z4s_ui->power_arm = -1;
        z4s_ui->want_power_cancel = 1;
        page_dirty = 1;
        dirty = 1;
        last_input = now;
    }
}


void power_read(void)
{
    if (pwr_fd < 0) return;
    struct input_event ev[32];
    ssize_t n;
    while ((n = read(pwr_fd, ev, sizeof(ev))) > 0) {
        int cnt = (int)(n / sizeof(ev[0]));
        for (int i = 0; i < cnt; i++) {
            if (ev[i].type != EV_KEY || ev[i].code != 116) continue;
            Uint32 now = SDL_GetTicks();
            if (ev[i].value == 1) {
                pwr_down_at = now;
            } else if (ev[i].value == 0) {
                if (pwr_down_at && now - pwr_down_at < 1500) toast_set(ui_tr("长按 2 秒打开电源菜单"));
                pwr_down_at = 0;
            }
        }
    }
}


/* 统一 OSD：确保全局 z4os-osd 守护在跑（sway 栈；KMS 回退时返回 0，保留内嵌 OSD）。 */
void osd_daemon_start(void)
{
    const char *st = getenv("Z4OS_STACK");
    if (!st || strcmp(st, "sway") != 0) { g_osd_global = 0; return; }
    g_osd_global = osd_ensure_daemon();
    if (g_osd_global) fprintf(stderr, "z4os-shell: 统一 OSD 守护就绪\n");
}

/* 音量键由全局 daemon（/apps/frontend/z4os-volkeyd）唯一处理并写 /data/config/volume；
 * 前端只观察文件变化：更新 set_volume、保存设置、弹 OSD（不再自己读音量键 evdev）。 */
void vol_read(void)
{
    SettingsState *z4s_set = settings_state();
    static int last_vol = -1;
    FILE *f = fopen("/data/config/volume", "r");
    if (!f) return;
    int v = -1;
    if (fscanf(f, "%d", &v) == 1 && v >= 0 && v <= 100) {
        if (last_vol < 0) last_vol = z4s_set->set_volume;
        if (v != last_vol) {
            last_vol = v;
            if (z4s_set->set_volume != v) {
                z4s_set->set_volume = v;
                settings_save();
                vol_osd_until = SDL_GetTicks() + 2000;
                dirty = 1;
                fprintf(stderr, "z4os-shell: 音量 -> %d%%（/data/config/volume）\n", v);
            }
        }
    }
    fclose(f);
}


void draw_volume_osd(void)
{
    SettingsState *z4s_set = settings_state();
    /* 统一 OSD：守护在 layer-shell 上画，UI 不再自绘；若 daemon 中途退出则动态回退内嵌 OSD（KMS 回退同样保留） */
    if (g_osd_global && osd_available()) return;
    if (!vol_osd_until || SDL_GetTicks() > vol_osd_until) return;
    int w = px(300), h = px(72);
    R p = { (P.w - w) / 2, P.h - px(150), w, h };
    shadow(p, px(18), px(8), 130);
    card(p, px(16), C_PANEL);
    char vb[32];
    snprintf(vb, sizeof(vb), "音量 %d%%", z4s_set->set_volume);
    text_cy(vb, p.x + px(20), p.y + px(24), 15, C_TXT);
    R tr = { p.x + px(20), p.y + px(44), p.w - px(40), px(8) };
    card(tr, px(4), C_CARD2);
    if (z4s_set->set_volume > 0) card((R){ tr.x, tr.y, tr.w * z4s_set->set_volume / 100, tr.h }, px(4), C_ACC);
}






/* ---- 归属 API（原 app.c / ui_inputtest / action 直接访问的全局 → input.c 封装） ---- */
int input_pad_ready(void) { return pad_fd >= 0; }

int input_pad_raw(int code)
{
    if (code < 0 || code > KEY_MAX) return 0;
    return pad_raw[code];
}

int input_pad_ax(int i)
{
    if (i < 0 || i > 3) return 0;
    return pad_ax[i];
}

void input_pad_reset(void)
{
    memset(pad_raw, 0, sizeof(pad_raw));
    memset(pad_ax, 0, sizeof(pad_ax));
}

/* 把本模块打开的 evdev fd 追加进 app.c 的 pollfd（最多 max 个），返回新的 npfd */
int input_pollfds(struct pollfd *pfds, int npfd, int max)
{
    if (!pfds) return npfd;
    if (pad_fd >= 0 && npfd < max) { pfds[npfd].fd = pad_fd; pfds[npfd].events = POLLIN; pfds[npfd].revents = 0; npfd++; }
    if (pwr_fd >= 0 && npfd < max) { pfds[npfd].fd = pwr_fd; pfds[npfd].events = POLLIN; pfds[npfd].revents = 0; npfd++; }
    return npfd;
}

void input_vol_osd_show(Uint32 ms) { vol_osd_until = SDL_GetTicks() + ms; }

/* 到点清除 OSD 截止时间并返回 1（调用方据此置 dirty 重绘）；未到点返回 0 */
int input_vol_osd_expired(void)
{
    if (vol_osd_until && SDL_GetTicks() >= vol_osd_until) { vol_osd_until = 0; return 1; }
    return 0;
}


/* 拉起全局音量键守护（独立模拟器 / 串流时前端与 z4run 都不在，由它接管）。
 * 守护自己用 pidfile 保证单实例；这里每次前端启动都可安全调用。 */
void vol_daemon_spawn(void)
{
    if (access("/apps/frontend/z4os-volkeyd", X_OK) != 0) return;
    char cmd[512];
    if (P.volume[0])
        snprintf(cmd, sizeof(cmd), "/apps/frontend/z4os-volkeyd '%s' >>/tmp/z4os-volkeyd.log 2>&1 &", P.volume);
    else
        snprintf(cmd, sizeof(cmd), "/apps/frontend/z4os-volkeyd >>/tmp/z4os-volkeyd.log 2>&1 &");
    if (system(cmd) != 0) { /* 忽略：守护不可用不影响前端自身音量键 */ }
}
