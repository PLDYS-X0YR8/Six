#pragma once
#include "spch.h"
#include <glm/glm.hpp>
#include <Core/Assets/FileSystem.h>
#include "Mesh.h"
#include "graphicObj/Material.h"

namespace Six {
	class SIXAPI SMeshLoader {
	public:
		// ★ 一块几何(对应 aiScene 的 aiMesh)
		struct SSubMesh {
			SVertexLayout layout;
			std::vector<float>    vertices;      // ★ 局部坐标(相对所属 node)
			std::vector<uint32_t> indices;
			// ★ 该 node 链上的累积变换: 拍平(merge=true)时用它把局部坐标搬到最终空间
			glm::mat4 globalTransform = glm::mat4(1.f);

			// ---- 材质参数(来自 aiMaterial, 供 generateMaterial 用) ----
			int materialIndex = 0;             // ★ 模型文件里的第几个材质
			SMaterialParams material;          // ★ 该材质的实际参数
		};

		// ★ 一个节点(对应 aiScene 的 aiNode)
		struct SNode {
			std::string name;
			glm::mat4 localTransform = glm::mat4(1.f);   // ★ 相对父节点的局部变换
			std::vector<int> children;                    // 子节点下标
			std::vector<SSubMesh> subMeshes;              // ★ 挂在这个节点上的几何
		};

		// ★ 解析结果
		struct SResult {
			std::vector<SNode> nodes;      // nodes[0] 是根
		};

		// ★ 主入口: 解析出完整的 node 树(几何是【局部】坐标, 法线也是局部的)
		//   局部坐标 + node 层级 = 实例化成 entity 层级后由 STransform 累积变换,
		//   和 Unity 导入 FBX 的做法一致。
		static bool Parse(const SPath& path, bool flipUV, SResult& out);

		// ★ 拍平成单块几何(旧路径):
		//   所有 node 的几何合并进一个 buffer, 位置/法线按各自的 globalTransform 变换,
		//   最后绕 pivot 缩放: p' = pivot + (p - pivot) * scale
		//   路径约定(见 Core/Assets/FileSystem.h):
		//     "#xxx"  = 引擎内置   "//xxx" = 项目资源   "xxx" = 相对项目根   绝对路径原样
		// flipUV: 模型是 DirectX UV 约定(v=0 在图片顶部)时才置 true。
		//   引擎的 S_GLTexture 加载图片时已经把行序翻过(v=0 = 图片底部 = OpenGL 约定),
		//   所以默认 false —— 再翻一次等于没翻。
		static bool Parse(const SPath& path, bool flipUV, float scale, const glm::vec3& pivot,
			SVertexLayout& outLayout,
			std::vector<float>& outVertices,
			std::vector<uint32_t>& outIndices);

		// 从文件加载网格(assimp 解析), 失败返回 nullptr
		static std::shared_ptr<SMesh> Load(const SPath& path, bool flipUV = false, float scale = 1.f);

		// ★ 拍平: 把 SResult 的 node 树合并成单块几何。
		//   merge=true  -> 整个模型 1 个 SMesh(1 次 draw call)
		//   merge=false -> 保留 node 树, 每个 aiMesh 一块几何(各自独立 VAO)
		//   返回的每一块都带自己的材质参数(供 generateMaterial 用)。
		static bool Flatten(const SResult& result, float scale, const glm::vec3& pivot,
			std::vector<SSubMesh>& outSubMeshes);

		// ★ 把多个 subMesh 合并进一个 buffer(索引要加偏移)。
		//   merge=true 时用: 整个模型 -> 1 个 VAO / 1 次 draw call。
		static bool MergeToBuffer(const std::vector<SSubMesh>& subs,
			SVertexLayout& outLayout,
			std::vector<float>& outVertices,
			std::vector<uint32_t>& outIndices);
	};
}
