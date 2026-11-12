#include "spch.h"
#include "Application.h"
#include "Core/Render/Renderer.h"
#include "Core/Project/ProjectConfig.h"
#include "Core/Project/Project.h"
#include "Core/AppContext.h"
#include "Core/Assets/AssetsManager.h"
#include "Core/Render/graphicObj/TextureCache.h"
#include <glfw3.h>

namespace Six {
	SApplication::~SApplication() {
		Shutdown();
		// ★ 资产必须在 GL context 销毁之前释放:
		//   ~S_GLMesh / ~S_GLShader 里会调 glDeleteBuffers / glDeleteProgram,
		//   context 没了之后再调 GL 函数 = 崩。
		SAssetsManager::GetInstance().Clear();
		// ★ 1x1 贴图缓存也必须在 GL context 销毁之前清:
		//   缓存里存的是 shared_ptr<STexture>, 析构时 ~S_GLTexture 要调 glDeleteTextures。
		STextureCache::Get().Clear();
		// 窗口归本对象所有: 先断开 Renderer 的借用指针, 再销毁窗口
		if (m_window) {
			SRenderer::Get().SetWindow(nullptr);
			delete m_window;      // ~SWindow 内部会调 OnShutdown()
			m_window = nullptr;
		}
		// ★ GLFW 的 terminate 统一在这里做 —— 所有窗口都销毁完之后。
		//   (SWindow::OnShutdown 里不再 terminate: 多窗口时先销毁辅助窗口
		//    会把整个 GLFW 干掉, 主窗口的 context 直接失效。)
		glfwTerminate();
	}

	bool SApplication::CreateMainWindow() {
		if (m_window) return true;     // 已经建过了, 不重复建
		// 窗口参数统一走项目配置; 取不到就用引擎默认值
		const int w = SGetConfigIntIn("window", "window-width", 1280);
		const int h = SGetConfigIntIn("window", "window-height", 720);
		const std::string title = SGetConfigStrIn("window", "window-title", "SixEngine");
		const std::vector<float> clearColor = SGetConfigFloatArrayIn("window", "window-clear-color", { 1.f,1.f,1.f,1.f });
		bool ok = true;
		m_window = new SWindow(w, h, title, ok, nullptr, GetMainWindowEnvironment());
		m_window->GetData().clearColor = {clearColor[0],clearColor[1],clearColor[2],clearColor[3]};
		if (!ok || !m_window) {
			delete m_window;
			m_window = nullptr;
			return false;
		}
		m_window->SetVsync(SGetConfigBoolIn("window", "window-vsync", true));
		// Renderer 只借用窗口 —— 所有权始终在 SApplication
		SRenderer::Get().SetWindow(m_window);
		// ★ 窗口建好之后再加载项目资源(*.sixasset.json):
		//   里面的 Mesh / Shader / Material 都要往 GPU 上传东西,
		//   在这之前加载 = 没有 GL context = 崩。
		if (SProject* project = SGetProject()) {
			project->LoadAssets();
		}
		return true;
	}
	bool SApplication::OnInit() {
		bool ok = true;
		// 注:timer 不再是 SApplication 的成员,它的 Init/Update 由 entrypoint 负责
		// (见 Core/EntryPoint.h 的 RunApplication)。
		// m_activeScene 可能还没设置(派生类忘了调 SetActiveScene),
		// 直接 m_activeScene->Init() 会空指针解引用
		if (m_activeScene) {
			ok &= m_activeScene->Init();
		}
		return ok;
	}
	void SApplication::OnShutdown() {
		if (m_activeScene) {
			m_activeScene->End();
		}
	}
	void SApplication::OnUpdate() {
		if (m_activeScene) {
			m_activeScene->Update();
		}
	}
	bool SApplication::ShouldClose() {
		return !m_running;
	}
	void SApplication::Shutdown() {
		m_running = false;
	}
	void SApplication::SetActiveScene(const std::string& name) {
		auto it = std::find_if(
			m_roots.begin(),
			m_roots.end(),
			[name](SEntity* e) {
				return e->GetType() == SEntityType::Scene && e->GetName() == name;
			}
		);
		if (it == m_roots.end())
		{
			auto sc = SEntity::Create(name, SEntityType::Scene);
			m_roots.push_back(sc);
			m_activeScene = sc;
			return;
		}

		// 只负责"选场景",不负责 Init。
		// Init 统一由 SApplication::OnInit() 触发,否则场景会被 Init 两次
		// (这里一次 + OnInit 一次)。
		m_activeScene = *it;
	}
	SEntity* SApplication::GetActiveScene() {
		return m_activeScene;
	}
	void SApplication::AddSceneToRoot(SEntity* s) {
		m_roots.push_back(s);
	}
	SEntity* SApplication::GetScene(std::function<bool(SEntity*)> predicate) {
		auto it = std::find_if(
			m_roots.begin(),
			m_roots.end(),
			[predicate](SEntity* e) {
				return e->GetType() == SEntityType::Scene && predicate(e);
			}
		);
		if (it != m_roots.end())
		{
			return (*it);
		}
	}
	SEntity* SApplication::GetScene(const std::string& name) {
		auto it = std::find_if(
			m_roots.begin(),
			m_roots.end(),
			[name](SEntity* e) {
				return e->GetType() == SEntityType::Scene && e->GetName() == name;
			}
		);
		if (it != m_roots.end())
		{
			return (*it);
		}
	}
	std::vector<SEntity*> SApplication::GetScenes()
	{
		return m_roots;
	}
	void SApplication::DeleteScene(SEntity* s) {
		auto it = std::find(
			m_roots.begin(),
			m_roots.end(),
			s
		);
		if (it == m_roots.end())
		{
			m_roots.erase(it);
		}
	}
}
