# Shareaza vcpkg 集成说明

本项目已集成 **Visual Studio 内置(MSVC 集成)的 vcpkg**,采用 **manifest 模式**管理第三方依赖(当前仅 boost 头文件模块)。

## 一、集成架构

| 文件 | 作用 |
|------|------|
| `vcpkg.json` | vcpkg manifest:声明依赖与基线(仓库根,对整个解决方案生效) |
| `Directory.Build.props` | 开启 `VcpkgEnableManifest=true`,并让 `VcpkgRoot` 指向 VS 自带 vcpkg |
| `%LOCALAPPDATA%\vcpkg\vcpkg.user.props/.targets` | `vcpkg integrate install` 生成的 user-wide 集成,由 MSVC 工具链自动导入 |

### 工作原理(无需改动任何 vcxproj)

1. VS 2026 (v18) 的 MSVC 工具链在 `Microsoft.Cpp.Common.props` 中按 `VCLibPackagePath`
   (`%LOCALAPPDATA%\vcpkg\vcpkg.user`)自动导入 props/targets —— 这是
   `vcpkg integrate install` 的产物(执行过一次即可,重装 VS 后需重跑)。
2. 它导入 VS 自带 vcpkg 的 `VC\vcpkg\scripts\buildsystems\msbuild\vcpkg.props/.targets`。
3. `Directory.Build.props` 对解决方案下**所有工程**自动生效(MSBuild 约定),开启
   manifest 模式后,构建前自动执行:
   ```
   vcpkg install --triplet <x86-windows|x64-windows>
       --x-manifest-root=G:\Shareaza\
       --x-install-root=G:\Shareaza\vcpkg_installed\<triplet>\
   ```
4. include/lib 路径自动注入 `ClCompile`/`Link`/`Lib`,增量构建用
   `.msbuildstamp-*.stamp` 判断跳过。

### VS 自带 vcpkg 特性

- 位于 `$(VsInstallRoot)\VC\vcpkg`(bundle 模式,**只支持 manifest**,classic 模式禁用)。
- 依赖从 GitHub 的 microsoft/vcpkg registry 按 `builtin-baseline` 解析,工具
  (git/PowerShell/cmake/7z)缓存于 `%LOCALAPPDATA%\vcpkg\downloads`。
- 安装树经二进制缓存(`%LOCALAPPDATA%\vcpkg\archives`)加速。

## 二、日常使用

### 添加/修改依赖

编辑仓库根 `vcpkg.json` 的 `dependencies`,然后正常构建即可;或手动预装:

```powershell
& "$env:VsInstallRoot\VC\vcpkg\vcpkg.exe" install --triplet x86-windows
& "$env:VsInstallRoot\VC\vcpkg\vcpkg.exe" install --triplet x64-windows
```

(`$env:VsInstallRoot` = `D:\tools\dev\ide\Community`)

### 查看已装内容

```powershell
G:\Shareaza\vcpkg_installed\x86-windows\x86-windows\include   # 头文件
G:\Shareaza\vcpkg_installed\x86-windows\x86-windows\lib       # 静态库
G:\Shareaza\vcpkg_installed\x86-windows\x86-windows\bin       # DLL
```

> 注意:MSBuild 集成把安装根设为 `vcpkg_installed\<triplet>\`,再按 triplet 建
> 子目录,形成 `<triplet>\<triplet>\` 双层结构 —— 这是 VS 2026 集成的既有行为,
> 构建实际使用的就是这一份;`vcpkg.json` 变更后 MSBuild 会自动同步。

### 临时关闭 vcpkg

```
msbuild ... /p:ShareazaEnableVcpkg=false
```

或在 VS 项目属性中为单个工程设 `VcpkgEnabled=false`。

### 重装 VS 后恢复集成

```powershell
& "D:\tools\dev\ide\Community\VC\vcpkg\vcpkg.exe" integrate install
```

## 三、当前依赖与原因

`StdAfx.h` 引用的 boost 模块(array/bind/checked_delete/ptr_container/shared_ptr/
type_traits/utility)由下列 port 提供(其余为传递依赖):

```
boost-array  boost-bind  boost-core  boost-ptr-container
boost-smart-ptr  boost-type-traits  boost-utility
```

**不入 vcpkg 的项**(均为仓库内 vendored 源码工程,自行编译):

- `zlibwapi`(zlib 1.2.8 + minizip,ZLIB_WINAPI 调用约定定制)
- `bzlib`、`sqlite3`、`MiniUPnPc`、`GeoIP`、`RegExp`(std::tr1 正则封装)

## 四、已知事项

1. **基线锁定**:`builtin-baseline` 取自 2026-12-02 的 microsoft/vcpkg master
   (`3e4aed9`)。升级依赖 = 换新的 baseline 哈希。
2. **v141 工具集**:仓库 vcxproj 仍为 v141,本机 VS 2026 只有 v145。用
   `/p:PlatformToolset=v145 /p:WindowsTargetPlatformVersion=10.0.26100.0` 覆盖
   可构建;`std::tr1`(RegExp 工程)与 zlib 1.2.8 缺失符号(zlibwapi 工程
   `.def` 列了 1.2.11 符号)在 v145 下报错 —— 均为**预存问题**,与 vcpkg 无关
   (开启/关闭 vcpkg 错误数完全相同)。
3. `vcpkg_installed/` 已加入 `.gitignore`。
