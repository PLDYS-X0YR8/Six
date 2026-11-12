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

		glBindVertexArray(0);
	}

	void S_GLMesh::Bind() const {
		glBindVertexArray(m_VAO);
	}
	void S_GLMesh::Unbind() const {
		glBindVertexArray(0);
	}
	void S_GLMesh::Draw() const {
		if (m_indices.size() > 0)
		{
			glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT, nullptr);
		}
		else {
			int vertexCount = (int)(m_vertices.size() * sizeof(float) / m_layout.stride);
			glDrawArrays(GL_TRIANGLES, 0, vertexCount);
		}
	}
}
