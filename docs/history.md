# 从 aino 迁入的历史审查摘录

这些是拆分前特定提交的发现与验证记录，不是当前缺陷清单或本次测试结果。每节链接到原始完整报告。


## 13-project-review.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/13-project-review.md)

- 核心为单头文件 `aino.hpp`，共 13,925 行；业务状态由应用持有。
- 包含 6 个顶层示例，SSH/SFTP 通过可选 libssh2 依赖接入，核心 UI 不依赖该库。
- Windows 本地使用 MinGW GCC 15.2，5 个非 SSH 示例 Release 构建通过。
- 17 个现有功能、交互及像素探针通过，共 3,018 项断言；文档编译检查与模糊台架运行通过。
- `macos_gallery_probe` 在此验证的是 Windows 后端上的画廊行为，不能证明原生 macOS 后端通过。
- 本地没有可用 Python 运行时，未通过 `tools/regress.py` 入口运行；SSH 联网、原生 Linux/macOS 未实测。
- 最小案例复现了多编译单元链接错误、输入框历史串用、主机记录句柄泄漏和光标停止调度。

控件身份主要由类型与坐标生成；位置变化会改变身份，不同业务数据在同一位置会共用历史。
最小案例中，在同一位置由数据 A 切到 B 后撤销，B 被恢复为 A 的内容。
应补充稳定控件 ID，并为 SSH 会话接入已有 `state_scope()`，仅在永久关闭时释放。
隐藏、切页和离屏必须保留状态，不能使用按帧淘汰绕开问题。

- Windows 有较多实际验证，仍需补齐通用键盘焦点遍历、按钮键盘激活与无障碍能力。
- X11 剪贴板仅声明所有权，读取为空；后台唤醒、IME/DPI 需要真实桌面验证。
- macOS 剪贴板为空实现，修饰键未写入；键盘、IME、HiDPI、调整尺寸和关闭事件需完善。
- macOS 空闲使用 2 ms 轮询，不能外推 Windows 阻塞空闲结果；素材子窗口线程模型也需适配。
- SFTP 目录传输、取消、超时与大文件支持边界应明确，并通过本地测试服务器验证。

```text
| 3 | A04：稳定身份、业务数据与会话隔离 | 已完成 | `Style().id()`、编辑器默认模型身份、SSH 会话作用域；交互/生命周期/控件/浮层/示例探针共 407 项通过；SSH 依赖缺失，本地未链接 SSH 示例 |
| 5 | S01 / S02：主机记录与私钥认证 | 已实现，集成待验证 | 本地文件支持独立于网络库，408 项离线断言通过（含 400 次匹配/不匹配、句柄数、端口隔离、读写失败）；SSH 完整示例通过官方 libssh2 1.11.1 头文件语法编译；真实服务器及加密私钥认证未实测 |
| 9b | S03：配置与大文件边界 | 持久化及长度查询已完成，服务端待验证 | 原子替换、失败保留旧文件/草稿、64 位长度；Windows 文件探针和 37 项 SSH 离线界面断言通过；WSL Ubuntu 文件探针 417 项通过（含符号链接与 3 GiB 稀疏文件）；libssh2 WinCNG 静态构建后完整 SSH 示例链接通过。系统凭据存储、真实大文件传输及私钥登录仍待专项集成 |
| 10 | F02：平台能力与原生平台验证 | Windows 关闭隔离已修复，其余按平台续批 | 新增同线程 sibling 原生关闭回归，先复现误退再修复；保留宿主显式 WM_QUIT 语义。实现/验证/缺口及后续验收见 [14](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/wiki/14-platform-status.md)；X11/Cocoa 交互、无障碍和 SSH 服务端测试不冒充完成 |
| 12 | SSH 持久化测试隔离纠正 | 已完成，历史配置损失不能视为恢复 | 用户反馈连接问题后查出：测试只覆盖 USERPROFILE，但应用优先系统账户 API，导致测试写入实际 profiles.json、下载偏好及 .ssh/config。改为显式 AINO_SSH_HOME，任何写入前校验全部路径。先用检查复现旧实现拒绝运行，再修复；SSH 文件/UI 测试通过，前后哈希确认现有 4 个用户文件未变。未发现被覆盖配置的本地备份，未编造或覆盖当前配置 |
| 13 | SSH 构建依赖算法能力 | 构建检查及真实握手通过，账号登录另验 | 本地 WinCNG 依赖原先未开启 ECDSA/ECDH，实际服务器握手复现 KEX_FAILURE；开启 ENABLE_ECDSA_WINCNG 后重新链接，真实 OpenSSH 10.2 握手成功，协商 ecdh-sha2-nistp256；未提交账号密码、未绕过主机校验。新增离线 ssh_crypto 检查实际链接库，补充构建选项和隔离说明；全量 32/32 通过 |
| 14 | SSH 错误分类与错误卡片可读性 | 已完成，真实认证另验 | 密钥交换与普通握手失败分开分类，检查算法配置返回值，保留 libssh2 底层错误，不再把握手失败误报为非 SSH 服务；去除对 OpenSSH 算法默认值的武断推断。修复浅色错误卡片对比度；SSH UI 40 项断言及全量 32/32 通过。离线原生窗口样本覆盖深浅主题、默认/最小窗口和 96/144 DPI 事件路径，检查折行及实际截图；不作为远端连接验证。桌面同步最终程序及配套运行库，哈希一致，仅系统 PATH 下自检退出 0 |
| 15 | Windows SSH 单文件静态发布 | MinGW 已验证，MSVC 待原生构建 | 使用完整 w64devkit 运行时重新构建 libssh2/WinCNG 与客户端，保留 ECDH；静态请求失败即报错，不再静默回退并复制 pthread DLL。构建后及 CTest 检查真实导入表，只允许系统 DLL；已验证旧 DLL 产物和不完整工具链被拒绝。静态产物、算法 2/2 检查通过，仅 EXE、系统 PATH 的启动自检通过。MSVC 脚本与依赖说明统一 /MT，该路径本机未构建 |
| 16 | SSH 配置使用外部编辑器 | 已实现，专项回归通过 | 主界面和导入连接的编辑入口直接打开实际来源文件；无文件关联时 Windows 回退到系统记事本，错误可见。删除内置配置编辑器、光标/滚动/草稿状态和专用文本辅助函数；保留连接表单与密码输入。专用临时目录内验证缺失模板、已有文件字节不变、外部调用路径、无内置弹窗及失败反馈；SSH 算法/静态导入/UI 3/3 检查通过 |
| 17 | SSH 工作区与文件交互布局 | 已完成，真实认证和传输另验 | 采用顶部工具栏、可收起和拖动的连接/远程文件侧栏、右侧会话标签与终端；连接搜索、返回已有会话、切换终端焦点，保留后台会话和输出。文件名按宽度折行，固定操作区与滚动列表分离；上传使用系统文件选择器，Windows 本地文件读写支持中文路径，目录选择可返回父目录。SSH UI 53 项断言通过；原生窗口样本覆盖深浅主题、默认/最小窗口、96/144 DPI 事件路径与 4 种工作区状态，生成 32 张截图，长标题及主机名做实际像素边界检查；保存截图时 1704 项检查通过，全量 34/34 通过 |
| 18 | SSH 用户名控制字符与认证定位 | 已修复，真实密码登录通过 | 服务端 invalid user 日志与本地连接中的尾随 Tab 对应；先用回归复现单行输入/粘贴写入控制字符，再过滤控制字符并保留选区、UTF-8、撤销和多行 Tab 行为。保存及连接时清理主机/用户名两端空白，拒绝内部控制字符和无效端口，密码字节不做去空白；本地输入错误在联网前拦截，认证提示显示实际尝试的用户。用户授权的真实目标在现有主机密钥校验下完成密码认证、PTY shell 与 SFTP 初始化；修复后完整客户端终端和文件列表实际运行截图确认，全量重新构建及 34/34 回归通过。验证使用隔离配置，不恢复用户已自行删除的连接，不把凭据写入仓库 |
```

