#include "GameView.h"
#include "Core/Render/Window.h"
#include "Core/AppContext.h"
#include <glfw3.h>

namespace SixEditor {
	void SEGameView::Render() {
		if (!m_open) return;
		if (!m_viewport) return;
		// ★ 独立窗口模式: 画面在独立的 GLFW 窗口里(见 PresentStandalone),
		//   主窗口不再画这个 ImGui 面板。
		if (m_windowed) return;

		if (ImGui::Begin("Game View", &m_open)) {
			const ImVec2 avail = ImGui::GetContentRegionAvail();
			if (avail.x >= 1.0f && avail.y >= 1.0f) {
				m_gameViewSize = ImVec2((float)(int)avail.x, (float)(int)avail.y);
			}
			const unsigned int texId = m_viewport->GetColorTextureID();
			if (texId != 0) {
				ImGui::Image((ImTextureID)texId, avail, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
				// ★ 点 Game View 画面 = 请求进入游戏输入上下文
				//   (之后 WASD 才驱动游戏; 编辑器面板上的 WASD 永远不驱动)
				if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
					m_runtimeFocusRequest = true;
			}
		}
		ImGui::End();
	}
	Six::SViewport* SEGameView::GetViewport() {
		return m_viewport;
	}
	void SEGameView::SetViewport(Six::SViewport* v) {
		m_viewport = v;
		if (!m_viewport || m_gameViewSize.x <= 0.f || m_gameViewSize.y <= 0.f) return;
		m_viewport->ResizeViewport((int)m_gameViewSize.x, (int)m_gameViewSize.y);
	}

	ImVec2 SEGameView::GetSize() {
		return m_gameViewSize;
	}
	void SEGameView::SetSize(ImVec2 size) {
		m_gameViewSize = size;
	}

	// ---------------- 独立窗口(真 GLFW 窗口) ----------------
	bool SEGameView::CreateStandaloneWindow(int w, int h, const std::string& title) {
		if (m_standalone) return true;
		// ★ 共享主窗口的 GL context:
		//   纹理 / shader program / VBO 都是 shareable 的, 只有 VAO 和 FBO 不是。
		GLFWwindow* main = nullptr;
		if (auto* app = Six::SGetApp()) {
			if (auto* win = app->GetWindow()) main = win->GetNativeWindow();
		}
		bool ok = false;
		// ★ 显式标成 Runtime 环境 —— 它的输入才驱动游戏逻辑
		m_standalone = new Six::SWindow(w, h, title, ok, main, Six::SWindowEnvironment::Runtime);
		if (!ok || !m_standalone) {
			delete m_standalone;
			m_standalone = nullptr;
			return false;
		}
		// ★ 摆到主窗口右边(别盖住编辑器)。
		//   注意: 这个进程是 DPI-unaware, GLFW 和 GetWindowRect 都是虚拟坐标, 同一套。
		if (main) {
			int mx = 0, my = 0, mw = 0, mh = 0;
			glfwGetWindowPos(main, &mx, &my);
			glfwGetWindowSize(main, &mw, &mh);
			glfwSetWindowPos(m_standalone->GetNativeWindow(), mx + mw + 16, my + 32);
		}
		// ★ 创建过程会把新窗口的 context 设为 current(S_GLContext::Init 里做的),
		//   这里切回主窗口的 context。
		if (auto* app = Six::SGetApp()) {
			if (auto* win = app->GetWindow()) win->MakeCurrent();
		}
		return true;
	}

	void SEGameView::DestroyStandaloneWindow() {
		if (!m_standalone) return;
		// ★ 销毁前把它自己的 context 设为 current ——
		//   glfwDestroyWindow 要求当前 context 不是被销毁窗口的。
		m_standalone->MakeCurrent();
		delete m_standalone;
		m_standalone = nullptr;
		// 切回主窗口的 context(SApplication 析构还要用)
		if (auto* app = Six::SGetApp()) {
			if (auto* win = app->GetWindow()) win->MakeCurrent();
		}
	}

	void SEGameView::PresentStandalone() {
		if (!m_standalone || !m_viewport) return;
		const unsigned int texId = m_viewport->GetColorTextureID();
		if (texId == 0) return;

		// 切到独立窗口的 context
		m_standalone->MakeCurrent();
		const int pw = m_standalone->GetPixelWidth();
		const int ph = m_standalone->GetPixelHeight();
		if (pw > 0 && ph > 0) {
			// ★ 场景渲在主 context 的 FBO 里, 这里把颜色纹理搬到独立窗口
			//   (viewport 的设置也在 Engine 里做 —— Editor 没有 glad 的 include 路径)
			Six::SRenderer::Get().PresentTexture(texId, pw, ph);
			m_standalone->SwapBuffers();
		}
		// ★ 切回主窗口的 context —— 后面 ImGui 和主窗口 swap 都依赖它
		if (auto* app = Six::SGetApp()) {
			if (auto* win = app->GetWindow()) win->MakeCurrent();
		}
	}

	bool SEGameView::StandaloneHasFocus() const {
		if (!m_standalone) return false;
		// ★ GLFW_FOCUSED: 这个 OS 窗口是不是当前焦点窗口
		return glfwGetWindowAttrib(m_standalone->GetNativeWindow(), GLFW_FOCUSED) != 0;
	}

	bool SEGameView::ConsumeRuntimeFocusRequest() {
		if (!m_runtimeFocusRequest) return false;
		m_runtimeFocusRequest = false;
		return true;
	}

	void SEGameView::GetStandaloneSize(int& w, int& h) const {
		w = h = 0;
		if (!m_standalone) return;
		w = m_standalone->GetPixelWidth();
		h = m_standalone->GetPixelHeight();
	}
	REGISTER_PANEL(SEGameView, "Game View");
	void SEGameView::OnInit() {
		SetViewport(Six::SViewport::Create(1280, 720));

		const bool windowed = Six::SGetConfigBoolIn("window", "windowed", false);
		SetWindowed(windowed);
		if (windowed) {
			if (!CreateStandaloneWindow(1280, 720, "SixEngine Editor - Game View")) {
				std::cerr << "[Editor] 独立 Game View 窗口创建失败, 退回内嵌模式" << std::endl;
				SetWindowed(false);
			}
		}
	}
}
