#pragma once
#include "spch.h"
#include "Timer.h"
#include "Render/Window.h"
#include "Scene/Entity.h"

namespace Six {
	class SIXAPI SApplication {
	public:
		virtual ~SApplication();
		virtual void OnUpdate();
		virtual bool OnInit();
		virtual void OnShutdown();
		virtual bool ShouldClose();
		virtual void Shutdown();
		// 注:原先的 static SApplication* Get() / SetInstance() / 成员 STimer m_timer 已移除。
		//     app 与 timer 现在由 entrypoint 创建,并通过 Six::SGetApp() / Six::SGetTimer() 取用
		//     (见 Core/AppContext.h)。
		virtual void SetActiveScene(const std::string& name);
		virtual SEntity* GetActiveScene();
		virtual void AddSceneToRoot(SEntity* s);
		virtual SEntity* GetScene(std::function<bool(SEntity*)> predicate);
		virtual SEntity* GetScene(const std::string& name);
		virtual std::vector<SEntity*> GetScenes();
		virtual void DeleteScene(SEntity* s);
		SWindow* GetWindow() { return m_window; }
		bool CreateMainWindow();
		// ★ 主窗口属于哪个环境(决定它的输入是否驱动游戏逻辑)
		//   Sandbox 用默认的 Runtime; Editor 覆盖成 Editor
		virtual SWindowEnvironment GetMainWindowEnvironment() const { return SWindowEnvironment::Runtime; }
	protected:
		bool m_running = true;
		bool m_pause = false;
		std::vector<SEntity*> m_roots;
		SWindow* m_window = nullptr;   // ★ 本对象拥有窗口(唯一所有者)
		SEntity* m_activeScene = nullptr;
	};

	SApplication* CreateApplication();
}