2026-11-14，截至第 18 批：Windows / w64devkit MinGW（GCC 16.2.0）Release，启用
`AINO_BUILD_TESTS`、`AINO_BUILD_SSH` 和 `AINO_STATIC_EXE`，成功构建 6 个示例及全部测试目标，
本次在单行输入和 SSH 连接信息校验修改后重新构建全部目标，CTest **34/34 通过**（26 项 headless、8 项 native）。
SSH 使用同一工具链构建的 libssh2 1.11.1 / WinCNG 静态库，包含 ECDH；构建后和 CTest 均检查真实 PE 导入表。

```sh
cmake --build build/ssh-static --parallel 3
ctest --test-dir build/ssh-static --output-on-failure --parallel 2
```

WSL 文件探针的通过范围见批次 9b。三平台远端 CI、X11 原生交互、macOS 真机、真实私钥认证及
上传/下载、取消和大文件传输不在此次全量结果内。真实目标的密码认证、shell 和 SFTP 浏览专项验证
见批次 18；后续验收清单见 [14](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/wiki/14-platform-status.md)。


## 15-audit-2026-11-14.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/15-audit-2026-11-14.md)

```text
| L8  | 示例内混入排障开关（`AINO_SSH_NO_REAP`、`AINO_START_PAGE`…）                                              | ssh_client 1849 / gallery 1606                       |
```

- `tools/probe/`：137 个文件，其中 **26 个 `.cpp` 未被 `cmake/Tests.cmake` 或 `tools/regress.py` 注册**：
  `bench`、`blur_bench`、`cfg_probe`、`cpu_probe`、`dc_repro`、`font_ab`、`font_compare`、
  `fontpick_probe`、`hover_anim_probe`、`ime_align_probe`、`ime_comp_probe`、`ime_flicker_probe`、
  `ime_gallery_drive`、`ime_probe`、`ime_real_check`、`perf_comp`、`resize_probe`、`sftp_doctor`、
  `shell_cmd`、`spin_probe`、`ssh_probe`、`term_hx`、`term_replay`、`term_scroll`、`term_wrap`、`twin_probe`。
  这些是"一次性排障脚本"，其中确有验证价值（IME 闪烁、term 滚动），但**没有断言、不进 CI**，
  下次回归靠不住。建议分三类：① 有断言的并入 CTest；② 有价值的性能台架并入 `tools/`；
  ③ 纯复现的移入 `tools/probe/archive/` 并在 README 注明"历史复现，不维护"。
- 仓库根目录有 5 个构建残留（`example_ui_probe.obj`、`ssh_client.obj`、`ssh_tabs_preview.obj`、
  `term_scroll.obj`、`vc140.pdb`），已被 `.gitignore` 覆盖（未提交），但会误导新人。
- `.gitignore` 已覆盖 `build/`、`*.obj`、`*.exe`、`*.pdb` —— 工程化这块是干净的。

核心库**零依赖**属实（只用 C 运行库 + 平台 SDK）。`libssh2`/`mbedTLS` 只在 `AINO_BUILD_SSH=ON`
且找到依赖时才构建，缺依赖只 `WARNING` 跳过 —— 这个设计正确。

- 理由：拖一个文件到窗口是桌面应用的肌肉记忆；现在完全无响应，用户判定为 bug。
- 难度：中（三个平台的拖放协议）。收益：`image_well`、SSH 上传、任意"打开文件"场景直接受益。
- 优先级：P1。

```text
| 12（SSH 测试隔离）      | 已完成        | ✅ `AINO_SSH_HOME` + 路径校验在位                                             |
```

- 5 个非 SSH 示例（gallery / sidebar_demo / pomodoro / primitives_demo / function_viewer）
  在 `-Wall -Wextra` 下编译并链接通过；
- 光栅化改动用**逐像素对照**验证（旧实现抄成参考实现，与新实现逐字节比对），
  比"跑一遍断言"更直接地证明没有视觉回归；
- 性能对比在改动前后用同一台机器、同一份基准源码测量。

## 17-audit-2026-11-18.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/17-audit-2026-11-18.md)

结论：**单头文件、CPU 光栅化、立即模式与按需绘制的总体方向合理，当前不需要推翻架构。优先工作是防止数据丢失、约束外部输入、补齐平台契约，再降低 SSH 和 Cocoa 的空闲唤醒及阻塞。** Windows 的实现和验证最充分；X11 有真实后端但部分系统集成缺失；Cocoa 距离同等功能和低功耗目标还有明显距离。macOS 风格外观与原生 macOS 后端成熟度必须分开评价。

- 检查 Git 跟踪的 149 个文件的目录、职责与工程入口，重点阅读 `aino.hpp`、六个示例、SSH 支持头、CMake、工作流、探针注册、构建/性能/开发服务器脚本及文档。仓库包含 71 个 C++ 源/头文件、21 个 Python 文件，其中 `tools/probe/` 下有 60 个 `.cpp`；这些数量不等于已执行测试或覆盖率。
- 证据分为 **确定问题**（实现中存在明确错误路径，未必本轮动态复现）、**潜在风险**（依赖具体输入、时序或平台行为）、**优化建议**（正确性未发现错误，成本有改进空间）。严重程度与证据强度分别标注。
- 遵循 `AGENTS.md`，本轮不是发布验证，**未运行 CTest、回归探针、批量验证脚本或性能基准**。未运行远程 SSH、未进行破坏性输入实验、未声称已获得新的 CPU/延迟/内存实测数据。
- 在 Windows 使用 MSVC 19.51.36247.0、Windows SDK 10.0.26100，新建被忽略的 `build/audit-20261118`，禁用测试后编译 `aino_gallery`、`aino_function_viewer`，均通过且未输出编译警告；再开启 SSH、保持 `AINO_STATIC_EXE=OFF` 编译 `aino_ssh`，通过但出现 `LNK4098`，见 M10。
- 未在 Linux/macOS 原生运行，也未进行界面外观修改；因此没有本轮跨平台截图或界面验收结论。第三方密码库没有做完整 CVE、供应链或密码学审计。
- 本次仅增加报告及文档索引，未修复或重构运行代码。较大变更以下述方案为评审依据，避免把审查和行为修改混成一次提交。
- 对照 `docs/reviews/13-project-review.md`、`14-platform-status.md`、`15-audit-2026-11-14.md` 的历史记录，已落地的阴影掩膜缓存、等宽测量纳入布局、状态作用域释放、Windows 代理对处理等，不重新列为未修复问题。

```mermaid
flowchart TD
    App[示例或用户应用：业务状态与布局] --> Win[Window：原生窗口与事件循环]
    Win --> Wake[WakeSignal：跨线程通知]
    Win --> UI[Ui：立即模式交互、布局与帧调度]
    UI --> State[作用域状态、焦点、文本编辑、浮层、缓存]
    UI --> Canvas[Canvas：CPU 像素与图元合成]
    UI --> Text[TextRenderer：字体测量与绘制]
    Win --> Native[Win32 / X11 / Cocoa：输入、缓冲与呈现]
    Text --> Fonts[GDI / FreeType 或 X11 字体 / CoreText]
    Canvas --> Native
    SSH[SSH 示例业务] --> Engine[Engine：libssh2 会话、终端字节与 SFTP]
    Engine --> Crypto[可选 libssh2 与密码后端]
    Engine --> Files[ssh_files：路径、TOFU 与原子配置写入]
    SSH --> App
```

SSH 是可选应用，`ssh_client.cpp` 承担界面与会话协调，`ssh_core.hpp` 包含 Engine 和终端，`ssh_files.hpp` 隔离本地文件支持。核心不依赖 SSH，依赖方向基本正确。应用线程通过 `wake()` 通知 UI，而不直接从后台绘制，这个边界应保留。

