#include "spch.h"
#include "Window.h"
#include "GraphicsContext.h"
#include <glad/glad.h>
#include <glfw3.h>
#include "../Event/Event.h"
#include "../Event/EventQueue.h"

namespace Six {
	namespace {
		// ★ 所有窗口的注册表: GLFWwindow* -> 环境
		//   多窗口时靠它判断输入来自编辑器窗口还是游戏窗口
		std::vector<std::pair<GLFWwindow*, SWindowEnvironment>>& GetWindowRegistry() {
			static std::vector<std::pair<GLFWwindow*, SWindowEnvironment>> reg;
			return reg;
		}
		void RegisterWindow(GLFWwindow* w, SWindowEnvironment env) {
			auto& reg = GetWindowRegistry();
			for (auto it = reg.begin(); it != reg.end(); ++it) {
				if (it->first == w) { reg.erase(it); break; }
			}
			reg.emplace_back(w, env);
		}
		void UnregisterWindow(GLFWwindow* w) {
			auto& reg = GetWindowRegistry();
			for (auto it = reg.begin(); it != reg.end(); ++it) {
				if (it->first == w) { reg.erase(it); return; }
			}
		}
	}

	SWindowEnvironment SWindow::GetEnvironmentOf(const void* glfwWindow) {
		for (const auto& e : GetWindowRegistry()) {
			if (e.first == glfwWindow) return e.second;
		}
		// 找不到(比如 ImGui 自己开的 viewport 窗口) -> 当 Editor:
		//   保守起见, 不属于游戏环境的输入不驱动游戏逻辑
		return SWindowEnvironment::Editor;
	}

	void* SWindow::GetRuntimeWindow() {
		for (const auto& e : GetWindowRegistry()) {
			if (e.second == SWindowEnvironment::Runtime) return (void*)e.first;
		}
		return nullptr;
	}

