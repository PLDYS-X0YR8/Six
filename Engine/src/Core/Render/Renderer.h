#pragma once
#include "spch.h"
#include "Window.h"
#include "graphicObj/Material.h"
#include "graphicObj/Viewport.h"
#include "Mesh.h"
#include "RenderAPI.h"
#include "Core/Scene/ECS/Light.h"
#include <glm/glm.hpp>

namespace Six {
	struct SIXAPI SRenderCommand {
		SMesh* mesh = nullptr;
		SMaterial* material = nullptr;
		glm::mat4 transform = glm::mat4(1.f);
	};
	struct SIXAPI SLightInfo {
		std::vector<SDirLight*> dirLights;
	};
	struct SIXAPI SCamInfo {
		glm::mat4 projection;
		glm::mat4 view;
		glm::vec3 pos;
		// 用于按 render target 尺寸重算 projection(aspect 修正)
		float fov = 60.f;
		float nearPlane = 0.1f;
		float farPlane = 1000.f;
	};
	class SIXAPI SRenderer {
	public:
		static SRenderer& Get() {
			static SRenderer r;
			return r;
		}
		// ★ 窗口由 SApplication 创建并拥有; Renderer 只借用, 不负责 delete
		void SetWindow(SWindow* w);
		inline SWindow* GetWindow() {
			return m_window;
		}
		bool Init();
		void Draw(SCamInfo& cam,SLightInfo& light);
		void DrawTo(SViewport* vp, SCamInfo& cam, SLightInfo& light);
		// 只清主窗口 default framebuffer,不画任何场景。
		// 场景只输出到 Viewport(FBO)时,主窗口需要清干净避免残留上一帧像素
		void ClearDefaultFrameBuffer();
		// ★ 把一张纹理画到【当前 GL context 的默认 framebuffer】上(全屏)。
		//   用途: 共享 context 的第二个渲染窗口 —— 场景渲到 FBO 后 blit 过去。
		//   ★ 必须在目标窗口的 context 已经 current 的情况下调用。
		//   targetWidth/Height = 目标窗口的像素尺寸(内部会设 glViewport)
		void PresentTexture(unsigned int texId, int targetWidth, int targetHeight);
		void Submit(SRenderCommand& command);
		void Shutdown();
	private:
		bool InitBlitShader();
		unsigned int EnsureBlitVAO();
		SWindow* m_window = nullptr;   // ★ 借用(所有权在 SApplication)
		std::unique_ptr<SRenderAPI> m_renderApi;
		std::vector<SRenderCommand> m_commands;
		unsigned int m_blitProgram = 0;
		// ★ VAO 是 context-local 的: 共享 context 下每个 context 各要一份
		std::unordered_map<void*, unsigned int> m_blitVAOs;
	};
}