#pragma once
#include "spch.h"
#include "Application.h"
#include "AppContext.h"
#include "Timer.h"
#include "Event/Input.h"
#include "Log.h"

namespace Six {
	// 由宿主(Editor / Sandbox)实现:返回该 exe 的 app 实例。
	// 注意这个符号定义在 exe 里(不是 Engine.dll 里),所以 Engine 的头文件只做声明。
	SApplication* CreateApplication();
	SLogger* CreateLogger();
	inline int RunApplication() {
#ifdef _WIN32
		SetConsoleOutputCP(CP_UTF8);
#endif
		STimer timer;
		timer.Init();
		SApplication* app = CreateApplication();

		SAppContext::SetApp(app);
		SAppContext::SetTimer(&timer);

		// ★ 提前构造 SInput 并注册进事件总线:
		//   主循环里 PollEvents() 在 SInput::Get().Update() 之前,
		//   若等到那时才首次 Get(), 最早的一批窗口事件会派发给尚未存在的 input。
		SInput::Get().Init();

		if (app->OnInit()) {
			while (!app->ShouldClose()) {
				// ★ poll 放最前面: 事件是【立刻派发】的。
				//   排在 EndFrame() 之后的话, 这一帧的 press 事件
				//   会被同一帧末尾的 EndFrame 立刻清掉 ->
				//   Program 下一帧读 IsKeyPressed() 永远是 false。
				app->PollEvents();
				SInput::Get().Update();
				timer.Update();
				app->OnUpdate();
				SInput::Get().EndFrame();
			}
		}

		app->OnShutdown();
		SAppContext::Reset();
		delete app;
		return 0;
	}
}
