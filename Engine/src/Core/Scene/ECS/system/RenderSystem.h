#pragma once
#include "sixcore.h"
#include "../../System.h"
#include "Core/Render/Renderer.h"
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
		SViewport* GetViewport() { return m_viewport; }
		SViewport* GetViewport() const { return m_viewport; }
		void SetViewport(SViewport* vp) { m_viewport = vp; }
	private:
		void findMainCam();
		SViewport* m_viewport = nullptr;
		SCamera* m_mainCam = nullptr;
	};
	// ★ System 是场景级唯一的 -> 不生成"新建实例"工厂
	REGISTER_CLASS(SRenderSystem)
}