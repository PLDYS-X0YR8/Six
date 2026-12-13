# Six文档
本文档作为Six alpha v0.1.0版本的说明文档。
       
## 目录

0. [项目介绍](../README.md)

1. [历史/里程碑](./History.md)

2. [快速开始](#2-快速开始)

3. [核心架构](#3-核心架构)

4. [后续计划 (TODO)](#4-后续计划-todo)
       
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