- **后端契约没有统一落实。** 同名 API 在不同平台可能实际无效；剪贴板、键盘、缩放、关闭等基本能力不能仅靠“编译成功”表明支持。
- **时间概念混合。** 有界动画增量、真实经过时间、业务到期时间分散处理，导致编辑合并和消息超时行为不稳定。
- **SSH 的串行化粒度不合理。** 会话锁保护了 libssh2，但锁内含阻塞网络调用、等待及较长传输循环，线程数量增加并没有隔离终端和传输的延迟。
- **资源预算不统一。** 部分缓存有预算，字体句柄、输入快照及终端接收缓冲仍可能随内容或参数增长。
- **公开接口成功/失败表达不足。** `void set_clipboard()`、可变传输状态引用等接口把错误或同步要求交给调用者，容易在跨平台下变成静默失败。

“零依赖”应持续准确表述为**核心零第三方构建依赖，仍链接系统库，部分能力有可选运行时依赖**。Windows 使用 GDI、COM/WIC 等系统组件，macOS 使用 Cocoa/CoreText/CoreGraphics/ImageIO，Linux 链接 X11/dl，字体、图标和图片路径会动态使用 fontconfig、FreeType、GdkPixbuf 等。SSH 的 libssh2/mbedTLS 与开发服务器的 Paramiko 不属于核心依赖。动态加载失败的降级能力应在平台表中说明。

```text
| SSH Engine / Terminal | 网络和终端不依赖 UI，便于独立验证；已有 TOFU 与 SHA-256 指纹 | H01/H03/H04，M01/M02/M03；明确单拥有者与队列预算 |
| SSH 客户端与持久化 | 后台连接/传输、UI 快照、会话生命周期已有保护 | H05 连接时尺寸竞争、H06 密码混淆；公开可变状态接口仍需约束 |
| `examples/ssh_files.hpp` | 本地配置原子写入、TOFU 文件逻辑可独立测试 | 不把原子配置写入误认为 SFTP 已原子提交；TOFU 首次信任的产品策略应清晰 |
```

```text
| High | H03 | SFTP 覆盖传输直接截断目标，失败无法恢复 | 确定 |
| High | H04 | SFTP 部分下载与远端关闭错误可报告成功 | 确定 |
| High | H06 | 保存的 SSH 密码可由固定 XOR 直接还原 | 确定 |
| High | H07 | 本地开发 SFTP 根目录检查可被相邻前缀目录绕过 | 确定路径判断错误 |
| Medium | M01 | SSH 会话锁内等待导致取消、终端与关闭延迟 | 确定等待路径，时长依赖网络 |
| Medium | M02 | SSH 固定轮询、接收无界、发送静默丢弃 | 确定实现，耗尽程度依赖流量 |
| Medium | M03 | SFTP 列目录把读取错误当 EOF | 确定 |
| Medium | M10 | MSVC SSH 依赖与默认 CRT 配置不匹配 | 实际编译告警 |
| Medium | M11 | 手写 CI 链接依赖漂移、SSH 测试未启用 | 确定配置缺口，链接失败未本轮复现 |
| Medium | M14 | 开发 SFTP 服务忽略截断语义，弱化传输验证可信度 | 确定 |
```

**H01 — 外部终端控制序列没有数值和工作量边界。** `examples/ssh_core.hpp:1572–1579`，`Terminal::feed()` 在有符号 `int` 中执行 `cur * 10 + digit`；CSI 字符串的 64 字节限制阻止不了整数溢出。`csi_dispatch():1444–1459` 的插入/删除行以及 `scroll_up/down():1251–1266` 直接重复 n 次；`1462–1473` 对 `x+n`、`cx_+n` 的运算也可能溢出。远端输出 `ESC[2147483647S` 可要求数十亿次循环，非零列上的 `ESC[2147483647P` 存在溢出后错误索引风险。这些是静态构造条件，本轮未执行。建议饱和或检查式解析、按可见行列钳制操作数量、使用差值形式的边界计算，并给单帧解析设置字节/时间预算。修复必须保持合法 ANSI 行为；发布时扩展现有终端探针，加入分块控制序列、极大参数及 sanitizer/fuzz 边界验证。

**H03 — 文件传输没有安全替换阶段。** `Engine::start_download():727–746` 对最终本地路径以 `wb` 打开；`start_upload():754–771` 对最终远端路径使用 TRUNC。`cancel_transfer():822–828` 和 `finish_locked():919–927` 只关闭资源，没有恢复旧目标。客户端 `ssh_client.cpp:1701–1715` 将同名目标直接交给传输。已有文件可能先被截断，再因取消、断线或写失败留下半文件。建议默认下载到同目录唯一 `.part`，成功关闭后替换；上传到远端临时同级文件，确认服务端 rename/覆盖能力后提交，并显式处理不支持的服务器。覆盖确认、部分文件保留/清理及失败提示应一起设计。原子可见性不等于断电持久性，远端文件系统也不一定保证相同语义。

**H04 — 完成条件不足以证明传输成功。** `xfer_step():791` 看到 EOF 就结束，`finish_locked():927` 只把 `done==0 && total>0` 当作中断，导致 `0<done<total` 的下载被接受；`920` 忽略 `libssh2_sftp_close` 返回值，远端最终提交错误也可丢失。客户端 `ssh_client.cpp:2452` 以无 error 展示完成。建议保存“总长已知”标志，校验实际读写字节、文件错误和关闭结果；区分失败、取消、源文件变化及成功。不能对未知长度、传输时变化的文件强行套用错误的等长假设。提交成功之后才把临时文件变为最终文件，与 H03 配套验证。

**H05 — 初始 PTY 尺寸存在数据竞争。** `ssh_client.cpp:1040–1041` 连接线程在网络连接完成后读 `sp->term.cols/rows`；UI `2538–2539` 可同时调用 `Terminal::resize()`，后者在 `ssh_core.hpp:1225–1226` 写这些普通整数。未使用共同同步，在 C++ 内存模型下是数据竞争。建议启动连接线程前在 UI 线程捕获初始尺寸，随后继续使用已存在的 `request_pty_resize()` 原子邮箱；不用为整个 Terminal 增加粗粒度锁。发布时覆盖连接中连续缩放和连接完成后远端尺寸追平。

**H06 — Remember password 不提供秘密保护。** `ssh_client.cpp:324–346` 的 obf/deobf 使用固定 `0x5A+i*31` XOR 与十六进制编码，`385–402` 把可还原口令写入配置。能读取配置文件的人可还原密码，应称混淆而非加密。建议在 SSH 示例中采用系统凭据保管：Windows Credential Manager/DPAPI、macOS Keychain、Linux 可选 Secret Service；核心不引入依赖。需要明确旧数据迁移、保管服务不可用和用户拒绝时的行为，不能无提示降级为明文。TOFU 与密码保护是不同问题：当前 Engine 已检查 SHA-256 指纹并拒绝已知主机密钥变化，不应误报为完全无主机验证。

**H07 — 开发服务器目录包含关系判断错误。** `tools/dev_ssh_server.py:121–125` 使用 `realpath(...).startswith(realpath(ROOT))`。若根是 `.../sshtest`，路径 `../sshtest-escape/file` 的规范化结果仍通过前缀检查，后续 open/remove/rename 可越出预期测试目录。默认只监听 `127.0.0.1`（`547`），账户 demo/demo 是本地开发默认值；影响是已认证本地客户端以服务器进程权限越界，并非证实有公网暴露。建议用规范化路径的 `commonpath`/祖先关系判断，处理 Windows 跨盘异常，所有 None 结果明确拒绝；严格隔离时还需防符号链接检查与使用间竞争。不要为验证此问题访问用户真实文件。

