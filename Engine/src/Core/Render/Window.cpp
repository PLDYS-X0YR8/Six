#include "spch.h"
#include "Window.h"
#include "GraphicsContext.h"
#include <glad/glad.h>
#include <glfw3.h>
#include "../Event/Event.h"
#include "../Event/EventBus.h"
#include <stb_image.h>
#include "IconLoader.h"
#include "../Log.h"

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
		// ★ 事件现在是【栈对象】+ 立刻派发:
		//   没有堆分配 -> 不泄漏; 派发完即销毁 -> 接收者不能保存指针。
		glfwSetWindowCloseCallback(m_window, [](GLFWwindow* window) {
			SWinClosedEvent event;
			event.SetSourceWindow(window);
			SEventBus::Get().Dispatch(event);
			});
		glfwSetWindowSizeCallback(m_window, [](GLFWwindow* window, int width, int height) {
			SWinResizedEvent event(width, height);
			event.SetSourceWindow(window);
			SEventBus::Get().Dispatch(event);
			});
		glfwSetKeyCallback(m_window, [](GLFWwindow* window, int key, int scancode, int action, int mods) {
			if (action == GLFW_PRESS || action == GLFW_REPEAT) {
				SKeyPressedEvent event(static_cast<SKeyCodes>(key), action == GLFW_REPEAT ? 1 : 0);
				event.SetSourceWindow(window);
				SEventBus::Get().Dispatch(event);
			}
			else {
				SKeyReleasedEvent event(static_cast<SKeyCodes>(key));
				event.SetSourceWindow(window);
				SEventBus::Get().Dispatch(event);
			}
			});
		glfwSetCharCallback(m_window, [](GLFWwindow* window, uint32_t codepoint) {
			SKeyTypedEvent event(codepoint);
			event.SetSourceWindow(window);
			SEventBus::Get().Dispatch(event);
			});
		glfwSetMouseButtonCallback(m_window, [](GLFWwindow* window, int button, int action, int mod) {
			if (action == GLFW_PRESS || action == GLFW_REPEAT) {
				SMouseButtonPressedEvent event(static_cast<SMouseButton>(button), action == GLFW_REPEAT ? 1 : 0);
				event.SetSourceWindow(window);
				SEventBus::Get().Dispatch(event);
			}
			else {
				SMouseButtonReleasedEvent event(static_cast<SMouseButton>(button));
				event.SetSourceWindow(window);
				SEventBus::Get().Dispatch(event);
			}
			});
		glfwSetCursorPosCallback(m_window, [](GLFWwindow* window, double xpos, double ypos) {
			// ★ 显式截断: SMouseMovedEvent 收 int, 以前是隐式 double->int(C4244)
			SMouseMovedEvent event(static_cast<int>(xpos), static_cast<int>(ypos));
			event.SetSourceWindow(window);
			SEventBus::Get().Dispatch(event);
			});
		glfwSetScrollCallback(m_window, [](GLFWwindow* window, double xoffset, double yoffset) {
			SMouseScrolledEvent event(xoffset, yoffset);
			event.SetSourceWindow(window);
			SEventBus::Get().Dispatch(event);
			});
		return true;
	}
	void SWindow::OnUpdate(){
		// ★ 只 swap —— poll 挪到 PollEvents(), 由主循环最前面调。
		m_context->SwapBuffers();
	}
	void SWindow::PollEvents(){
		// ★ glfwPollEvents() 是全局的, 一次调用处理所有窗口的事件。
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
		// ★ 之前只改了 m_data.title, 根本没通知 GLFW —— 标题栏永远不变。
		//   glfwSetWindowTitle 收 UTF-8, 和 m_data.title 的编码一致。
		if (m_window) glfwSetWindowTitle(m_window, m_data.title.c_str());
	}
	void SWindow::SetIcon(const std::vector<SPath>& iconPaths)
	{
		if (!m_window || iconPaths.empty()) return;

		// ★ 先全部解码到自己的缓冲里, 再一次性交给 GLFW:
		//   GLFW 只认 raw RGBA, 而且会立刻把像素拷进它自己的 icon 里。
		//   之前的问题(两个):
		//     ① images 预分配的是【路径数】, 所以加载失败也照样把
		//        width=0/pixels=null 的空图塞进去, if (!images.empty()) 永远成立
		//        -> 窗口图标其实根本没设上;
		//     ② 成功/失败都没有日志 -> 只看到"打算加载哪个路径", 看不到结果,
		//        失败是纯静默的。
		std::vector<SIconImage> images;      // 持有像素: 必须活到 glfwSetWindowIcon 之后
		int okCount = 0;
		for (const auto& p : iconPaths) {
			std::string err;
			auto loaded = LoadIconFile(p, err);
			if (loaded.empty()) {
				SIX_ERROR(SFORMAT("图标加载失败: {0} ({1})", p.string(), err), "Window");
				continue;
			}
			for (const auto& img : loaded) {
				SIX_DEBUG(SFORMAT("图标加载成功: {0} ({1}x{2})", p.string(), img.width, img.height), "Window");
				images.push_back(img);
				++okCount;
			}
		}
		if (images.empty()) {
			SIX_WARNING("没有任何图标加载成功, 窗口将使用系统默认图标", "Window");
			return;
		}
		// 只把【成功解码】的图交给 GLFW —— 数量必须等于实际有效的张数
		std::vector<GLFWimage> glfwImages;
		glfwImages.reserve(images.size());
		for (auto& img : images) {
			GLFWimage g{};
			g.width = img.width;
			g.height = img.height;
			g.pixels = img.rgba.data();
			glfwImages.push_back(g);
		}
		glfwSetWindowIcon(m_window, (int)glfwImages.size(), glfwImages.data());
		SIX_INFO(SFORMAT("窗口图标设置完成: {0} 张", okCount), "Window");
	}
	const SWindow::SWindowData& SWindow::GetData() const{
		return m_data;
	}
	SWindow::SWindowData& SWindow::GetData() {
		return m_data;
	}
}