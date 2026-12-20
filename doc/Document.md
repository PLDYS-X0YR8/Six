# Six文档
本文档作为Six alpha v0.1.0版本的说明文档。
       
## 目录

0. [项目介绍](../README.md)

1. [历史/里程碑](./History.md)

2. [快速开始](#2-快速开始)

3. [核心架构](#3-核心架构)

4. [教程](./tutorial/README.md)

5. [后续计划 (TODO)](#5-后续计划-todo)
       
## 2 快速开始

```c++
#include <SixEngine.h>
using Six;
class App:public SApplication{
    bool OnInit() override;
    void OnUpdate() override;
    void OnShutdown() override;
    bool ShouldClose() override;
};

class Log:public SLogger{
    void Clear() override;
	void Send(Six::SLogLevel level, const std::string& content, const std::string& category, const std::string& filename,const std::string& time, int line) override;
	void Send(Six::SLogMessage message) override;
};

bool App::OnInit(){
    // 一些逻辑,在引擎开始时运行
    return true;
}

void App::OnUpdate(){
    // 一些操作
}

void App::OnShutdown(){
    // 一些操作
}

void App::ShouldClose(){
    auto* win = GetWindow();
	return (win && win->ShouldClose()) || !m_running;
}

SApplication* CreateApplication() {
    return new App();
}
SLogger* CreateLogger() {
    return new Log();
}

int main(){
    return Six::RunApplication();
}
```

此代码为一个SixEngine程序的基本代码

## 4 教程

完整的上手教程见 [`tutorial/`](./tutorial/README.md)，共 12 篇：

| # | 章节 | 内容 |
|---|---|---|
| 01 | [快速开始](./tutorial/01-getting-started.md) | 从零跑起第一个 Six 程序 |
| 02 | [Application](./tutorial/02-application.md) | 应用生命周期与主循环时序 |
| 03 | [ECS](./tutorial/03-ecs.md) | 实体组件系统 |
| 04 | [场景](./tutorial/04-scene.md) | 场景文件格式与场景切换 |
| 05 | [物理](./tutorial/05-physics.md) | Bullet 接入与增量回写 |
| 06 | [输入与事件](./tutorial/06-input-and-event.md) | 输入三态与事件总线 |
| 07 | [资产](./tutorial/07-asset.md) | 资产系统与路径解析 |
| 08 | [渲染](./tutorial/08-render.md) | 渲染链与材质网格 |
| 09 | [音频](./tutorial/09-audio.md) | 音频系统 |
| 10 | [其他功能](./tutorial/10-other-features.md) | 工具库与项目配置 |
| 11 | [如何扩展](./tutorial/11-extension.md) | 写自己的组件 / 程序 / 面板 |
| 12 | [引擎约定](./tutorial/12-conventions.md) | 全局约定速查 |
