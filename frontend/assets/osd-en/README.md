# OSD English PNG assets (KMS fallback / z4run)

These 26 PNGs are the **English** versions of the baked OSD assets used by `z4run` in the KMS fallback path (5 save-state toasts + 21 volume levels).

- Source (tracked): `frontend/assets/osd-en/`
- Runtime (payload): `apps/frontend/ui/en/<name>.png` (synced by `tools/i18n/sync-to-apps.sh`)
- `z4run` picks `/apps/frontend/ui/en/<name>.png` when `settings.json` `lang` is `en-US`/`en` (or `Z4OS_OSD_LANG`/`Z4OS_LANG` override for tests), and falls back to the Chinese `/apps/frontend/ui/<name>.png` when missing.
- **Sway OSD** does not use these PNGs: `z4os-osd` draws with Pango and reads `settings.json` each time (`osd_en()`), so its 5 toast texts + Volume/Brightness labels follow the language setting without restarting the daemon.
- The main-UI embedded volume fallback (`input.c draw_volume_osd`) uses the UI catalog (`音量 %d%%=Volume %d%%`).
- Sizes/style match the existing Chinese assets: toast 420×84 (radius 20, 30px centered), volume 300×72 (radius 14; label 20px; value 15px muted; bar y=48..55, fill `#c45cf0`); background `(28,34,49,238)`.
- Regenerate (host, Pillow): `python3 tools/i18n/gen-osd-en.py` (uses `/data/fonts/ui.ttc` or fallback font). Then `sh tools/i18n/sync-to-apps.sh` and add new paths to `tools/release/apps-payload.txt` if the file set changes.
- Chinese assets remain `/apps/frontend/ui/*.png`; Chinese path unchanged. Text content is UI copy only (no user data).
