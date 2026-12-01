# 开发工具

日常只编译，回归与网络探针仅用于发布验收。

- `prepare_msvc_deps.ps1`：校验并准备 MSVC 静态依赖。
- `build_ssh.py app`：MSVC 直接构建应用；`probe`、`ui`、`term`、`wrap` 编译对应夹具。
- `ssh_release_check.py`：独立临时 HOME、回环服务器、真实协议与传输验收；需要 Paramiko 4.0.0。
- `dev_ssh_server.py`：手动本地开发服务器，不连接真实服务器。
- `probe/ssh_files_probe.cpp`、`ssh_crypto_probe.cpp`、`term_wrap.cpp`、`term_scroll.cpp`：由 CMake 注册的离线测试。
- `probe/ssh_ui_probe.cpp`、`ssh_layout_probe.cpp`：Windows 界面与布局夹具。
- 其余 `probe/` 文件保留历史复现和手工诊断用途；`hx_diff.py` / `replay_diff.py` 另需 pyte，不是应用运行依赖。

发布验证命令及配置隔离规则见 [构建说明](../docs/building.md)。

`probe/run_gui.py --shot` 的截图功能另需 Pillow；只结束本脚本创建的实例，并使用临时配置目录。