**M01 — SSH 锁内等待使线程隔离失效。** `ssh_core.hpp:474–485` 的 `write_pending()` 持有会话锁，在 EAGAIN 时以 1ms sleep 重试最多 8000 次且不检查 stop；`xfer_step():779–818` 同锁下切 blocking 模式处理整块，128KiB 是字节预算而非时间上限。会话 timeout 在 `246` 为 20s，客户端取消标志只在 `ssh_client.cpp:986` 外层检查，UI 的 join/关闭可能长等，终端也被传输占用。建议逐步改为单会话拥有者、非阻塞操作、绝对 deadline 和可中断等待；DNS `getaddrinfo` 也要单独设计超时。不能把“20s 配置”解释为全部连接/关闭路径必有 20s 总上限。

**M02 — 轮询、队列和解析预算不匹配低 CPU 目标。** `start_reader():572` 每会话 6ms 唤醒，理论约 167 次/秒/会话；`539/560` 的 rx_ 追加没有总量上限；UI `ssh_client.cpp:2436–2437` 一帧取走全部并 feed，突发输出可阻塞交互。`send():461` 在发送队列超过约 4MiB 时直接返回，调用者不知道数据被丢弃。建议结合 socket readiness 与 libssh2 内部缓冲持续排空，再等待 FD/通知；为收发和 UI 解析设可观测预算及背压，返回明确的 busy/error。简单“只等 socket”会漏掉 libssh2 已缓存的数据，简单截掉终端字节会破坏控制序列，两者都不可作为修复。

**M08 — 时间基准不一致。** 所有后端把 dt 限到 0.25s，`Ui::begin_frame():4255–4257` 累加该值；`edit_snapshot():5909/5917` 用这个 clock 做 0.7s 合并判断，长时间无帧后真实间隔可能只计 0.25s，存在远隔编辑被合并风险，需覆盖失焦/隐藏场景。SSH notice 使用 `std::clock`（`ssh_client.cpp:960,2498–2500`），POSIX 下是进程 CPU 时间，低负载时不代表墙钟超时。建议动画插值用有界 dt，编辑/消息用 steady_clock 绝对时刻，并为到期安排帧请求，避免仅在下一次鼠标事件才消失。

**M10 — MSVC CRT 配置有实际冲突。** `CMakeLists.txt:9–11` 默认不启用 /MT，SSH 依赖却固定取 `l2mbed` 和 `mbedtls_all.lib`（`122–128`）；`tools/build_mbedtls_static.py:41` 和 quickstart 的依赖构建为 /MT。本轮 `AINO_BUILD_SSH=ON, AINO_STATIC_EXE=OFF` 成功链接但产生 `LNK4098: LIBCMT` 冲突，不能用“构建通过”忽略。建议依赖按 CRT/架构/配置分目录或导入带属性 target；配置阶段验证兼容，避免强行忽略默认库。Debug/Release 的 /MTd、/MDd 也需独立考虑。`docs/wiki/01-quickstart.md:131–132` 未开启 SSH，fresh build 不产生目标，命令需同时说明 SSH 和 CRT 选项。

**M11 — 工程入口漂移及 CI 覆盖空洞。** CMake 已链接 ole32/windowscodecs/ImageIO，但 `.github/workflows/ci.yml:37–45,215–224` 手写编译仍缺相应库/框架，Gallery 已调用 Image::load，存在直接链接失败路径；本轮未执行这些 CI 命令，不把推导当复现。`regression.yml:41` 未启用 `AINO_BUILD_SSH`，`cmake/Tests.cmake` 的 `if(TARGET aino_ssh)` 下 crypto/UI/layout 测试不会注册，即使 Linux 安装了 libssh2 开发包。应统一使用 CMake 构建入口或共享完整链接定义，并在发布矩阵显式构建可选 SSH。仓库规范要求发布时运行回归，而当前 regression 工作流在 push/PR 也运行 CTest；需维护者明确统一规则，不能一边要求本地不运行，一边把现状描述为完全一致。

**M14 — 测试服务器的写入语义不真实。** `_SftpIface.open():155–173` 对已存在文件总用 r+b，未遵循请求的 O_TRUNC；短文件覆盖长文件会残留尾部，可能误导上传正确性判断。它不是正式服务，但会影响本地传输验证的可信度。建议依据 flags 构造打开方式，覆盖创建、截断、追加、只读和失败码，再用独立测试目录做发布验证；文档已说明 Paramiko 为可选工具依赖，不应再误报为完全未声明。

```text
| P0/P1 SSH `start_reader/write_pending/xfer_step` | 单拥有者非阻塞队列、poll/select 与内部缓冲排空、可取消截止时间 | 空闲多会话唤醒下降，终端与取消延迟不再被大块传输放大 | 处理 EAGAIN 方向与公平性；测 1/10 会话、慢网、双向传输、取消 P95/P99 |
| P1 SFTP 排序 `630–634` | 为每个条目预计算小写排序键一次 | 大目录减少 O(N log N) 次字符串分配与转换 | Unicode/大小写规则不变；测同目录 1k/10k 条目及内存 |
```

```text
| `ssh_core.hpp:892` 的 `buf_bytes_` | 全仓引用仅声明及 `429/498` 归零，无读取和增量；真实 pending_bytes() 已读取 rx_.size() | 可删除该字段和两个赋值；不影响真实队列统计 |
| `Engine::list():619` 的 `n==sizeof name` 分支 | 本地 libssh2 1.11.1 `src/sftp.c:1855–1864` 拒绝 filename_len>=buffer_maxlen 并终止字符串，成功长度不等于缓冲容量 | 按返回 n 明确构造字符串，或保留跨版本防御注释；不是当前库的已证实越界 |
```

**不建议清理：** 像素参考实现、只用于历史诊断而未注册的探针、跨平台 fallback、可选 SSH 工具、macos27 设计资料和离线提取脚本。未被生产目标链接不等于无用；离线 Node/Python 依赖不应误算作核心运行时膨胀。没有证据支持整批删除模块或依赖。

- **已实现但不完整：** 原生剪贴板、Cocoa 关闭/输入/DPI/等宽、SFTP 成功/取消/替换语义、运行时字体主题变化、跨平台旋转文字。先修其语义，再扩大组件数量。
- **现有范围限制：** SSH 明确拒绝目录下载，递归传输尚未实现，不能把显式范围限制自动算成 bug；平台表应继续公开此限制。复杂文字逐码点路径不能宣称完整 Arabic shaping、bidi 或字素级光标。
- **值得增补：** capability 查询与失败结果、可调度 deadline、键盘焦点导航、稳定控件语义、原生无障碍适配、可选 Wayland。后续创新按第 9 节排序。
- **生命周期规则：** Window/Ui 及原生绘制限定 UI 线程，`wake()` 作为明确跨线程入口；回调捕获和状态作用域存活时间写清楚。`Engine::transfer()` 的可变引用应标注工作线程约束，长期提供只读快照。当前客户端已有单传输线程和加锁 UI 快照，不把该 API 风险直接误报为现有传输状态必然竞态。
- **错误模型：** 保留旧签名，通过 additive 的 try/status 结果补足失败表达；区分 Unsupported、Busy、Cancelled、NativeError，避免以空字符串同时代表空剪贴板和未实现。不要直接给全部接口塞异常或随意换成新类体系。
- **字体与状态：** 字体变更影响测量缓存，颜色变更不应全量清缓存。稳定 ID 不依赖坐标，列表增删和重排应保留对应状态；动态 owner 销毁使用已有 scope 释放 API。

```text
| H01 终端参数 | `tools/probe/term_wrap.cpp`、`term_scroll.cpp` 的终端路径 | 极大数字、分块转义、非法 UTF-8/CSI 不越界、不无界循环，合法序列不回退 |
| H03/H04 SFTP | 本地 transfer/UI 路径 + 独立测试根 | 旧目标遇取消/写失败保持完好；半文件不报成功；close/rename 错误可见 |
| H05/M01 并发与关闭 | SSH UI/本地传输定向场景 | 连接中缩放、慢网取消、退出无竞争且有明确响应期限 |
| 工程与兼容 | link_contract、docs_smoke、依赖矩阵 | 新旧 API、真实 fresh build、SSH ON、CRT 配置均可复现构建 |
```

