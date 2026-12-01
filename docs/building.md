# 构建与发布验收

日常只编译受影响目标；回归探针、CTest 与网络检查仅用于发布验收。

MSVC x64 的依赖准备：将 libssh2 1.11.1 和 mbedTLS 3.6.2 源码分别解压到
`build/third_party/libssh2-1.11.1` 与 `build/third_party/mbedtls-3.6.2`，
确认其中分别包含 `include/libssh2.h` 和 `library/*.c`。然后在仓库根目录的
**x64 Native Tools / Developer PowerShell** 中执行（需 CMake 和 Ninja）：

```powershell
python tools/build_mbedtls_static.py
$deps = (Resolve-Path build/third_party).Path
cmake -S "$deps/libssh2-1.11.1" -B "$deps/l2mbed" -G Ninja `
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON `
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_ZLIB_COMPRESSION=OFF `
  -DCRYPTO_BACKEND=mbedTLS -DCMAKE_POLICY_DEFAULT_CMP0091=NEW `
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
  "-DMBEDTLS_INCLUDE_DIR=$deps/mbedtls-3.6.2/include" `
  "-DMBEDCRYPTO_LIBRARY=$deps/mbedtls-3.6.2/mbedtls_all.lib"
cmake --build "$deps/l2mbed" --config Release
cmake -S . -B build
cmake --build build --config Release --target aino_ssh
```

`build/` 是构建目录，不属于核心库分发；仓库不自动下载 SSH 依赖。安装好依赖后，
`python tools/build_ssh.py app` 也可构建客户端，`term` 构建终端解析探针，`ui` 构建界面探针。
`--asan` 使用当前 MSVC 工具链的 ASan x64 运行库，并复制到 EXE 旁。
发布构建的 libssh2、mbedTLS 与客户端统一使用 `/MT`；已有 `/MD` 依赖必须按上述命令
重新构建，不能混用 CRT。`--asan` 仍需要对应的 ASan 诊断运行库，不作为单文件发布产物。

MinGW 使用 libssh2 的 WinCNG 后端时，面向 Windows 10 及以上系统须显式启用
`-DENABLE_ECDSA_WINCNG=ON`，以编入 ECDH 密钥交换。仅有源码中的算法优先级列表
不会为依赖库增加算法；未启用时可能能编译、开窗，却无法与目标 SSH 服务器协商。
例如对已解压的 libssh2 1.11.1，使用 MinGW 工具链配置：

```powershell
cmake -S "$deps/libssh2-1.11.1" -B "$deps/l2wincng" -G "MinGW Makefiles" `
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON `
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_ZLIB_COMPRESSION=OFF `
  -DCRYPTO_BACKEND=WinCNG -DENABLE_ECDSA_WINCNG=ON
cmake --build "$deps/l2wincng" --parallel 2
```

主项目使用 `AINO_LIBSSH2_INCLUDE_DIR` 和 `AINO_LIBSSH2_LIBRARY` 指向该库的头文件目录和
静态库文件。启用测试时，CTest 的 `ssh_crypto` 会检查实际链接库是否具备
Curve25519/ECDH，不连接服务器，也不访问用户配置或凭据。此项通过仍不能代替真实握手和认证。

Windows 单文件发布可使用提供完整静态运行时的 MinGW（例如已安装的 w64devkit）。
在新的构建目录中指定工具链，依赖库也用同一工具链构建；仅修改当前 PowerShell 的 PATH：

```powershell
$mingw = 'C:/Tools/w64devkit/bin'
$env:PATH = "$mingw;" + $env:PATH
$deps = (Resolve-Path build/third_party).Path
cmake -S "$deps/libssh2-1.11.1" -B "$deps/l2wincng-static" -G 'MinGW Makefiles' `
  "-DCMAKE_C_COMPILER=$mingw/gcc.exe" "-DCMAKE_MAKE_PROGRAM=$mingw/mingw32-make.exe" `
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON `
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_ZLIB_COMPRESSION=OFF `
  -DCRYPTO_BACKEND=WinCNG -DENABLE_ECDSA_WINCNG=ON
cmake --build "$deps/l2wincng-static" --parallel 3
cmake -S . -B build/ssh-static -G 'MinGW Makefiles' `
  "-DCMAKE_CXX_COMPILER=$mingw/g++.exe" "-DCMAKE_MAKE_PROGRAM=$mingw/mingw32-make.exe" `
  -DCMAKE_BUILD_TYPE=Release -DAINO_STATIC_EXE=ON -DAINO_BUILD_TESTS=ON `
  "-DAINO_LIBSSH2_INCLUDE_DIR=$deps/libssh2-1.11.1/include" `
  "-DAINO_LIBSSH2_LIBRARY=$deps/l2wincng-static/src/libssh2.a"
cmake --build build/ssh-static --parallel 3
ctest --test-dir build/ssh-static --output-on-failure
```

`AINO_STATIC_EXE=ON` 在静态运行时不完整时直接报错，不再自动回退为 EXE 加 DLL。
MinGW 的 SSH 产物在构建后及 `ssh_static_runtime` 测试中检查实际导入表，只允许 Windows
系统 DLL；`libwinpthread`、libstdc++、libgcc 或第三方加密 DLL 都会使检查失败。

后台传输的定向检查使用仓库自带的本地服务器。测试工具另需 Python `paramiko`，
仅用于检查，不是客户端运行依赖。在终端 A 启动：

```powershell
python tools/dev_ssh_server.py --port 2228 --root build/ssh-session-server
```

在终端 B 编译并运行；`ssh_ui_probe` 自行创建并检查专用临时目录，退出时清理：

```powershell
python tools/build_ssh.py ui
.\build\ssh_ui_probe.exe --local-transfer 2228
```

该检查只连接 `127.0.0.1`，使用 `demo/demo`；测试后在终端 A 按 `Ctrl+C` 停止服务器。
客户端需要独立的配置目录时，可显式设置 `AINO_SSH_HOME`，它同时重定向连接配置、
主机密钥记录、下载目录偏好和 `.ssh/config`；未设置时仍使用当前用户的目录。
仅修改 `USERPROFILE` 无法覆盖 Windows 系统账户 API 返回的主目录，不应用于测试隔离。
