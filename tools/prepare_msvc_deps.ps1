$Deps = Join-Path $PSScriptRoot '../build/third_party'
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $Deps | Out-Null
$Deps = (Resolve-Path -LiteralPath $Deps).Path
$packages = @(
    @{url='https://www.libssh2.org/download/libssh2-1.11.1.tar.gz'; file='libssh2.tar.gz'; directory='libssh2-1.11.1'; hash='d9ec76cbe34db98eec3539fe2c899d26b0c837cb3eb466a56b0f109cabf658f7'},
    @{url='https://github.com/Mbed-TLS/mbedtls/archive/refs/tags/v3.6.2.tar.gz'; file='mbedtls.tar.gz'; directory='mbedtls-3.6.2'; hash='f4a876b1f6921ad0aefb445f974ef62414d33928640b2c45555c5e64a196a1a8'}
)
foreach ($package in $packages) {
    $archive = Join-Path $Deps $package.file
    if (-not (Test-Path -LiteralPath $archive)) {
        Invoke-WebRequest $package.url -OutFile $archive
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $package.hash) {
        throw "Source checksum mismatch: $archive"
    }
    if (-not (Test-Path -LiteralPath (Join-Path $Deps $package.directory))) {
        tar -xzf $archive -C $Deps
        if ($LASTEXITCODE -ne 0) { throw 'Source extraction failed' }
    }
}
python (Join-Path $PSScriptRoot 'build_mbedtls_static.py')
if ($LASTEXITCODE -ne 0) { throw 'mbedTLS build failed' }
cmake -S "$Deps/libssh2-1.11.1" -B "$Deps/l2mbed" -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON `
    -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_ZLIB_COMPRESSION=OFF `
    -DCRYPTO_BACKEND=mbedTLS -DCMAKE_POLICY_DEFAULT_CMP0091=NEW `
    -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
    "-DMBEDTLS_INCLUDE_DIR=$Deps/mbedtls-3.6.2/include" `
    "-DMBEDCRYPTO_LIBRARY=$Deps/mbedtls-3.6.2/mbedtls_all.lib"
if ($LASTEXITCODE -ne 0) { throw 'libssh2 configure failed' }
cmake --build "$Deps/l2mbed" --config Release
if ($LASTEXITCODE -ne 0) { throw 'libssh2 build failed' }