优先让示例、探针、发布命令共享同一 CMake 链接与编译选项；显式记录 CRT/架构/依赖版本。可增补 `aino::aino` INTERFACE target，携带 include 路径、C++17 和系统链接要求，支持 install/export，仍保留直接拷贝头文件的用法。不要让 GUI 核心项目强制查找 SSH。

```text
| SSH 单拥有者与命令队列 | 一个会话执行上下文串行驱动 libssh2；UI 发命令、读快照，网络等待在锁外 | 分两阶段先缩短/中断等待再迁移，不以添加更多 mutex 替代调度；保持终端和传输交互 |
```

这些方案中的 SSH 调度、跨平台多窗口、文本合成与损伤绘制是较大改动，应先形成各自的小设计和行为验收表，再单独实施。发行形式仍为 `aino.hpp`，无需为重构而增加跨示例公用样式文件或改变全部 API。

```text
| P1：可重复工程 | M10/M11/M15，统一文档和测试入口 L01/L02；修 M03/M04/M12 | fresh build 和可选 SSH/CRT 一致；错误可观察，解析和解码边界明确 |
```

依赖关系：先修 clipboard 的成功契约再共享编辑命令；先确定 SFTP 完成/错误模型再优化吞吐；先修 Cocoa 生命周期与主线程再做多窗口调度；先统一资源/性能观测再引入损伤绘制。每阶段独立提交、只编译受影响目标；按照仓库规则在发布时执行完整回归和实际截图验收，不能用本次未执行的计划充当通过记录。

```text
| SSH 可靠传输能力包 | 现有真实 SSH 应用能验证线程/调度，不必扩散成核心网络框架 | 命令队列、临时文件提交、状态/背压、系统凭据；递归传输和 agent auth 仅在需求明确后补 | 中至高 / 示例从演示走向可靠工具 / P1 修可靠性，P2 扩展 |
```

本轮交付是源码依据、分级清单、性能分析、保守清理列表、功能/API 完善方案、阶段路线及发展建议。编译结果仅证明本机三个目标可以生成，不证明运行正确、跨平台完整或性能达标；SSH CRT 告警作为未解决问题保留。报告没有把既往测试结果重新包装成本轮验证，也没有自动实施需要行为评审的重构。

```text
| H03/H04 | `start_download/start_upload/finish_locked` 暂存→校验→关闭→替换；本地同步、权限/属主保留、符号链接目标解析；libssh2 ≥ 1.11.1 优先 OpenSSH POSIX rename 扩展 | 慢网/错误注入/取消实传；ACL/xattr/硬链接语义；旧 libssh2 或不支持扩展的 SFTP v3 服务可能拒绝覆盖，保留旧目标；远端替换回复丢失时只能报告结果不确定 |
| H06 | `ssh_credentials.hpp`：DPAPI/Keychain/libsecret；配置成功才提交凭据引用，失败回滚新引用；损坏旧记录保留 | Linux/macOS 原生凭据服务；配置迁移/失败用例已编译，未运行 |
| M10/M11/M15 | SSH /MT 与依赖匹配；系统链接补全；三平台构建/发布工作流；MinGW 静态要求不再静默回退；导出目标传递 MSVC `/utf-8` | Windows Release 编译无 CRT 告警；安装后的外部项目编译/链接通过；fresh Windows 下载构建与远端 CI 尚未运行 |
```

补充复核：上传源从打开的描述符确认普通文件，POSIX 使用非阻塞打开避免 FIFO 在类型检查前等待写端；新增设备/FIFO 夹具。重命名使用 `lstat` 检查包括悬空符号链接在内的目标，并显式不请求覆盖。`sftp_missing_locked` 仅把本次 `LIBSSH2_ERROR_SFTP_PROTOCOL` 配合不存在状态解释为缺失，避免把超时后的旧状态误作新文件。开发服务器区分标准 rename 与 POSIX 覆盖扩展，仍不承诺抵御本机并发路径替换。X11 剪贴板每批处理最多 64 个协议事件，防止持续请求使外层截止时间失效。

验证：MSVC Release 的 Gallery、函数查看器、SSH、侧栏、图元、番茄钟六个示例通过；clip、term_wrap/scroll、example_ui、memory_budget、pixels、ssh_files、ssh_ui、window_wake 受影响夹具已编译；安装后的独立消费项目仅链接 `aino::aino` 即可编译/链接。本轮未运行 CTest、探针、批量验证脚本、性能基准或真实网络传输。Python 开发服务器和回归入口仅作语法检查。Gallery/SSH/侧栏/图元深浅主题、默认/最小窗口已看真实截图；六张 README 预览图已更新。100% DPI 通过窗口事件模拟，不代表真实多显示器验收。

- 后台连接、目录与传输生产者通过同步 future 提交有界命令；队列锁不包围网络等待。
  队列停止/溢出明确抛出错误，线程入口转换为界面错误，避免静默丢操作或 terminate。
- libssh2 使用非阻塞模式；`await_io` 保留调用栈、参数与缓冲，处理 EAGAIN 和 block directions。
  OUTBOUND 半包优先原参数重试，等待 INBOUND 时可有限服务终端；PTY 与读写仍由同一 owner 执行。
- 普通取消立即 wake，停止后续数据并进入关闭/暂存清理；等待收尾约 2 秒仍未完成则关闭整条会话。
  已关闭会话使用 libssh2 公共 send/recv callbacks 丢弃待发包并使接收失败，只用于释放半包与句柄，
  不再发送网络数据；所有提交路径仍报告真实失败/结果不确定，不把丢弃数据计为提交成功。
- 提交前复核取消；已经进入原子替换后以真实结果为准。重复取消不覆盖 finalized 成功结果。
  网络断开优先显示传输层错误；远端清理失败保留待清理路径。
- Session 关闭先终止网络等待、join 生产者，再 stop/join owner、释放会话。
  重连的生产者停止、释放与重新创建均在连接后台执行，避免 UI 释放仍被文件线程使用的 session。
- 目录项删除改用 lstat，目录符号链接走 unlink；上传暂存重试同时核对当前 libssh2 错误与 SFTP status。

标准按钮改为中性实心填充，去除默认边框和顶部白色高光叠加；显式描边覆盖和 Outline 变体保留。
最终验证：MSVC Release 的 SSH、Gallery 编译通过；ssh_ui（含新增网络场景）、ssh_files、
term_wrap、term_scroll、pixels、docs_smoke 夹具仅编译。未执行 CTest 或探针，未进行真实 SSH 传输。
Gallery 深浅主题、默认/最小窗口与模拟 100% DPI 实窗截图已查看，README 三张相关截图同步更新；
模拟 DPI 不代表多显示器验收。SSH 新建连接页面的深浅/默认与最小窗口已查看。
Edge 浏览器已检查官网、Wiki、390px 窄屏、章节跳转、前进后退、标题筛选、404/503 重试与脚本过滤。
未测量本轮 CPU 或吞吐量；Linux/macOS 尚未原生构建。全部修改保留在工作区，未提交或部署。

## 18-maintainability-2026-11-19.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/18-maintainability-2026-11-19.md)

范围：全部六个示例 `.cpp`、三个 SSH 支持头文件，以及 `aino.hpp` 的公开声明和对应状态、滚动、浮层实现。此次关注开发者阅读与接入成本，不是完整安全审计或发布验收。

结论：小型示例可直接作为起步模板；Gallery 适合查组件，函数显示器与 SSH 适合参考完整应用。保持单头文件、应用持有状态和文件内页面函数的组织方式，不需要增加公共样式层。主要债务是大型示例访问内部实现、位置相关的分派规则，以及少数生命周期接口的限制。

