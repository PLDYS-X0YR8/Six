# SixEngine

<div align="center">
	<!-- ⚠️ 请确保项目根目录下有 images 文件夹，里面放 logo6.png -->
	<img src="Engine/builtins/Icon/logo128.png" width="200" alt="SixEngine Logo" />
	<p align="center">A modern C++ 3D game engine built from scratch.<br>从零手搓的现代 C++ 3D 游戏引擎</p>
	<p align="center">
	    <a href="https://space.bilibili.com/3546939100498791" target="_blank">
	        <img src="https://img.shields.io/static/v1?label=Author&message=Bilibili&color=blue&style=flat-square" alt="Author">
	    </a>
	    <img src="https://img.shields.io/badge/Language-C%2B%2B20-blue?style=flat-square" alt="Language">
	    <img src="https://img.shields.io/badge/Platform-Windows-lightgrey?style=flat-square" alt="Platform">
	    <a href="https://github.com/PLDYS-X0YR8/SiX/blob/main/LICENSE">
	        <img src="https://img.shields.io/github/license/PLDYS-X0YR8/SiX?style=flat-square&color=green" alt="License">
	    </a>
	    <img src="https://img.shields.io/badge/Status-Pre--Alpha-orange?style=flat-square" alt="Status">
	</p>
</div>

## 项目介绍 / Introduce

`SixEngine`是~~一坨我和AI凑一起拉的史~~一个还在开发中的小型3d引擎

## Features / 项目特性

*   **自定义 ECS 架构**：基于 `Entity` / `Component` / `System` / `Program` 彻底解耦的高性能架构。
*   **现代渲染管线**：目前支持 OpenGL，已实现基础 PBR（基于物理渲染）材质与光照。
*   **模型导入**：集成 Assimp，`SMeshLoader` 可直接加载 glTF / FBX / OBJ 等格式网格。
*   **内置编辑器**：深度集成 Dear ImGui，包含 `Hierarchy`、`Inspector`、`Project Setting` 等完整面板。
*   **资产管理系统**：实现基础的 `AssetsManager` 与跨平台路径解析（`SPath`），支持 Json 序列化。
*   **输入系统**：封装了支持平滑插值（Gravity/Sensitivity）的 Input Axis 系统。
*   **物理系统**：目前支持 Bullet，已实现添加刚体及初步物理模拟。
*   **音频系统**：底层为 miniaudio ,能够播放音频

## Platform / 平台支持

*   ✅ **Windows** (当前开发平台)
*   ❌ **macOS** (暂不支持)
*   ❌ **Linux** (暂不支持)

## 集成方式 / Integration

SixEngine 以 **动态库 + 头文件** 的形式提供。两种获取方式：

### A. 下载 Release 包（推荐）

