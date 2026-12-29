## 基础环境
* 基于mingw-w64的环境位于 D:\tools\dev\MinGW\msys64\mingw64
* 基于mingw-w64的clang-x86_64 位于 D:\tools\dev\MinGW\msys64\clang64
* 基于mingw-w64和clang-x86_64的qt6-static 位于 D:\tools\dev\MinGW\msys64\clang64\qt6-static
* cmake 位于 D:\tools\dev\cmake
* lazarus位于D:\tools\dev\lazarus\，free pascal编译环境也位于该目录下
* mORMot2位于 D:\tools\dev\mORMot2
* Visual Studio 2026 x64环境需要运行 D:\tools\dev\ide\Community\VC\Auxiliary\Build\vcvars64.bat 
* 基于Visual Studio 2026的clang位于 D:\tools\dev\clang
* D:\tools\dev\JetBrains\CLion\bin\lldb\win\x64\bin\lldb.exe


## 项目要求
* 凡是能编译成可执行文件的项目必须最小生成，尽可能减少生成的目标文件体积
* 凡是能编译成可执行文件的项目尽可能静态链接，运行时尽可能不需要任何runtime dll
* 尽可能保证项目的可移植性
* 绝对禁止新增的代码中出现只有msvc专有的数据类型和类、方法、函数、库比如 CString LPCTSTR LPCSTR mfc等如果旧代码中有使用应该逐渐修改减少使用，直到完全清理msvc特征
* 绝对禁止新增的代码中出现boost相关的类、方法、函数、库，如果旧代码中有使用应该逐渐修改减少使用，直到完全清理boost特征
* 绝对禁止以制作兼容包方式修改代码，应以原生方式修改代码
* 保证良好的可移植性，任何平台独有的函数用标准/通用的函数或代码，已经使用的平台独有的函数应逐渐重构
* 未经明确许可不能引入其他库
* 绝对禁用C++的高级特征，比如Lambda表达式、模板元编程、运算符重载、虚函数、多重继承、RAII等及其他高级特征，已经在用的应该逐渐重构
* 任何重构功能都绝对不能负面影响上传和下载功能，也绝对不能负面影响稳定性
* 大型任务结束使用【一号链接】【magnet:?xt=urn:bitprint:PJRBGAZHZYSWFJJTGK7G7CINPOG4ACXM.B6YEYQHF2K4UMSFFWR4MVK6MTUTQ52MXRMTQVJA&xt=urn:ed2khash:e465db484c7ee2f5737af018b92a5e69&dn=Shareaza_2.7.10.2_x64.exe&xl=7437220】验证功能
* 绝对不能自建兼容封装作为最终交付，但作为中间状态能允许，必要的时候用原生方法
* 【二号链接】【magnet:?xt=urn:btih:55d51d75bb21ef9fc848e5f54885e30920b99611&xt=urn:ed2khash:353e01d6c4f6fbe312e18b62334754d3&dn=zh-cn_windows_11_business_editions_version_26h2_updated_dec_2026_arm64_dvd_700bcea0.iso&xl=9294610432】此链接不自动启动，一般手动指定测试
* 验证功能成功后提交git或svn