```text
| `examples/ssh_client.cpp`：`Profile`、`Session`、`App`、`frame` | 状态快照与后台工作分开；配置、会话和视图仍集中在一个大文件 | 已清理空入口和无效参数；后续优先拆配置解析，样式仍留在 `.cpp` |
| `examples/ssh_core.hpp`：`Engine`、`Terminal` | 网络 I/O owner 与无 UI 的终端解析边界清楚 | 引用型查询与线程安全快照并存，不能把所有查询都当成并发安全 |
| `examples/ssh_files.hpp`：`atomic_write_file`、`KnownHosts` | 本地持久化独立于 libssh2，可单独维护 | 配置替换与传输替换有不同语义，不应只为消除重复而合并 |
| `examples/ssh_credentials.hpp`：`SecretStore`、凭据读写函数 | 平台凭据集中，未污染 UI 核心 | 底层返回失败时由应用形成提示；保留新凭据回滚和旧格式迁移 |
```

```text
| Low | `ssh_client.cpp`：`Clipboard::probe`、按钮辅助函数、`frame`；Gallery 常量 | 空初始化、未使用参数与仅定义未引用的 `kTitleH/kStylePage` 增加跟读成本。删除这些局部冗余，交互逻辑保留 |
```

```text
| Medium / 维护风险 | `ssh_client.cpp::JsonScan`、`g_block_input`、`Profile` 持久化 | 配置解析、迁移和页面共处一文件，输入禁用依赖文件级状态。优先把配置读写形成独立模块；再让页面显式传递禁用状态，分两步保持当前弹窗行为 |
| Medium / 使用风险 | `ssh_core.hpp::Engine::cwd`、`transfer`、`set_wake` | 裸引用查询及回调设置需要调用时序保证；现有客户端用快照和后台传输线程，并非所有访问都会竞争。后续先固定线程契约，再按需求补只读快照，不直接删兼容接口 |
```

1. 本轮：局部清理、非法配置约束、必要契约注释与阅读顺序；保持公开签名、页面排版和业务数据。
2. 下一批：先解决滚动句柄覆盖契约，再减少 Gallery 对内部交互层的依赖；这些变化需要单独评估行为与发布验证。
3. 随功能演进：将 Gallery 分派归入清单、拆 SSH 配置模块、具名化采样缓存键。每次只调整一个职责，不把所有示例统一成应用框架。

未运行 CTest、回归探针或批量验证脚本。代码复查确认公开签名和图标映射保留，未增加依赖或公共样式层。远程 SSH 连接、Linux/macOS 原生交互和滚动句柄覆盖场景不属于此次手工验收范围。


## 20-codebase-audit-2026-11-23.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/20-codebase-audit-2026-11-23.md)

- 基线有 174 个 Git 跟踪文件，其中 C++ 源/头 73 个、Python 24 个；`tools/probe/` 有 61 个 C++ 文件。这些是规模统计，不是覆盖率。检查了目录与构建依赖，重点阅读核心实现、六个示例、三个 SSH 支持头、工作流、测试入口、工具及网站实现；未逐行审计内嵌第三方前端分发文件和系统库。
- 核心 `aino.hpp` 为 17,887 行，SSH 客户端 4,156 行、SSH 核心 3,082 行、函数查看器 2,355 行、Gallery 2,092 行。单文件分发与逻辑模块划分是两件事，不能仅凭文件长度判定架构错误。
- 证据分为：**确定**（源码存在明确错误路径，或本机已观察到）、**风险**（后果依赖输入、资源或时序）、**建议**（未证明有正确性错误）。严重程度与证据强度分别记录。
- 遵循 `AGENTS.md`，此次不是发布验证，**未运行 CTest、回归探针、批量验证脚本、网络传输或性能基准**。没有新的 CPU、延迟、吞吐、内存峰值或跨平台截图结论。
- Windows 使用 MSVC 19.51.36247、Windows SDK 10.0.26100.0、CMake 4.4.0-rc1、Ninja 1.13.2。`build/audit-20261123` 配置 `AINO_BUILD_TESTS=OFF`、`AINO_BUILD_SSH=ON`，六个示例全部 Release 编译/链接成功。SSH 使用本机既有依赖，未重新下载或审计第三方源码。
- `tools/msvc_build.py` 原命令配置失败，改用环境中实际存在的 Ninja 后完成编译；依赖记录暴露了 H03。另在 `build/audit-20261123-en` 设置 `VSLANG=1033` 后单独编译 Gallery，仍未登记头文件依赖。构建日志和依赖输出保留在后一个目录，构建产物均被 Git 忽略。
- 此次仅增加报告及审查索引，不修改运行代码、API、布局、截图或业务数据，也未提交、部署。下述修复是可评审方案，不能解读为已实施。

历史问题已重新核对：CSI 数值饱和、剪切成功后才删除、SFTP 暂存提交、凭据系统保存、SSH 单 I/O owner、有界收发队列、WIC 错误检查、字体重配、帧异常恢复以及 Wayland 后端均已有实现，不再照抄旧报告为未修复项。其运行验收仍应以发布记录为准。

```mermaid
flowchart TD
    App[应用业务状态与文件内布局] --> Window[Window / 多窗口调度与 deadline]
    Window --> Ui[Ui / 立即模式交互与布局]
    Window --> Native[Win32 / X11 / Wayland / Cocoa]
    Worker[业务后台线程] --> Wake[WakeSignal]
    Wake --> Window
    Ui --> State[状态作用域 / 焦点 / 编辑 / 浮层]
    Ui --> Canvas[Canvas / CPU 图元与合成]
    Ui --> Text[TextRenderer / 测量与字体缓存]
    Text --> Fonts[GDI / FreeType与fontconfig / CoreText]
    Canvas --> Native
    SSH[SSH 应用协调] --> Engine[Engine / 命令队列与单 I/O owner]
    Engine --> Protocol[libssh2 / 可选密码后端]
    Engine --> Files[ssh_files / 本地持久化与主机记录]
    SSH --> Vault[ssh_credentials / 系统凭据]
    SSH --> App
```

SSH 是独立的可选应用，不进入 GUI 核心。认证后的协议操作由 Engine 的一个线程驱动，连接/目录/传输生产者通过命令队列提交，界面读取快照。这比多线程持会话锁执行网络操作更合理；本轮没有把旧的锁内 20 秒等待问题重新当作当前实现。

“零依赖”应准确区分：核心不要求第三方 UI 或图像库的开发包；仍使用系统库。Linux 文字、图片、图标和 Wayland 能力通过动态库实现，运行环境仍需安装相应运行库。SSH、Python 诊断工具、官网渲染依赖和 Figma 资料提取工具各有独立依赖，不能算成核心依赖，也不能无条件删除。

- **交互契约没有集中落实。** `interact()` 只拦鼠标/命中，已聚焦编辑器继续直接读取原始输入，导致测量和禁用状态漏洞（H01、M01）。应集中检查编辑资格，而不是逐个页面绕开。
- **平台能力与共同 API 不完全一致。** DPI、旋转文字、输入法上下文、同步剪贴板等仍有差异，缺少可查询的能力结果。
- **应用和诊断访问内部实现。** Gallery 使用内部浮层层级、焦点 ID 和画布；SSH 使用原生拖放接收器。它们揭示真实能力缺口，但不应把整个 `Impl` 变为稳定扩展协议。
- **资源预算有多个作用域。** 字体、文本、撤销、图标和后备缓冲各自限额，尚无窗口/进程总量及统一观测。单项有界不等于总量有界。
- **大型示例职责开始拥挤。** SSH 的配置语法、凭据事务、会话、终端和页面集中；Gallery 的清单与枚举区间共同决定分派；函数缓存键依靠位置约定。需要随相关功能修改逐步整理，不能为缩短文件新增通用应用框架。

