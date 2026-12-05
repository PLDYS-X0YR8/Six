#include "spch.h"
#include "GLMesh.h"
#include <glad/glad.h>
#include <glfw3.h>

namespace Six {
	S_GLMesh::S_GLMesh(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices) {
		m_layout = layout;
		m_vertices = vertices;
		m_indices = indices;
		MeshSetup();
	}

	S_GLMesh* S_GLMesh::Create(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices) {
		return new S_GLMesh(layout, vertices, indices);
	}

	// ★ 空壳: 故意不调 MeshSetup() —— 没有顶点数据, 上传了也是空的。
	//   这条路上一次 GL 调用都没有, 所以正常路径的 GL 调用序列完全不变。
	S_GLMesh::S_GLMesh() {
	}

	S_GLMesh* S_GLMesh::Create() {
		return new S_GLMesh();
	}

	S_GLMesh::~S_GLMesh() {
		// VAO/VBO/EBO 归本类所有, 析构时释放。
		// 前提: 调用方要保证此刻 GL context 仍然存活。
		Destroy();
	}

	void S_GLMesh::Destroy() {
		if (m_EBO) { glDeleteBuffers(1, &m_EBO);        m_EBO = 0; }
		if (m_VBO) { glDeleteBuffers(1, &m_VBO);        m_VBO = 0; }
		if (m_VAO) { glDeleteVertexArrays(1, &m_VAO);   m_VAO = 0; }
		if (m_instanceVBO) { glDeleteBuffers(1, &m_instanceVBO); m_instanceVBO = 0; }
		m_instanceCapacity = 0;
	}

	void S_GLMesh::MeshSetup() {
		glGenVertexArrays(1, &m_VAO);
		glGenBuffers(1, &m_VBO);
		glGenBuffers(1, &m_EBO);

		glBindVertexArray(m_VAO);

		glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
		glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(float), m_vertices.data(), GL_STATIC_DRAW);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);   // ← 注意目标
		glBufferData(GL_ELEMENT_ARRAY_BUFFER,
			m_indices.size() * sizeof(uint32_t),
			m_indices.data(),
			GL_STATIC_DRAW);

		for (const SVertexElement& e : m_layout.elements)
		{
			glVertexAttribPointer(e.location, e.size, e.type, GL_FALSE, m_layout.stride, (void*)e.offset);
			glEnableVertexAttribArray(e.location);
		}

		// ★ 实例矩阵 attribute (location 3-6):
		//   glVertexAttribPointer 会把【当前绑定的 GL_ARRAY_BUFFER】记进 VAO,
		//   所以必须先绑 m_instanceVBO 再设 pointer, 否则会指回 m_VBO。
		//   divisor=1 -> 每个 instance 前进一格, 这正是实例化的核心。
		glGenBuffers(1, &m_instanceVBO);
		glBindBuffer(GL_ARRAY_BUFFER, m_instanceVBO);
		// 先给一个单位矩阵占位: 保证"还没上传过任何实例"时读到的也是合法数据
		const glm::mat4 identity(1.f);
		glBufferData(GL_ARRAY_BUFFER, sizeof(glm::mat4), &identity, GL_DYNAMIC_DRAW);
		m_instanceCapacity = sizeof(glm::mat4);
		for (int i = 0; i < 4; ++i)
		{
			glVertexAttribPointer(3 + i, 4, GL_FLOAT, GL_FALSE, sizeof(glm::mat4),
				(void*)(i * 4 * sizeof(float)));
			glEnableVertexAttribArray(3 + i);
			glVertexAttribDivisor(3 + i, 1);
		}

		glBindVertexArray(0);
	}

	void S_GLMesh::Bind() const {
		glBindVertexArray(m_VAO);
	}
	void S_GLMesh::Unbind() const {
		glBindVertexArray(0);
	}
	void S_GLMesh::Draw(int instanceCount) const {
		if (instanceCount <= 0) instanceCount = 1;
		// ★ 统一走 instanced 版本: count=1 就是普通单体绘制
		if (m_indices.size() > 0)
		{
			glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT,
				nullptr, instanceCount);
		}
		else {
			int vertexCount = (int)(m_vertices.size() * sizeof(float) / m_layout.stride);
			glDrawArraysInstanced(GL_TRIANGLES, 0, vertexCount, instanceCount);
		}
	}

	// ★ 上传本批次的实例矩阵。容量只增不减 -> 每帧不会重新分配 buffer。
	void S_GLMesh::BindInstances(const glm::mat4* matrices, int count) {
		if (!m_instanceVBO || !matrices || count <= 0) return;
		const size_t bytes = (size_t)count * sizeof(glm::mat4);
		glBindBuffer(GL_ARRAY_BUFFER, m_instanceVBO);
		// ★ 容量不够先扩: 容量只增不减 -> 每帧不会重新分配 buffer。
		//   ★ 不扩的话 glBufferSubData 会写出界(1000 个实例只写进去第 1 个),
		//     表现就是所有实例叠在同一个位置。
		if (bytes > m_instanceCapacity) {
			glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)bytes, nullptr, GL_DYNAMIC_DRAW);
			m_instanceCapacity = bytes;
		}
		glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)bytes, matrices);
	}
}
