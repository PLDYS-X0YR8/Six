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
		virtual void Draw(int instanceCount = 1) const override;
		virtual void BindInstances(const glm::mat4* matrices, int count) override;
	private:
		// ★ 实例矩阵 VBO: 每个 mesh 一个。
		//   MeshSetup 里把它绑到 VAO 的 location 3-6 并设 divisor=1,
		//   之后每帧只要往这个 buffer 里塞矩阵就行(见 BindInstances)。
		unsigned int m_instanceVBO = 0;
		size_t m_instanceCapacity = 0;   // 已分配的字节数(只增不减, 避免每帧 realloc)
	};
}
