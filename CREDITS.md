# 致谢 / Credits

Z4OS 能跑起来，离不开这些项目和作者。按字母/领域排列，不分先后。

## 直接帮助过我们的

- **bmdhacks** — [malisx2](https://github.com/bmdhacks/malisx2)（Mali Vulkan 驱动）与 [dArkOS_rg52mini](https://github.com/bmdhacks/dArkOS_rg52mini)（RK3562 的 dArkOS）。我们的 PS2/Vulkan 路径（ARMSX2 3.0.3 + malisx2 0.7.0 + libvulkan 1.3.274 + Renderer 配置）就是对照他的实现走通的
- **ARMSX2 团队** — [ARMSX2](https://github.com/ARMSX2/ARMSX2)（PS2 模拟器，PCSX2 的 ARM 分支）；3.0.3 修复了我们遇到的 Vulkan 崩溃
- **dArkOS / ArkOS 社区** — [christianhaitian/dArkOS](https://github.com/christianhaitian/dArkOS) 的启动脚本与构建方式给了很多参考

## 上游项目

- **[SDL2](https://github.com/libsdl-org/SDL)** / **SDL2_ttf** — 窗口、输入、渲染、文字（zlib）
- **[stb](https://github.com/nothings/stb)** — 图片解码/编码（Public Domain / MIT）
- **[libdrm](https://gitlab.freedesktop.org/mesa/drm)** — KMS 直出（MIT）
- **[Mesa](https://gitlab.freedesktop.org/mesa/mesa)** — malisx2 构建所依赖的上游（MIT）
- **libretro 核心生态** — flycast / mGBA / Snes9x / Genesis Plus GX / FCEUmm / FBNeo / Mednafen Saturn / Mupen64Plus-Next / PCSX-ReARMed / EasyRPG / mkxp-z 等（各自 GPL 家族许可）
- **文泉驿正黑**、**思源黑体**（SIL OFL）— 中文显示

## 系统与镜像

- **[buildroot](https://buildroot.org/)**、**Linux kernel**、**U-Boot**、**BusyBox** 等基础组件
- **ROCKNIX / EmuELEC / Batocera** — ROM 卡目录约定与社区习惯（我们做了兼容，未使用其代码）

## 个人

- **系统侧（系统侧）作者** — 板级、内核/GPU 修复、ROM 卡自动挂载、构建链
- **所有提交 Issue / 测试机器的朋友**

> 若你觉得自己的贡献被遗漏，欢迎提 PR 补充。

---

# Credits (English)

- **bmdhacks** — [malisx2](https://github.com/bmdhacks/malisx2) and [dArkOS_rg52mini](https://github.com/bmdhacks/dArkOS_rg52mini). Our PS2/Vulkan path follows his work.
- **ARMSX2 team** — [ARMSX2](https://github.com/ARMSX2/ARMSX2), the ARM PCSX2 fork.
- **dArkOS / ArkOS community** — launcher and build references.
- **SDL2 / SDL2_ttf / stb / libdrm / Mesa / libretro cores / WenQuanYi / Source Han Sans** and the **buildroot / Linux / U-Boot / BusyBox** projects.
- **ROCKNIX / EmuELEC / Batocera** — ROM card layout conventions (compatibility, no code reuse).
- Everyone who filed issues or tested on real hardware.
