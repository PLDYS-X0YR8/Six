#include "spch.h"
#include "RenderSystem.h"
#include "Core/Log.h"
#include "../component/RenderInstanceableTag.h"
#include "Core/Event/Signal.h"

namespace Six {
	bool SRenderSystem::Init() {
		return SRenderer::Get().Init();
	}
	void SRenderSystem::Update() {
		SRenderer::Get().SetRenderMode(m_mode);
		auto renderEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRenderRes>();});
		auto lightEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SDirLight>();});
		// ★ 实例化分组:
		//   带 SRenderInstanceableTag 的实体 -> 连续的、同 mesh+material 的合成一批
		//   不带的                       -> 自己一批(count = 1)
		//   ★ 只合并【连续】的 —— 保持绘制顺序, 半透明物体穿插才不会错
		size_t i = 0;
		while (i < renderEntities.size()) {
			SEntity* entity = renderEntities[i];
			auto* renderRes = entity->GetComponent<SRenderRes>();
			auto* trans = entity->GetComponent<STransform>();
			if (!renderRes || !trans) { ++i; continue; }
			size_t j = i + 1;
			if (entity->HasComponent<SRenderInstanceableTag>()) {
				// 往后找"连续 + 同 mesh + 同 material + 也挂了 tag"的
				while (j < renderEntities.size()) {
					SEntity* e2 = renderEntities[j];
					auto* rr2 = e2->GetComponent<SRenderRes>();
					auto* tr2 = e2->GetComponent<STransform>();
					if (!rr2 || !tr2) break;
					if (!e2->HasComponent<SRenderInstanceableTag>()) break;
					if (rr2->GetMesh() != renderRes->GetMesh()) break;
					if (rr2->GetMaterial() != renderRes->GetMaterial()) break;
					++j;
				}
			}
			const int count = (int)(j - i);
			m_batchMatrices.clear();
			for (size_t k = i; k < j; ++k) {
				auto* t = renderEntities[k]->GetComponent<STransform>();
				m_batchMatrices.push_back(t->GetWorldMatrix());
			}
			SRenderer::Get().Submit(renderRes->GetMesh(), renderRes->GetMaterial(),
				m_batchMatrices.data(), count);
			i = j;
		}
		SCamInfo cinfo;
		findMainCam();
		if (m_mainCam)
		{
			cinfo.projection = m_mainCam->GetProjectMat();
			cinfo.view = m_mainCam->GetViewMat();
			cinfo.pos = m_mainCam->GetOwner()->GetComponent<STransform>()->position;
			cinfo.fov = m_mainCam->foSize;
			cinfo.nearPlane = m_mainCam->nearPlane;
			cinfo.farPlane = m_mainCam->farPlane;
		}
		SLightInfo linfo;
		for (const auto& ent:lightEntities)
		{
			if(ent->HasComponent<SDirLight>())
			{
				linfo.dirLights.push_back(ent->GetComponent<SDirLight>());
			}
		}
		// 场景只输出到 Viewport(FBO):主窗口不画场景,只清屏避免残留上一帧像素。
		// Sandbox 没设 viewport,DrawTo(nullptr) 会回退到 default framebuffer,行为不变。
		SRenderer::Get().ClearDefaultFrameBuffer();
		SRenderer::Get().DrawTo(m_viewport, cinfo, linfo);
	}
	void SRenderSystem::End() {
		SRenderer::Get().Shutdown();
	}

	void SRenderSystem::OnAdd()
	{
		// ★ 用 unique_ptr 重载: 总线接管所有权 -> 可以安全排队/释放
		SEventBus::Get().Dispatch(std::make_unique<SSignalEvent>(SSIG_RenderSystemAdded, this));
	}

	void SRenderSystem::findMainCam() {
		SCamera* found = nullptr;
		auto camEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SCamera>();});
		for (const auto& entity : camEntities) {
			const auto& cam = entity->GetComponent<SCamera>();
			if (cam && cam->is_main) {
				found = cam;
				break;
			}
		}
		if (found) {
			m_mainCam = found;
			m_warnedNoCam = false;
			return;
		}
		// ★ 找不到主相机时【必须】把 m_mainCam 清掉:
		//   相机组件被删掉后, m_mainCam 会变成悬垂指针,
		//   紧接着的 m_mainCam->GetProjectMat() 就是 use-after-free。
		if (m_mainCam) {
			SIXLOG(SLogLevel::Warning,"Main camera was removed!","Render System");
			m_mainCam = nullptr;
		}
		else if (!m_warnedNoCam) {
			m_warnedNoCam = true;
			SIXLOG(SLogLevel::Warning,"No main camera found!","Render System");
		}
	}
}
