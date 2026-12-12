# 参与贡献

感谢参与 Z4OS！这是一个早期项目，欢迎 Issue / PR。

## 提交前

1. 前端：`cd frontend && make dev Z4OS_BUILDROOT=...`，要求 `-Wall -Wextra` **0 警告**
2. 设备冒烟：`Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh`（13 项）
3. 截图门禁：`sh frontend/tools/shots.sh out && sh frontend/tools/gate.sh baseline out`
4. 大改动请附截图（`Z4OS_SHOT=/tmp/x.png Z4OS_SHOT_EXIT=1`）

## 代码约定

- 新功能加在 `frontend/src/` 对应模块；函数原型放 `frontend/include/proto_*.h`
- 不引入新依赖，除非在 PR 里说明用途与许可证
- 提交信息用中文或英文均可，写清"为什么"

## 不能提交的内容

ROM / BIOS / 商业游戏封面 / 官方 logo / 厂商专有二进制 / 任何私钥或密码。

## 系统侧

`system/` 由主线维护；板级/驱动改动请附 dmesg、测试机型与复现步骤。
