# aino SSH

使用 [aino](https://github.com/sudoevolve/aino) 编写的桌面 SSH / SFTP 客户端，支持 Windows、Linux（X11 / 原生 Wayland）和 macOS。

- 多会话标签、连接搜索、OpenSSH / VSCode 配置导入。
- VT100 / xterm 终端、CJK、真彩色、回滚、复制粘贴。
- 远程目录、文件搜索、上传队列、下载、重命名和删除。
- 主机密钥校验和系统凭据保护；传输先暂存、校验，再替换目标。
- CPU 绘制、深浅主题，网络和文件工作在后台执行。

![连接管理](screenshots/ssh-connections.png)

![终端与远程文件](screenshots/ssh-workspace.png)

## 构建

需要 C++17、CMake 3.15+ 和 libssh2。aino 头文件已固定在 `third_party/aino/`，普通克隆不需要子模块，也不会在配置时下载 UI 库。

### Windows / MSVC

在 x64 Developer PowerShell 中安装好 Python、CMake、Ninja 后执行：

```powershell
git clone https://github.com/sudoevolve/aino-ssh.git
cd aino-ssh
./tools/prepare_msvc_deps.ps1
cmake -S . -B build
cmake --build build --config Release --target aino_ssh
./build/Release/aino_ssh.exe
```

依赖脚本按 SHA-256 校验 libssh2 1.11.1 / mbedTLS 3.6.2 的源码，构建与客户端一致的 `/MT` 静态库。只想使用本地源码时，参见[手动依赖构建](docs/building.md)。

### Linux / X11

```sh
sudo apt-get install g++ cmake libx11-dev libssh2-1-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
./build/aino_ssh
```

原生 Wayland 使用 `-DAINO_WAYLAND=ON`，不需要 X11 开发头文件。桌面运行时还需要字体、图像及 Wayland 系统运行库；Linux 记住密码需要 libsecret 服务可用。

### macOS

```sh
brew install cmake libssh2
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix libssh2)"
cmake --build build --parallel 2
./build/aino_ssh
```

## 使用与开发

[使用说明](docs/usage.md) · [构建与发布验收](docs/building.md) · [功能边界](docs/platform-status.md)

保留原有 `~/.aino_ssh` 配置及 `AINO_SSH_HOME` 环境变量，拆分仓库不会迁移或清空用户连接、主机记录和凭据。目录传输、断点续传及 POSIX ACL/xattr 完整保留尚未提供。

日常 CI 只编译；发布和手动验收才执行回归。`-DAINO_BUILD_TESTS=ON` 可以编译本地文件、协议、终端与 Windows 界面夹具。

## 来源与许可

从 [sudoevolve/aino](https://github.com/sudoevolve/aino) 的 `35ef7075b39ffd9fcaea9f3881a5012d13ecba70` 拆出，保留原作者署名与 Apache-2.0 许可证。UI 库来源和固定版本见 [UPSTREAM.md](third_party/aino/UPSTREAM.md)；libssh2 / mbedTLS 的许可证由各自上游提供。

拆分前涉及客户端的审查与验证摘录见[历史记录](docs/history.md)，当前能力以使用说明和平台边界为准。
