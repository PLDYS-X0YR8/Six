#pragma once
#include "spch.h"
#include "../Component.h"
#include "Core/Render/Mesh.h"
#include "Core/Render/graphicObj/Material.h"

namespace Six {
	class SIXAPI SRenderRes : public SComponent {
		SIX_COMPONENT(SRenderRes)
	public:
		// ★ 用 shared_ptr: 资源来自资产系统时可能被多个 entity 共用,
		//   unique_ptr 会 double free。
		SRenderRes(std::shared_ptr<SMesh> mesh, std::shared_ptr<SMaterial> mat)
			: m_mesh(std::move(mesh)), m_mat(std::move(mat)) {

		}
		SMesh* GetMesh() const { return m_mesh.get(); }
		SShader* GetShader() const { return m_mat ? m_mat->shader.get() : nullptr; }
		SMaterial* GetMaterial() const { return m_mat.get(); }
	private:
		std::shared_ptr<SMesh> m_mesh;
		std::shared_ptr<SMaterial> m_mat;
	};
}