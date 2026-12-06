#pragma once
#include "spch.h"
#include "Timer.h"
#include "Render/Window.h"
#include "Scene/Entity.h"
#include "Event/EventBus.h"

namespace Six {
	class SIXAPI SApplication : public SEventTarget {
	public:
		SApplication();
		virtual ~SApplication();
		virtual void OnUpdate();
		// ★ 事件入口(SEventTarget 接口): 基类默认什么都不做。
		void OnEvent(SEvent& e) override;
		// ★ 已废弃: System / Program 现在继承 SEventTarget, 构造时自动注册进
		//   事件总线, Dispatch 会统一派发给它们。保留仅为兼容旧调用;
		//   不要再调用, 否则同一事件会被派发两次。
		void BroadcastEvent(SEvent& e);
		// ★ 主循环最前面调: 处理 GLFW 窗口/输入事件并立刻派发
		virtual void PollEvents();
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
		virtual bool IsInit() const { return m_inited; }
		SWindow* GetWindow() { return m_window; }
		bool CreateMainWindow();
		// ★ 主窗口属于哪个环境(决定它的输入是否驱动游戏逻辑)
		//   Sandbox 用默认的 Runtime; Editor 覆盖成 Editor
		virtual SWindowEnvironment GetMainWindowEnvironment() const { return SWindowEnvironment::Runtime; }
	protected:
		bool m_running = true;
		bool m_pause = false;
		bool m_inited = false;
		std::vector<SEntity*> m_roots;
		SWindow* m_window = nullptr;   // ★ 本对象拥有窗口(唯一所有者)
		SEntity* m_activeScene = nullptr;
	};

	SApplication* CreateApplication();
}
