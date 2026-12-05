#pragma once
#include "sixcore.h"
#include "../../System.h"
#include "Core/Render/Renderer.h"
#include "Core/Render/RenderAPI.h"
#include "../component/RenderRes.h"
#include "../component/Transform.h"
#include "../component/Camera.h"
#include "../component/Light.h"

namespace Six {
	class SIXAPI SRenderSystem : public SSystem {
		SIX_SYSTEM(SRenderSystem)
	public:
		SRenderSystem() = default;
		virtual ~SRenderSystem() = default;
		SRenderSystem(const SRenderSystem&) = delete;
		SRenderSystem& operator=(const SRenderSystem&) = delete;
		SRenderSystem(SRenderSystem&&) = default;
		SRenderSystem& operator=(SRenderSystem&&) = default;
		virtual bool Init() override;
		virtual void Update() override;
		virtual void End() override;
		virtual void OnAdd() override;
		SViewport* GetViewport() { return m_viewport; }
		SViewport* GetViewport() const { return m_viewport; }
		void SetViewport(SViewport* vp) { m_viewport = vp; }
		static void RegisterReflection() {
			SIX_REGISTER_ENUM_PROPERTY(SRenderSystem, m_mode, SRenderAPI::SRenderMode, "Solid|Wireframe|Points");
		}
	private:
		void findMainCam();
		SViewport* m_viewport = nullptr;
		SCamera* m_mainCam = nullptr;
		// ★ "没找到主相机"只报一次 —— 不然每帧刷屏。
		bool m_warnedNoCam = false;
		SRenderAPI::SRenderMode m_mode = SRenderAPI::SRenderMode::Solid;
		// ★ 当前批次的实例矩阵(临时缓冲; 复用容量, 避免每帧 realloc)
		std::vector<glm::mat4> m_batchMatrices;
	};
	// ★ System 是场景级唯一的 -> 不生成"新建实例"工厂
	SIX_REGISTER_CLASS(SRenderSystem)
	inline bool _reg_SRenderSystem = []() {
		SRenderSystem::RegisterReflection();
		return true;
	}();
}