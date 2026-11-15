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

		if (app->OnInit()) {
			while (!app->ShouldClose()) {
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