	SWindow::~SWindow() {
		OnShutdown();
	}
	SWindow::SWindow(int w, int h, std::string t, bool& ok, GLFWwindow* share, SWindowEnvironment env) {
		m_data.width = w;
		m_data.height = h;
		m_data.title = t;
		m_env = env;
		ok = OnInit(share);
	}
	bool SWindow::OnInit(GLFWwindow* share){
		if (!glfwInit()) {
			std::cerr << "Failed to initialize GLFW" << std::endl;
			return false;
		}
		if (!m_window)
		{
			// ★ share: 共享 GL context —— 纹理/program/VBO 在两个 context 间通用,
			//   只有 VAO 和 FBO 不通用(所以第二个窗口走"采样纹理 blit"而不是直接渲染)
			m_window = glfwCreateWindow(m_data.width, m_data.height, m_data.title.c_str(), nullptr, share);
		}
		if (!m_window) {
			std::cerr << "Failed to create GLFW window" << std::endl;
			glfwTerminate();
			return false;
		}
		// ★ 注册到窗口表: 之后靠它判断这个窗口的输入属于哪个环境
		RegisterWindow(m_window, m_env);
		m_context = SGraphicsContext::Create(m_window);
		if(!m_context->Init()) return false;
		glViewport(0, 0, m_data.width, m_data.height);
		glfwSetWindowCloseCallback(m_window, [](GLFWwindow* window) {
			SWinClosedEvent* event = new SWinClosedEvent();
			event->SetSourceWindow(window);
			SEventQueue::Get().Push(event);
			});
		glfwSetWindowSizeCallback(m_window, [](GLFWwindow* window, int width, int height) {
			SWinResizedEvent* event = new SWinResizedEvent(width, height);
			event->SetSourceWindow(window);
			SEventQueue::Get().Push(event);
			});
		glfwSetKeyCallback(m_window, [](GLFWwindow* window, int key, int scancode, int action, int mods) {
			if (action == GLFW_PRESS || action == GLFW_REPEAT) {
				SKeyPressedEvent* event = new SKeyPressedEvent(static_cast<SKeyCodes>(key), action == GLFW_REPEAT ? 1 : 0);
				event->SetSourceWindow(window);
				SEventQueue::Get().Push(event);
			}
			else {
				SKeyReleasedEvent* event = new SKeyReleasedEvent(static_cast<SKeyCodes>(key));
				event->SetSourceWindow(window);
				SEventQueue::Get().Push(event);
			}
			});
		glfwSetCharCallback(m_window, [](GLFWwindow* window, uint32_t codepoint) {
			SKeyTypedEvent* event = new SKeyTypedEvent(codepoint);
			event->SetSourceWindow(window);
			SEventQueue::Get().Push(event);
			});
		glfwSetMouseButtonCallback(m_window, [](GLFWwindow* window, int button, int action, int mod) {
			if (action == GLFW_PRESS || action == GLFW_REPEAT) {
				SMouseButtonPressedEvent* event = new SMouseButtonPressedEvent(static_cast<SMouseButton>(button), action == GLFW_REPEAT ? 1 : 0);
				event->SetSourceWindow(window);
				SEventQueue::Get().Push(event);
			}
			else {
				SMouseButtonReleasedEvent* event = new SMouseButtonReleasedEvent(static_cast<SMouseButton>(button));
				event->SetSourceWindow(window);
				SEventQueue::Get().Push(event);
			}
			});
		glfwSetCursorPosCallback(m_window, [](GLFWwindow* window, double xpos, double ypos) {
			SMouseMovedEvent* event = new SMouseMovedEvent(xpos, ypos);
			event->SetSourceWindow(window);
			SEventQueue::Get().Push(event);
			});
		glfwSetScrollCallback(m_window, [](GLFWwindow* window, double xoffset, double yoffset) {
			SMouseScrolledEvent* event = new SMouseScrolledEvent(xoffset, yoffset);
			event->SetSourceWindow(window);
			SEventQueue::Get().Push(event);
			});
		return true;
	}
	void SWindow::OnUpdate(){
		m_context->SwapBuffers();
		glfwPollEvents();
	}
	void SWindow::MakeCurrent(){
		if (m_window) glfwMakeContextCurrent(m_window);
	}
	void SWindow::SwapBuffers(){
		if (m_context) m_context->SwapBuffers();
	}
	int SWindow::GetPixelWidth() const{
		if (!m_window) return m_data.width;
		int w = 0, h = 0;
		glfwGetFramebufferSize(m_window, &w, &h);
		return w > 0 ? w : m_data.width;
	}
	int SWindow::GetPixelHeight() const{
		if (!m_window) return m_data.height;
		int w = 0, h = 0;
		glfwGetFramebufferSize(m_window, &w, &h);
		return h > 0 ? h : m_data.height;
	}
	void SWindow::OnShutdown(){
		if (m_window)
		{
			// ★ 从窗口表注销
			UnregisterWindow(m_window);
			glfwDestroyWindow(m_window);
			m_window = nullptr;
		}
		// ★ 这里【不】再 glfwTerminate():
		//   多窗口时先销毁辅助窗口会把整个 GLFW 干掉, 主窗口的 context 直接失效。
		//   terminate 改由 SApplication 析构时统一做(所有窗口都销毁完之后)。
	}
	bool SWindow::ShouldClose(){
		return glfwWindowShouldClose(m_window);
	}

	bool SWindow::IsVsync(){
		return m_data.isvsync;
	}
	void SWindow::SetVsync(bool enable){
		m_data.isvsync = enable;
		glfwSwapInterval((bool)m_data.isvsync);
	}
	void SWindow::SetWidth(int w){
		m_data.width = w;
		glViewport(0, 0, m_data.width, m_data.height);
	}
	void SWindow::SetHeight(int h){
		m_data.height = h;
		glViewport(0, 0, m_data.width, m_data.height);
	}
	void SWindow::SetTitle(std::string t){
		m_data.title = t;
	}
	const SWindow::SWindowData& SWindow::GetData() const{
		return m_data;
	}
	SWindow::SWindowData& SWindow::GetData() {
		return m_data;
	}
}