#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <imgui.h>
#include <imgui_stdlib.h>
#include "SixEngine.h"
#include "PanelBase.h"

namespace Six {
	// ★ 前向声明: 独立窗口是 Engine 的 SWindow(共享主窗口的 GL context)
	class SWindow;
}

namespace SixEditor {
	class SEGameView :public SEPanel{
	public:
		virtual bool IsImportant() override {return true;}
		Six::SViewport* GetViewport();
		void SetViewport(Six::SViewport* v);
		ImVec2 GetSize();
		void SetSize(ImVec2 size);
		void Render() override;
		const char* GetTitle() override { return "Game View"; }

		// ★ Game View 显示模式:
		//   false = 引擎内嵌(ImGui 面板: 场景渲到 FBO, 再 ImGui::Image 贴进面板)
		//   true  = 独立 OS 窗口(真 GLFW 窗口, 共享主窗口的 GL context)
		void SetWindowed(bool on) { m_windowed = on; }
		bool IsWindowed() const { return m_windowed; }

		// ★ 独立窗口(真 GLFW 窗口, 不是 ImGui 浮层)
		//   场景照旧渲到 FBO(主 context), 每帧把 FBO 颜色纹理 blit 到这个窗口。
		//   ★ 为什么用 blit 而不是"直接渲染到它的 framebuffer":
		//     VAO 是 context-local 的 —— S_GLMesh 只存一个 m_VAO,
		//     共享 context 下第二个 context 绑不到它 -> GL_INVALID_OPERATION。
		//     纹理是 shareable 的, 所以"采样纹理画全屏 quad"最稳。
		bool CreateStandaloneWindow(int w, int h, const std::string& title);
		void DestroyStandaloneWindow();
		// 每帧: 切到独立窗口 -> blit -> swap -> 切回主窗口
		void PresentStandalone();
		// 独立窗口的像素尺寸(FBO 要跟着它)
		void GetStandaloneSize(int& w, int& h) const;

		void OnInit() override;

		// ★ 独立窗口有没有 OS 焦点(GLFW_FOCUSED)
		bool StandaloneHasFocus() const;
		// ★ 内嵌模式: 消费"用户点了 Game View 画面"这个请求
		//   (一次性 —— 消费掉就清掉, 免得一直重复激活)
		bool ConsumeRuntimeFocusRequest();
		void OnEvent(Six::SEvent& e) override {};
	private:
		Six::SViewport* m_viewport = nullptr;
		ImVec2 m_gameViewSize = ImVec2(0.0f, 0.0f);
		bool m_windowed = false;
		Six::SWindow* m_standalone = nullptr;
		// ★ 内嵌模式: 用户点了 Game View 画面 -> 请求进入游戏输入上下文
		bool m_runtimeFocusRequest = false;
	};
}