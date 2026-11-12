#pragma once
#include "Core/Render/Mesh.h"

namespace Six {
	// OpenGL 后端的网格实现。
	// 接口(SMesh)在 Core/Render/Mesh.h,这里是 GL 版本。
	// 命名规则: 接口类 S<Name> / 实现类 S_GL<Name> / 文件名 GL<Name>.h
	class SIXAPI S_GLMesh : public SMesh {
	public:
		S_GLMesh(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices);
		// ★ 空壳构造: 没有顶点数据, 【不做任何 GL 调用】,
		//   等 SMesh::Load() 填完数据再调 MeshSetup()。
		S_GLMesh();
		virtual ~S_GLMesh() override;
		static S_GLMesh* Create(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices);
		// ★ 空壳工厂(给 SAssetsManager 的 creator 用)
		static S_GLMesh* Create();

		virtual void Destroy() override;
		virtual void MeshSetup() override;
		virtual void Bind() const override;
		virtual void Unbind() const override;
		virtual void Draw() const override;
	};
}