```text
| SSH Engine / Terminal | 单 owner、有界命令与字节队列、背压、暂存提交、错误反馈明显改善 | H02、M02、M03、M08；本地磁盘 I/O 仍在 owner 上影响终端延迟 |
| SSH 配置 / 文件 / 凭据 | 配置原子替换、TOFU、DPAPI/Keychain/libsecret，旧记录迁移有保留和回滚 | M04、M05、M10；跨进程并发、断电持久性及 ACL/xattr 仍是明确边界 |
```

定位：`examples/ssh_core.hpp:2010` `Engine::wait_sock()`，尤其 `:2021`、`:2022` 的 `FD_SET(fd, ...)`；连接在 `:294` 起创建 socket 后调用此等待路径。

Linux/macOS 的 `fd_set` 是固定容量，socket 描述符大于等于 `FD_SETSIZE` 时 `FD_SET` 不提供安全扩容。代码既未检查范围，也未使用 `poll()`；应用先打开较多文件/连接再启动 SSH 即可进入非法索引路径。Windows 的 fd_set 表示不同，不应把同一数字条件套到 Windows。

```text
| M02 / 确定 | `ssh_core.hpp:2695` 保存 `app_cursor_`，但没有查询/使用；`ssh_client.cpp:1965` 用 `alt_screen()` 选择箭头键序列。DECCKM 与备用屏独立，主屏开启应用光标或备用屏关闭该模式时会发送错误序列 | 增补 Terminal 的模式查询，按模式编码箭头；分别验证主/备用屏 × 应用/普通模式，不能删除备用屏功能 |
| M03 / 确定 | `ssh_core.hpp:2415` 的组合字符分支定义编码 lambda 后 `(void)enc`，只设置 attr 的 0x80 位；Cell 只存单码点，绘制/复制没有消费该标记。`e` 加 U+0301 的音标会丢失，注释却说已追加 | 为非空组合序列设计有界存储及绘制/复制路径，或先准确标注限制。不能单删空 lambda 后宣称 Unicode 已完整；发布时覆盖组合符、宽字符、ZWJ 与复制 |
| M04 / 确定 | `ssh_client.cpp:387` `JsonScan::skip()` 按相同括号计数，不识别字符串和转义；未知字段值中的 `}`/`]` 能提前结束。`:434` loader 在解析失败后仍返回部分结果；`:539` 保存没有“原配置完整”前置条件，后续保存可能覆盖未读条目 | 无依赖地做 token-aware skip，返回解析状态/错误位置；损坏配置保留原文，普通保存不得静默覆盖。先隔离配置事务职责，保留旧密码迁移与导入只读语义 |
| M05 / 确定编码路径不一致 | `aino.hpp:1644` 用窄 `fopen` 读取 UTF-8 font_path；Windows 字体注册走宽 API。中文路径下可能注册成功却读不到家族名。`ssh_files.hpp:306/311` 用窄路径检查/读主机记录，而原子写入采用 `u8path`；`home_dir():56` 的环境路径也未统一转换 | 明确所有应用字符串为 UTF-8，Windows 文件路径在边界统一转宽；从宽环境接口取得目录。覆盖中文用户名、字体目录、主机记录和配置导入；不改现有用户目录位置 |
| M08 / 风险，已有历史边界 | `ssh_core.hpp:283` 同步 `getaddrinfo` 无应用可取消句柄；`ssh_client.cpp:1196` shutdown join 连接线程，`:2725` 退出等待 retired。socket shutdown 不能中断 DNS，慢解析会拖延退出，逐个 shutdown 还可能累加 | 优先向所有会话同时发 stop，再统一回收；异步 DNS 用明确拥有者和期限，不分离捕获 Session 的线程。记录 DNS、磁盘同步和网络取消各自边界，不承诺所有退出均在 2 秒内 |
| M10 / 确定同步调用，延迟属风险 | `ssh_client.cpp:508` 恢复系统凭据、`:587` 保存所有记住密码的 profile、`:609` 清旧凭据，都调用同步系统接口；`:2774` 保存发生在 UI 路径。Keychain/libsecret 解锁或每次全量重存会卡住所有窗口 | 事务在可 join 的工作上下文执行，UI 展示状态；复用未变的凭据引用，仅重存变化项。保留当前“配置提交成功才删除旧凭据”的顺序和失败回滚 |
| M11 / 确定覆盖缺口 | `cmake/Tests.cmake:66` 注册 ssh_ui 默认离线；`example_ui_probe.cpp:483` 的网络场景须 `--local-transfer`；发布 `regression.yml` 没有启动本地 SSH 服务或传该参数。现有发布流程不自动验收新增 owner/取消/暂存协议 | 发布阶段为隔离本地服务器增加有超时的端到端任务，慢网/断线/提交回复丢失另覆盖；日常仍只编译。普通 CTest 通过不能代表网络正确 |
```

```text
| L01 / 确定局部冗余 | `aino.hpp:3932/4383` focus_consumed 仅定义和重置；`:5956/5964/5966` acc 写入后只 `(void)`；`:1540` 无长度 UTF-8 decoder 在仓库无调用；`tools/regress.py:57/96` want_tail 及期望字符串已不参与判定；`ssh_client.cpp:1960` nav 恒 true | 清局部无读状态、无效参数和过时元数据；内部 helper 先检查下游对 detail 的非契约依赖。`app_cursor_` 属缺失功能状态，不能当无用字段删除 |
```

```text
| P1 本地 I/O 占用 SSH owner：`xfer_step():1235`、`finish_transfer():1834` | owner 执行 fread/fwrite/fflush/fsync，慢盘期间终端协议也等。先测延迟；需要时增加有界双缓冲，由文件生产者处理磁盘，owner 只消费协议块 | 增加内存和退出状态复杂度；保证取消、长度核对、同步后提交和缓冲寿命，不能把字节入队当传输成功 |
```

验证口径应固定窗口像素数、DPI、主题、字体、机器、构建选项和 CPU 分母；分别记录空闲、同控件内移动、跨控件移动、拖动、滚动、输入法、动画、多窗口和 SSH 大输出。关注进程 CPU、唤醒次数、p50/p95/p99 输入至呈现延迟、峰值 RSS/GDI/FD、队列水位与丢帧。历史文档中的微秒数不能当成本版本成绩。

```text
| `line_text/selected_text` 和客户端多份 UTF-8 编码逻辑 | 编码实现重复，容易修一处漏一处；UI 核心另有长度/严格度不同的 decoder | 优先 SSH 内部统一编码；不把不同容错语义强行合为一个函数，不引入通用工具大文件 |
```

- 编辑：修 H01/M01 后统一编辑命令资格、焦点、撤销事务；测量只输出尺寸。布局测量和实际绘制边界都应验证。
- 终端：修 DECCKM 与组合字符；当前缩放明确截断而不 reflow，整目录传输、断点续传、SSH agent 尚未提供。不要把有限 VT/xterm 子集描述为完整终端兼容。
- 平台：Cocoa 的 IME surrounding text/选区能力有限；Wayland 文档已明确没有上下文删除、预编辑内部选区和触屏。它们是能力边界，不一律升格为崩溃缺陷。
- 原生系统交互：通用键盘遍历、按钮键盘激活、系统无障碍桥接仍缺；旋转文字跨平台不一致。优先补桌面工具的基本可操作性。

异常恢复已有 frame ScopeExit，不能再报“所有帧异常均不恢复”。但原生创建/图片/图标中的裸句柄和失败路径尚未统一，宜逐平台补内部 RAII。应用线程必须先退出再销毁窗口；SSH 正常退出路径已有等待，不把其 detached retire 单凭写法判为必然 use-after-free。重点是 DNS 等等待是否能完成，以及异常退出能否保持同一关闭契约。

```text
| 集成 | 原生 smoke/pixels/wake、部分 GUI/SSH 离线 | M11；外部消费项目 install/export、多编译单元和 H03 依赖提取需列为发行工程检查 |
```

