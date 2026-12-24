/* test_state_defaults.c —— 状态归属模块默认值/独立性检查（settings/ui_pages/core/library） */
#include "z4os.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    SettingsState *st = settings_state();
    CHECK(st != NULL && settings_state() == st);
    CHECK(st->overlay == 0);
    CHECK(st->setting_lock == 0 && st->setting_lock_idx == -1);
    CHECK(st->set_cat == 0);
    CHECK(st->set_brightness == 100 && st->set_volume == 78 && st->set_standby == 1);
    CHECK(st->set_cpu_mode == 0);
    CHECK(st->set_gamma_r == 100 && st->set_gamma_g == 100 && st->set_gamma_b == 100);
    CHECK(st->set_audio_out == 1 && st->set_rgb_mode == 0 && st->set_rgb_bright == 100 && st->set_sfx_style == 0);
    CHECK(st->setting_lock_rect.w == 0 && st->setting_lock_rect.h == 0);
    CHECK(strcmp(st->set_lang, "zh-CN") == 0);
    st->set_volume = 33; st->set_brightness = 55;
    CHECK(settings_state()->set_volume == 33 && settings_state()->set_brightness == 55);
    CHECK(settings_state()->set_gamma_r == 100);        /* 字段互不串扰 */

    UiPagesState *ps = ui_pages_state();
    CHECK(ps != NULL && ui_pages_state() == ps);
    CHECK(ps->about_open == 0 && ps->about_top == 0 && ps->about_n == -1);
    CHECK(ps->dirs_open == 0 && ps->dirs_top == 0 && ps->dirs_n == -1);
    CHECK(ps->sysinfo_open == 0 && ps->input_test_open == 0 && ps->files_open == 0 && ps->viewer_open == 0);
    CHECK(ps->emu_top == 0 && ps->soft_top == 0 && ps->rows_vis == 2);
    CHECK(ps->power_open == 0 && ps->power_arm == -1 && ps->want_power_cancel == 0);
    CHECK(ps->search_open == 0 && ps->search_str[0] == 0 && ps->nidx == 0);
    ps->about_open = 1; ps->about_top = 5; ps->files_open = 1;
    CHECK(ui_pages_state()->about_open == 1 && ui_pages_state()->about_top == 5);
    CHECK(ui_pages_state()->dirs_open == 0);

    CoreState *cs = core_state();
    CHECK(cs != NULL && core_state() == cs);
    CHECK(cs->ncopts == 0 && cs->n_copt_sys == -1 && cs->n_common == -1);
    CHECK(cs->core_open == 0 && cs->core_sel == 0 && cs->core_top == 0 && cs->core_lock == 0 && cs->core_view == 0);
    CHECK(cs->n_copt_vis == 0 && cs->core_sys[0] == 0);
    cs->core_open = 1; cs->core_sel = 3; cs->n_copt_sys = 2;
    CHECK(core_state()->core_open == 1 && core_state()->core_sel == 3 && core_state()->n_copt_sys == 2);
    CHECK(core_state()->n_common == -1);

    LibraryState *ls = library_state();
    CHECK(ls != NULL && library_state() == ls);
    CHECK(ls->ngames == 0 && ls->nfilt == 0 && ls->nsofts == 0 && ls->softs_rom_was == -1);
    CHECK(ls->ngl == 0 && ls->nicc == 0);
    CHECK(ls->games == NULL && ls->gcap == 0);          /* 动态 games：初始不分配 */
    CHECK(library_games_ensure(2) != NULL);             /* 按需扩容后才能写 */
    CHECK(ls->gcap >= 2);
    ls->ngames = 2; ls->games[0].rom[0] = 'x'; ls->softs_rom_was = 0;
    CHECK(library_state()->ngames == 2 && library_state()->games[0].rom[0] == 'x');
    CHECK(library_state()->nsofts == 0 && library_state()->softs_rom_was == 0);

    /* 跨模块独立 */
    CHECK(settings_state()->set_volume == 33);
    CHECK(ui_pages_state()->about_open == 1);
    CHECK(core_state()->core_open == 1);
    CHECK(library_state()->ngames == 2);

    if (fails) { printf("test_state_defaults: %d FAILED\n", fails); return 1; }
    printf("test_state_defaults: OK\n");
    return 0;
}
