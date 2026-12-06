#pragma once
#include "spch.h"
#include "Window.h"
#include "graphicObj/Material.h"
#include "graphicObj/Viewport.h"
#include "Mesh.h"
#include "RenderAPI.h"
#include "Core/Scene/ECS/component/Light.h"
#include "Core/Scene/ECS/component/Transform.h"

namespace Six {
	struct SIXAPI SRenderCommand {
		SMesh* mesh = nullptr;
		SMaterial* material = nullptr;
		// ★ 实例矩阵在 SRenderer::m_instanceData 里的【起始下标】和【个数】。
		//   矩阵数据由 Renderer 自己持有 -> 不存在外部生命周期/指针失效问题。
		int instanceOffset = 0;
		int instanceCount = 1;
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
		// ★ 提交一次绘制。
		//   matrices 指向 count 个连续的 mat4(每个实例一个世界矩阵),
		//   count=1 就是普通单体绘制 —— 引擎统一走 glDrawElementsInstanced。
		//   数据会被 Renderer 拷贝一份, 调用方可以立即释放自己的缓冲。
		void Submit(SMesh* mesh, SMaterial* material, const glm::mat4* matrices, int count);
		// ★ 本帧实际发出的 draw call 次数 —— 实例化之后这个数就等于"批次数"
		int GetDrawCallCount() const { return m_drawCalls; }
		void Shutdown();
		void SetRenderMode(SRenderAPI::SRenderMode mode);
	private:
		bool InitBlitShader();
		unsigned int EnsureBlitVAO();
		SWindow* m_window = nullptr;   // ★ 借用(所有权在 SApplication)
		std::unique_ptr<SRenderAPI> m_renderApi;
		std::vector<SRenderCommand> m_commands;
		// ★ 所有实例矩阵集中存这里, 必须是【连续内存】:
		//   DrawTo 里用 &m_instanceData[offset] 把 n 个 mat4 一次传给 glBufferSubData,
		//   一旦容器分块,deque 的 &d[i] 往后就不是连续元素 -> GPU 读到堆垃圾
		//   -> 实例乱飞 / 只剩少数几个形状正常(截图里的白灰色大块)。
		//   命令里存的是【下标】不是指针, vector 扩容也不会让它失效, 所以无需 deque。
		std::vector<glm::mat4> m_instanceData;
		int m_drawCalls = 0;
		unsigned int m_blitProgram = 0;
		// ★ VAO 是 context-local 的: 共享 context 下每个 context 各要一份
		std::unordered_map<void*, unsigned int> m_blitVAOs;
	};
}