从 [Releases](https://github.com/PLDYS-X0YR8/SiX/releases) 下载 `Engine.zip`，解压后的结构：

```
Engine.zip
├─ Engine.dll              引擎动态库
├─ Engine.lib              引擎导入库（链接时用）
├─ Editor.exe              预编译的编辑器，可直接运行
├─ builtins/               ★ 引擎内置资源，必须和 Engine.dll 同级
│  ├─ Shader/              DefaultShader.vert / .frag
│  └─ Texture/             默认贴图（DefaultTexture / Normal / AO ...）
├─ src/                    引擎头文件（加进包含目录即可）
└─ vendor/                 ★ 第三方头文件（引擎公开头文件依赖它们）
   ├─ glm/glm/  GLFW/  glad/include/  stb_image/  json/  assimp/include/
```

> ⚠️ **`builtins/` 不能少**。运行时 shader 和贴图都从 `Engine.dll` 同级的 `builtins/` 目录加载，
> 缺了不会报错，但材质会全黑（贴图加载失败 → albedo 为空）。
>
> ⚠️ **`vendor/` 也不能少**。引擎公开头文件直接 `#include <glm/glm.hpp>`，
> 少了它外部项目会在编译期报 `C1083: 找不到 glm/glm.hpp`。

### B. 从源码构建

```bash
git clone https://github.com/PLDYS-X0YR8/SiX.git
cd SiX
```

用 Visual Studio 打开 **`SixEngine.slnx`**，平台选 **x64**，构建 `Engine` 工程。
产物输出在 `Engine/out/x64/<Config>/`（`Engine.lib` / `Engine.dll`），
内置资源由 post-build 拷到同目录的 `builtins/`。

打包发布用 `package.ps1`：

```powershell
.\package.ps1                      # 默认 Debug x64 -> Engine/out/x64/Debug/Engine.zip
.\package.ps1 -Config Release
```

> 稳定版本请切到对应的 Tag（如 `v0.1.0`）。

## 配置你的项目

> ⚠️ 引擎公开头文件依赖 `vendor/` 下的第三方库（glm / GLFW / glad / stb_image / json），
> **只加 `src` 会直接报 `C1083: 找不到 glm/glm.hpp`**。
> Release 包里已经带了 `vendor/`，从源码构建的话把 `vendor/` 目录一起拷过去。

#### A. Visual Studio

1. 新建/打开你的项目 → 右键 → **属性 (Properties)**
2. 配置选 **“所有配置” (All Configurations)**，平台选 **x64**
3. **C/C++ → 常规 (General) → 附加包含目录**，添加：
   * `<SixEngine>/src`（或 `<SixEngine>/Engine/src`）
   * `<SixEngine>/vendor/glm`
   * `<SixEngine>/vendor/GLFW`
   * `<SixEngine>/vendor/glad/include`
   * `<SixEngine>/vendor/stb_image`
   * `<SixEngine>/vendor/json`
4. **C/C++ → 语言 (Language) → 附加选项**，添加 `/utf-8`（引擎源码是 UTF-8，不加会有 C4819 警告）
5. **链接器 → 常规 (General) → 附加库目录**，添加存放 `Engine.lib` 的目录
6. **链接器 → 输入 (Input) → 附加依赖项**，添加 `Engine.lib`
7. **把 `Engine.dll` 和 `builtins/` 目录一起拷到你的输出目录**（和 `.exe` 同级）

> 💡 `src/` 里带了 `.cpp` 是为了方便阅读源码。**不要把它们加进你的工程编译**，
> 否则会和 `Engine.lib` 里的符号重复定义。只加包含目录即可。

#### B. CMake

```cmake
cmake_minimum_required(VERSION 3.15)
project(MyGame)

# 1. C++ 标准（SixEngine 需要 C++20）
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 2. SixEngine 路径（按你的实际位置修改）
set(SIX_ENGINE_DIR "${CMAKE_SOURCE_DIR}/third_party/SiX")

set(SIX_INCLUDE_DIRS
    "${SIX_ENGINE_DIR}/src"
    "${SIX_ENGINE_DIR}/vendor/glm"
    "${SIX_ENGINE_DIR}/vendor/GLFW"
    "${SIX_ENGINE_DIR}/vendor/glad/include"
    "${SIX_ENGINE_DIR}/vendor/stb_image"
    "${SIX_ENGINE_DIR}/vendor/json")

# 存放 Engine.lib / Engine.dll 的目录（Release 包解压后就是它自己所在目录）
set(SIX_BIN_DIR "${SIX_ENGINE_DIR}")

# 3. 你的可执行文件
add_executable(MyGame src/main.cpp)
target_compile_options(MyGame PRIVATE /utf-8)

# 4. 链接引擎（Engine.lib 是 Engine.dll 的导入库）
target_include_directories(MyGame PRIVATE ${SIX_INCLUDE_DIRS})
target_link_directories(MyGame PRIVATE ${SIX_BIN_DIR})
target_link_libraries(MyGame PRIVATE Engine)

# 5. 运行时：Engine.dll 和 builtins/ 必须和 .exe 同级
if(WIN32)
    add_custom_command(TARGET MyGame POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SIX_BIN_DIR}/Engine.dll"
            "$<TARGET_FILE_DIR:MyGame>"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${SIX_BIN_DIR}/builtins"
            "$<TARGET_FILE_DIR:MyGame>/builtins"
        COMMENT "Copying Engine.dll and builtins/ next to the executable..."
    )
endif()
```

生成并编译：

```bash
mkdir build && cd build
cmake -G "Visual Studio 18 2026" -A x64 ..
cmake --build . --config Release
```

## 编写测试代码

```cpp
#include <SixEngine.h>   // 伞头已包含 EntryPoint.h，RunApplication() 直接可用

class Game : public Six::SApplication {
public:
    bool OnInit() override {
        // 建窗口（尺寸/标题走项目配置，取不到则用 1280x720 / "SixEngine"）
        if (!CreateMainWindow()) return false;
        return true;
    }
    void OnUpdate() override {
        if (auto* win = GetWindow()) win->OnUpdate();
    }
};

namespace Six {
    // ★ 引擎通过这个自由函数拿到 app 实例，必须实现
    SApplication* CreateApplication() {
        return new Game();
    }
}

int main(int argc, char** argv) {
    return Six::RunApplication();
}
```

> 完整的建场景 / 渲染 / 相机 / 输入示例见 [`Sandbox/`](Sandbox) 与 [`Editor/`](Editor) 两个工程。

## License / 许可证

本项目采用 [Unlicense](LICENSE) —— 公有领域释放，可自由使用、修改、商用。

## 开发日志

无...

## 反馈和问题

请提交[issue](https://github.com/PLDYS-X0YR8/Six/issues)以反馈意见、提出请求或报告 bug。请先搜索以避免重复提交。

你可以通过观看[ItYu5](https://space.bilibili.com/3546939100498791?spm_id_from=333.788.0.0)的视频(其实并没有)来了解此引擎并打赏

## 优势与不足
**优势:**没有优势就是最大的优势
**不足:**你想说什么就说什么吧...

它**不是**一款幻想中的游戏引擎，更不是Unity的平替。它的目标平台不是移动端或 VR，目前他不是为任何游戏制作的

**为什么选择 此引擎：**说实话,你完全没必要品尝这坨没拉完的史