没有代码覆盖率、压力稳定时长或 sanitizer 的本轮数据，因此不打“覆盖率 90%”或“无内存泄漏”之类分数。SSH 密码库与前端依赖未做完整 CVE 审计；版本固定和校验和是已有措施，还需要维护升级节奏。

```text
| SSH 配置事务隔离 | 将解析/验证/序列化/迁移结果形成独立职责，凭据提交与回滚围绕明确结果执行 | 样式仍在 `ssh_client.cpp`；保留旧记录、只读导入、错误提示；不引入强制 JSON 依赖 |
```

这些是分批方案，不建议一次提交完成。尤其 SSH I/O 双缓冲、跨平台文字布局、无障碍和损伤绘制须先有小设计、预算与验收表，再实现。

```text
| **公开的轻量拖放 P2** | SSH 已在 Windows/Wayland 访问内部接收器，有真实复用需求。先提供文件 URI/路径的 typed receiver、可接受区域、动作和生命周期契约，再补平台适配 | 中；业务应用免接触 native/Impl；须说明未支持的平台，不保证同步完成上传 |
| **可靠 SSH 示例增强 P2** | 先补现有终端、凭据和实传验收，再按需求加 agent 认证、可控递归传输/冲突策略 | 中至高；提供可信的真实应用参考。与 GUI 核心隔离，续传需独立源一致性设计 |
```

## platform-validation.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/platform-validation.md)

- MSVC Release 编译六个示例通过，CRT 链接告警消除；安装后的 `find_package` 外部项目编译与链接通过。
- 受影响探针只编译，未运行 CTest、回归脚本或性能基准。Windows 实窗检查 Gallery/SSH 深浅主题和最小尺寸；Gallery 素材创建、取消、重新打开与父页面回填可用。
- 本机未验证 Linux/macOS 原生后端、真实系统凭据互通、跨应用剪贴板、慢网实传或断电恢复。
- 日常 push/PR 只构建；完整回归在发布或手动发布验收时运行。工作流改动未触发远端 CI。
- X11 同步读取剪贴板最多等待 2 秒，期间仅服务剪贴板协议；不是异步 API。Cocoa IME surrounding-text 和无障碍仍需后续完善。
- 已检查侧栏设置与图元示例的深浅主题、默认与最小窗口截图；滚动区域顶部的屏外内容需滚动查看，不以截图裁切代替可达性检查。

- Windows：MinGW Release 构建，包含可选 SSH 示例和 CTest 探针；原生窗口测试使用当前桌面。
- Windows 多窗口：先增加同线程 sibling 关闭案例并复现失败，再移除 `WM_CLOSE` 中的线程级退出消息；测试同时保留宿主显式退出消息检查。
- Linux：在现有 WSL Ubuntu 中独立编译、运行 `ssh_files_probe`，覆盖文件错误、符号链接及 3 GiB 稀疏文件；没有验证 X11 窗口、系统输入法或剪贴板。
- macOS：没有原生运行环境；本轮修改不能记为 macOS 运行通过。
- GitHub Actions：已配置三平台 push/PR 回归；本地提交没有触发远端运行，不把配置存在写成 CI 已通过。
- SSH 依赖：修正本地 WinCNG 构建选项，启用 ECDH 后对实际 OpenSSH 10.2 服务器握手成功；CTest 包含不联网的 `ssh_crypto` 算法能力检查。
- SSH 登录专项：根据用户提供的目标和凭据，使用实际 Engine 与静态依赖，核对已有主机密钥后完成用户密码认证、PTY shell 创建及 SFTP 初始化，读取远程 home 成功；修复后的完整客户端终端和文件列表通过实际运行截图确认。凭据仅用于本地验证进程的标准输入及测试客户端的子进程环境，未写入源码、文档或提交；未执行上传、下载、取消或大文件传输。
- Windows SSH 发布：w64devkit 静态构建及真实 PE 导入表检查通过，只依赖系统 DLL；仅 EXE、系统 PATH 的隔离启动自检通过。MSVC 的客户端与依赖构建统一 `/MT`，该工具链本轮未原生构建。
- SSH 工作区：Windows 原生窗口离线样本覆盖深浅主题、1320×820 / 980×600 逻辑尺寸、96/144 DPI 事件路径和 4 种工作区状态；检查实际截图及长文字像素边界。DPI 检查通过注入窗口事件完成，不等于真实多显示器验收。外部配置编辑入口、侧栏、标签焦点、文件末项可达性和中文本地路径有回归覆盖；Linux/macOS 选择器及布局尚未原生验收。
- 测试隔离：曾因只设置 USERPROFILE 导致 SSH 界面测试覆盖实际用户配置，详见 [13 批次 12](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/reviews/13-project-review.md)。现改为显式 AINO_SSH_HOME，并在任何写入前验证路径；前后文件哈希确认修复后的测试未改动现有用户文件。历史被覆盖内容尚未恢复。

## v0.5.4.md

[原始报告](https://github.com/sudoevolve/aino/blob/35ef7075b39ffd9fcaea9f3881a5012d13ecba70/docs/releases/v0.5.4.md)

```text
| SSH Engine 可写传输引用及路径/指纹引用查询 | `transfer_snapshot()/cwd_snapshot()/fingerprint_snapshot()` 值快照；不暴露原生句柄 |
```

```text
| M11 | 发布工作流自动启动隔离本地 SSH 服务，检查协议、文件内容、取消、错误和提交后的状态 |
```

性能改动还包括：光标命中按一次布局生成位置，替代逐前缀测量；终端滚动旋转行容器；缓存预算超限后一次排序淘汰，替代反复全表查找；每个 SSH 会话复用一个磁盘线程，在文件读写和同步期间继续服务终端。

- Windows：MSVC 19.51、Windows SDK 10.0.26100、Release `/MT`，六个示例编译通过，CTest 38 项通过；实际 Gallery 交互 19 项通过。
- Linux：Ubuntu 24.04 / GCC 13.3 / Xvfb，六个示例编译通过，CTest 20 项通过。延迟 120ms 的 X11 选区 owner 场景中，其他窗口继续绘制。
- SSH：隔离回环服务器使用 Python 3.14 / Paramiko 4.0.0。协议及实传 28 项，另验静默对端握手取消 2 项；Windows 再验客户端及传输 110 项。POSIX 使用高于 1088 的 socket 描述符。
- Linux Terminal 使用 AddressSanitizer + UndefinedBehaviorSanitizer，组合字符、极端 CSI、备用屏和选择复制检查通过。
- MSVC Ninja 的 Gallery 对象依赖记录包含 `../../aino.hpp`；最终增量构建正确报告无需重编。构建成功不再代替头依赖核对。
- 实际截图：番茄钟深浅主题 × 880×600 / 720×520 × 144 / 192 DPI；SSH 深浅主题 × 1320×820 / 980×600 × 96 / 144 DPI，布局与实际文字像素检查通过。
- 网站文档打包、CMake 安装导出及独立 `find_package(aino 0.5.4 EXACT)` 消费项目编译运行通过；六个 Windows 程序的导入表只包含系统 DLL。
- 代码提交 `444ecca2b720f3ae8297608970d0286546b6ad2d` 的 [Build](https://github.com/sudoevolve/aino/actions/runs/45162917459)、[CI](https://github.com/sudoevolve/aino/actions/runs/45162926923)、[Regression](https://github.com/sudoevolve/aino/actions/runs/45162920945) 全部通过。远端 CTest：Windows 38、Linux/X11 20、macOS/Cocoa 20、Wayland/Weston 5；三平台真实 SSH/SFTP 与握手取消检查均通过。发行前仅补充文档验收记录，运行源码与该提交一致。

本机最初使用发行版 Paramiko 2.12.0 时与系统 libssh2 1.11.0 的组合出现 MAC 校验失败；换用发行流程固定的 Paramiko 4.0.0 后通过。没有为旧测试服务器增加算法降级分支；这组结果不代表所有 SSH 服务端组合都已验收。
