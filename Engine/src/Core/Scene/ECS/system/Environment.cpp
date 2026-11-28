#include "spch.h"
#include "Environment.h"
#include "../../Entity.h"
#include "../component/RenderRes.h"

namespace Six {
	bool SEnvironment::Init() {
		return true;
	}

	void SEnvironment::Update() {
		// ★ 必须用 FilterRecursive, 不能用 Filter:
		//   Filter 只查 scene 的【直接子节点】, 而模型实体是嵌套的
		//   (Table -> 柱体 -> 柱体_0, SRenderRes 在最深那一层),
		//   用 Filter 就找不到 -> uAmbient 从来没被 SetUniform -> 默认全 0
		//   -> 未受光的面是【纯黑】而不是环境光的灰。
		//   (RenderSystem.cpp 早就是 FilterRecursive 了, 这里以前漏改)
		auto renderEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRenderRes>();});
		for (const auto& entity : renderEntities) {
			const auto& renderRes = entity->GetComponent<SRenderRes>();
			// null check: no material / no shader means no uniforms to set
			if (!renderRes) continue;
			auto* mat = renderRes->GetMaterial();
			if (!mat || !mat->shader) continue;
			// ★ glUniform* 要求 program 处于 current 状态。
			//   不先 Bind 的话, uniform 会写进【别的】program
			//   (glUseProgram 是全局状态, 上一帧最后 draw 的那个 material 的 program)
			//   -> 多材质场景下只有最后一个材质拿得到环境光。
			mat->shader->Bind();
			mat->shader->SetUniform("uAmbient.sky", m_sky);
			mat->shader->SetUniform("uAmbient.ground", m_ground);
			mat->shader->SetUniform("uAmbient.intensity", m_intensity);
		}
	}

	void SEnvironment::End() {
		
	}

	void SEnvironment::SetSkyColor(glm::vec3 s) { m_sky = s; }
	void SEnvironment::SetGroundColor(glm::vec3 g) { m_ground = g; }
	void SEnvironment::SetIntensity(float i) { m_intensity = i; }
	glm::vec3 SEnvironment::GetSkyColor() { return m_sky; }
	glm::vec3 SEnvironment::GetGroundColor() { return m_ground; }
	float SEnvironment::GetIntensity() { return m_intensity; }
	glm::vec3* SEnvironment::GetSkyColorPtr() { return &m_sky; }
	glm::vec3* SEnvironment::GetGroundColorPtr() { return &m_ground; }
	float* SEnvironment::GetIntensityPtr() { return &m_intensity; }
}