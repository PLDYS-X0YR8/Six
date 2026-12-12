#pragma once
#include "spch.h"
#include "../Assets/FileSystem.h"
#include <glm/glm.hpp>

struct GLFWwindow;
namespace Six {
class SGraphicsContext;

	// ★ 窗口属于哪个环境 —— 决定这个窗口的输入是否驱动游戏逻辑。
	//   Editor : 编辑器窗口(Inspector / Hierarchy 这些面板)
	//   Runtime: 游戏窗口(独立的 Game View 窗口 / Sandbox 的主窗口)
	enum class SWindowEnvironment { Editor, Runtime };
	class SIXAPI SWindow {
	private:
		struct SWindowData {
			int width;
			int height;
			std::string title;
			bool isvsync = false;   // ★ 以前没初始化, IsVsync() 返回的是垃圾值
			glm::vec4 clearColor{ 1.f,1.f,1.f,1.f };
		};
	public:
		~SWindow();
		// ★ share = 要共享的那个 GLFWwindow*(第二个渲染窗口用); nullptr = 独立 context
		//   env   = 这个窗口属于哪个环境(见 SWindowEnvironment)
		SWindow(int w, int h, std::string t, bool& ok,
			GLFWwindow* share = nullptr,
			SWindowEnvironment env = SWindowEnvironment::Runtime);
		bool OnInit(GLFWwindow* share = nullptr);
		// ★ 把这个窗口的 GL context 设为当前
		void MakeCurrent();
		// ★ 只 swap 不 poll(多窗口时各自 swap)
		void SwapBuffers();
		// 像素尺寸(考虑 DPI 缩放) —— 渲染 viewport 要用这个
		int GetPixelWidth() const;
		int GetPixelHeight() const;
		void OnUpdate();
		// ★ 只 poll 不 swap —— 必须在【主循环最前面】调。
		//   事件是立刻派发的: poll 排在 EndFrame() 之后的话,
		//   这一帧的 press 事件会被同一帧末尾的 EndFrame 立刻清掉,
		//   Program 下一帧读 IsKeyPressed() 就永远是 false。
		void PollEvents();
		void OnShutdown();
		bool ShouldClose();

		bool IsVsync();
		void SetVsync(bool enable);
		void SetWidth(int w);
		void SetHeight(int h);
		void SetTitle(std::string t);
		void SetIcon(const std::vector<SPath>& iconPaths);
		const SWindowData& GetData() const;
		SWindowData& GetData();

		inline GLFWwindow* GetNativeWindow() {
			return m_window;
		}
		SWindowEnvironment GetEnvironment() const { return m_env; }

		// ★ 静态查询: 这个 GLFWwindow* 属于哪个环境(找不到 -> Editor, 保守)
		static SWindowEnvironment GetEnvironmentOf(const void* glfwWindow);
		// ★ 找 Runtime 环境的窗口(锁鼠标要锁它, 不是主窗口)
		static void* GetRuntimeWindow();
	private:
		GLFWwindow* m_window = nullptr;
		SGraphicsContext* m_context = nullptr;
		SWindowData m_data;
		SWindowEnvironment m_env = SWindowEnvironment::Runtime;
	};
}