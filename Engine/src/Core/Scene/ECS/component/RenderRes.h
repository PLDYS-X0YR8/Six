#pragma once
#include "spch.h"
#include "../../Component.h"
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
		// ★ setter: 反射通道要能换资产
		//   (之前只有 const getter —— 就算反射拿到了成员指针也写不回去)
		void SetMesh(std::shared_ptr<SMesh> m) { m_mesh = std::move(m); }
		void SetMaterial(std::shared_ptr<SMaterial> m) { m_mat = std::move(m); }

		// ★ 反射注册 —— 必须在【类内】展开:
		//   类内的 lambda 才有 private 访问权(命名空间作用域的 lambda 访问不到 private)。
		//   m_mesh/m_mat 是 shared_ptr(非内联值), 走引用通道而不是 offset 通道。
		static void RegisterReflection() {
			SIX_REGISTER_PROPERTY_REF_AS(SRenderRes, m_mesh, SReflectionType::Asset,mesh);
			SIX_REGISTER_PROPERTY_REF_AS(SRenderRes, m_mat, SReflectionType::Asset,material);
		}
	private:
		std::shared_ptr<SMesh> m_mesh;
		std::shared_ptr<SMaterial> m_mat;
	};
	// ★ 没有默认构造 -> 只能用 SIX_REGISTER_CLASS(不生成"新建实例"工厂)
	SIX_REGISTER_CLASS(SRenderRes)
	inline bool _reg_SRenderRes = []() {
		SRenderRes::RegisterReflection();
		return true;
	}();
}
