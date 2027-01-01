# 前端字体（frontend/assets/fonts）

| 文件 | 用途 | 来源 / 许可 |
|---|---|---|
| `NotoSansSC-Medium.ttf` | **主 UI / OSD / eMMC 工具字体**（中文、英文、数字、标点统一） | Noto Sans SC Medium 500（wght=500 静态实例，cmap 30890，未子集化）。由 ARMSX2 随附的 Noto Sans SC 可变字体（`apps/emulators/ps2/squashfs-root/usr/bin/resources/fonts/NotoSansSC-Regular.ttf`，wght 100–900，默认 100）用 fontTools `instantiateVariableFont(..., {"wght": 500}, updateFontNames=True)` 实例化并重命名。SIL OFL 1.1，见 `LICENSE-NotoSansSC.txt`。 |
| `SourceHanSansLite.ttf` | 英文 OSD PNG 烘焙源（`tools/i18n/gen-osd-en.py`）与 Ren'Py SDK 字体；已不作主 UI 字体 | Source Han Sans Lite（OFL 1.1），见 `LICENSE-SourceHanSans.txt`。 |
| `LICENSE-NotoSansSC.txt` | Noto Sans SC 许可（OFL 1.1 全文 + 版权/商标声明） | 随字体分发。 |
| `LICENSE-SourceHanSans.txt` | Source Han Sans 许可（OFL 1.1 全文） | — |

## 运行时与打包

- 运行时路径：`/apps/assets/fonts/NotoSansSC-Medium.ttf`（许可见同目录 `/apps/assets/fonts/LICENSE-NotoSansSC.txt`）。
- 同步：`cp -f frontend/assets/fonts/NotoSansSC-Medium.ttf frontend/assets/fonts/LICENSE-NotoSansSC.txt apps/assets/fonts/`（`apps/` 被 gitignore，不手改 tracked 源；载荷白名单 `tools/release/apps-payload.txt` 必须含这两项）。
- 加载链（`frontend/src/text.c`）：`/data/fonts/ui.ttf|ui.ttc`（开发覆盖）→ `/apps/assets/fonts/NotoSansSC-Medium.ttf` → `platform.json` 的 `font_ui`（旧系统 wqy-zenhei 回退）→ `/usr/share/fonts/dejavu/DejaVuSans.ttf`。启动日志会打印 `z4os-shell: ui font: <路径>`。
- `z4os-osd`（sway OSD）用 fontconfig app font 注册同一文件（`FcConfigAppFontAddFile`），优先族 `Noto Sans SC`、字重 Medium；`tools/emmc-install`（以及 `apps/emmc-install` 的源副本）使用同一绝对路径；都保留 wqy 回退。
- KMS 回退路径的烘焙 OSD PNG（`frontend/assets/osd-en/`、`frontend/assets/vol_*.png` 等）仍是旧字体烘焙，不在动态主 UI/OSD 路径内；如后续维护需重新生成。
- 字体变化会影响所有页面布局与基线：必须重新构建 UI/OSD/eMMC、做全页面截图回归与真机验证，并同步 `THIRD-PARTY-NOTICES.md`、`legal/`、`docs/licensing.md`、About 文案。
