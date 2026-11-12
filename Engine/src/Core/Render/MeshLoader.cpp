#include "spch.h"
#include "MeshLoader.h"
#include "Mesh.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <map>
#include <iostream>

namespace Six {

	namespace {
		constexpr int kFloatsPerVertex = 8;
		constexpr int kPosOffset = 0;      // float 下标
		constexpr int kUvOffset = 3;
		constexpr int kNormalOffset = 5;

		// 辅助函数：将 Assimp 矩阵转为 GLM 矩阵
		glm::mat4 ConvertMatrixToGLM(const aiMatrix4x4& from) {
			glm::mat4 to;
			to[0][0] = from.a1; to[1][0] = from.a2; to[2][0] = from.a3; to[3][0] = from.a4;
			to[0][1] = from.b1; to[1][1] = from.b2; to[2][1] = from.b3; to[3][1] = from.b4;
			to[0][2] = from.c1; to[1][2] = from.c2; to[2][2] = from.c3; to[3][2] = from.c4;
			to[0][3] = from.d1; to[1][3] = from.d2; to[2][3] = from.d3; to[3][3] = from.d4;
			return to;
		}

		// ★ 逆转置法线矩阵。必须防 0 缩放: 行列式为 0 时 inverse 出 NaN
		//   -> 法线全 NaN -> 模型整个消失(还不报错!)
		glm::mat3 NormalMatrix(const glm::mat4& m) {
			glm::mat3 nm = glm::mat3(m);
			const float det = glm::determinant(nm);
			return (std::abs(det) > 1e-12f) ? glm::transpose(glm::inverse(nm)) : glm::mat3(1.0f);
		}

		SVertexLayout MakeLayout() {
			SVertexLayout layout;
			layout.elements.push_back(SVertexElement(0, 3, 0x1406, kPosOffset * sizeof(float)));
			layout.elements.push_back(SVertexElement(1, 2, 0x1406, kUvOffset * sizeof(float)));
			layout.elements.push_back(SVertexElement(2, 3, 0x1406, kNormalOffset * sizeof(float)));
			layout.stride = kFloatsPerVertex * sizeof(float);
			return layout;
		}

		// 🌟 核心递归函数：把 aiScene 的 node 树搬进我们的 SNode 树。
		//   几何保持【局部】坐标(相对所属 node), 法线也保持局部 ——
		//   实例化成 entity 层级后由 STransform 累积变换(和 Unity 导入 FBX 一致)。
		void ProcessNodeInternal(aiNode* node, const aiScene* scene, const glm::mat4& parentTransform,
			std::vector<SMeshLoader::SNode>& outNodes) {
			const glm::mat4 localTransform = ConvertMatrixToGLM(node->mTransformation);
			const glm::mat4 globalTransform = parentTransform * localTransform;
			// ★ 局部法线矩阵: 只含本节点的变换, 不含父链
			const glm::mat3 localNormalMatrix = NormalMatrix(localTransform);

			// 1. 建 node（先占位, 递归完再回填 children）
			SMeshLoader::SNode outNode;
			outNode.name = node->mName.C_Str();
			outNode.localTransform = localTransform;
			const int myIndex = (int)outNodes.size();
			outNodes.push_back(outNode);

			// 2. 该节点上的所有 Mesh
			for (unsigned int i = 0; i < node->mNumMeshes; i++) {
				aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];

				SMeshLoader::SSubMesh sub;
				sub.layout = MakeLayout();
				sub.globalTransform = globalTransform;

				// ---- 材质参数(供 generateMaterial 用) ----
				if (mesh->mMaterialIndex < scene->mNumMaterials) {
					const aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
					sub.materialIndex = (int)mesh->mMaterialIndex;
					// ★★ 坑: aiMaterial::Get 返回的是 aiReturn, 不是 bool!
					//   aiReturn_SUCCESS = 0x0, aiReturn_FAILURE = -0x1
					//   所以 `if (mat->Get(...))` 在【失败时为真】—— 正好反过来!
					//   必须显式 == aiReturn_SUCCESS。
					// ★ base{} 零初始化: 失败时也不会拿到未初始化的栈垃圾。
					aiColor4D base{};
					if (mat->Get(AI_MATKEY_BASE_COLOR, base) == aiReturn_SUCCESS) {
						sub.material.baseColor = glm::vec4(base.r, base.g, base.b, base.a);
						sub.material.hasBaseColor = true;
					} else if (mat->Get(AI_MATKEY_COLOR_DIFFUSE, base) == aiReturn_SUCCESS) {
						// 老格式 fallback: OBJ/FBX 只写 DIFFUSE(Kd), 没有 BASE_COLOR
						sub.material.baseColor = glm::vec4(base.r, base.g, base.b, base.a);
						sub.material.hasBaseColor = true;
					}
					float f = 0.f;
					if (mat->Get(AI_MATKEY_METALLIC_FACTOR, f) == aiReturn_SUCCESS) { sub.material.metallic = f; sub.material.hasMetallic = true; }
					if (mat->Get(AI_MATKEY_ROUGHNESS_FACTOR, f) == aiReturn_SUCCESS) { sub.material.roughness = f; sub.material.hasRoughness = true; }
				}

				// 兜底法线计算(按面算平均法线)
				std::vector<glm::vec3> fallbackNormals;
				if (!mesh->HasNormals()) {
					fallbackNormals.assign(mesh->mNumVertices, glm::vec3(0.0f));
					for (unsigned int f = 0; f < mesh->mNumFaces; f++) {
						const aiFace& face = mesh->mFaces[f];
						if (face.mNumIndices < 3) continue;
						const aiVector3D& a = mesh->mVertices[face.mIndices[0]];
						const aiVector3D& b = mesh->mVertices[face.mIndices[1]];
						const aiVector3D& c = mesh->mVertices[face.mIndices[2]];
						glm::vec3 cr = glm::cross(
							glm::vec3(b.x - a.x, b.y - a.y, b.z - a.z),
							glm::vec3(c.x - a.x, c.y - a.y, c.z - a.z));
						const float len2 = glm::dot(cr, cr);
						if (len2 < 1e-12f) continue;              // 退化三角形
						const glm::vec3 n = cr * (1.0f / std::sqrt(len2));
						for (unsigned int k = 0; k < face.mNumIndices; k++) {
							fallbackNormals[face.mIndices[k]] = n;
						}
					}
				}

				for (unsigned int j = 0; j < mesh->mNumVertices; j++) {
					// 位置(局部坐标, 不应用 global transform)
					sub.vertices.push_back(mesh->mVertices[j].x);
					sub.vertices.push_back(mesh->mVertices[j].y);
					sub.vertices.push_back(mesh->mVertices[j].z);

					// UV
					if (mesh->HasTextureCoords(0)) {
						sub.vertices.push_back(mesh->mTextureCoords[0][j].x);
						sub.vertices.push_back(mesh->mTextureCoords[0][j].y);
					}
					else {
						sub.vertices.push_back(0.0f);
						sub.vertices.push_back(0.0f);
					}

					// 法线(局部法线矩阵)
					glm::vec3 normal;
					if (mesh->HasNormals()) {
						normal = localNormalMatrix * glm::vec3(mesh->mNormals[j].x, mesh->mNormals[j].y, mesh->mNormals[j].z);
					}
					else {
						normal = localNormalMatrix * fallbackNormals[j];
					}
					normal = glm::normalize(normal);
					sub.vertices.push_back(normal.x);
					sub.vertices.push_back(normal.y);
					sub.vertices.push_back(normal.z);
				}

				// 索引(每块几何独立, 从 0 开始)
				for (unsigned int j = 0; j < mesh->mNumFaces; j++) {
					const aiFace& face = mesh->mFaces[j];
					for (unsigned int k = 0; k < face.mNumIndices; k++) {
						sub.indices.push_back(face.mIndices[k]);
					}
				}

				outNodes[myIndex].subMeshes.push_back(std::move(sub));
			}

			// 3. 递归处理子节点
			for (unsigned int i = 0; i < node->mNumChildren; i++) {
				// ★ 必须在递归【前】抓住子节点下标:
				//   递归里子节点自己先入栈, 它的子节点再入栈,
				//   所以递归返回后的 outNodes.size()-1 是【最深的后代】, 不是子节点。
				const int childIndex = (int)outNodes.size();
				ProcessNodeInternal(node->mChildren[i], scene, globalTransform, outNodes);
				outNodes[myIndex].children.push_back(childIndex);
			}
		}
	} // namespace 结束

	bool SMeshLoader::Parse(const SPath& path, bool flipUV, SResult& out) {
		Assimp::Importer importer;
		const std::string absPath = path.toAbs().string();

		// ★ 不加 aiProcess_GenSmoothNormals: 它会【替换】模型自带的法线成平滑版本,
		//   把硬边模型的棱角磨圆。glb 是共享顶点(table.glb 只有 450 个),
		//   obj 被 assimp 的 SplitByPolygonCount 拆成每三角形独立顶点(table.obj 1524 个)
		//   —— obj 侥幸保住了硬边, glb 没有。
		//   缺法线的情况由下面的"面法线兜底"逻辑处理, 不需要 assimp 生成。
		unsigned int flags = aiProcess_Triangulate;
		if (flipUV) flags |= aiProcess_FlipUVs;

		const aiScene* scene = importer.ReadFile(absPath, flags);
		if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
			std::cerr << "[MeshLoader] Error: " << importer.GetErrorString() << std::endl;
			return false;
		}

		out.nodes.clear();
		glm::mat4 identity(1.0f);
		ProcessNodeInternal(scene->mRootNode, scene, identity, out.nodes);
		if (out.nodes.empty()) {
			std::cerr << "[MeshLoader] No nodes in: " << absPath << std::endl;
			return false;
		}
		return true;
	}

	bool SMeshLoader::Flatten(const SResult& result, float scale, const glm::vec3& pivot,
		std::vector<SSubMesh>& outSubMeshes) {
		outSubMeshes.clear();
		for (const auto& node : result.nodes) {
			for (const auto& src : node.subMeshes) {
				SSubMesh dst;
				dst.layout = src.layout;
				dst.materialIndex = src.materialIndex;
				dst.material = src.material;

				// 局部 -> 最终空间(global), 再绕 pivot 缩放
				const glm::mat3 gnm = NormalMatrix(src.globalTransform);
				dst.vertices.reserve(src.vertices.size());
				for (size_t i = 0; i + 7 < src.vertices.size(); i += 8) {
					const glm::vec4 pos(src.vertices[i], src.vertices[i + 1], src.vertices[i + 2], 1.0f);
					const glm::vec4 wp = src.globalTransform * pos;
					// ★ 绕 pivot 缩放: p' = pivot + (p - pivot) * scale
					const glm::vec3 scaled(
						(pivot.x + (wp.x - pivot.x) * scale),
						(pivot.y + (wp.y - pivot.y) * scale),
						(pivot.z + (wp.z - pivot.z) * scale));
					dst.vertices.push_back(scaled.x);
					dst.vertices.push_back(scaled.y);
					dst.vertices.push_back(scaled.z);
					// UV 不变
					dst.vertices.push_back(src.vertices[i + 3]);
					dst.vertices.push_back(src.vertices[i + 4]);
					// 法线: 用 global 的逆转置
					glm::vec3 n = gnm * glm::vec3(src.vertices[i + 5], src.vertices[i + 6], src.vertices[i + 7]);
					n = glm::normalize(n);
					dst.vertices.push_back(n.x);
					dst.vertices.push_back(n.y);
					dst.vertices.push_back(n.z);
				}
				// 索引: 每块独立, 从 0 开始
				dst.indices = src.indices;
				outSubMeshes.push_back(std::move(dst));
			}
		}
		return !outSubMeshes.empty();
	}

	bool SMeshLoader::MergeToBuffer(const std::vector<SSubMesh>& subs,
		SVertexLayout& outLayout,
		std::vector<float>& outVertices,
		std::vector<uint32_t>& outIndices) {
		if (subs.empty()) return false;
		// ★ 所有子网格合并成一个 buffer(索引要加偏移)
		outVertices.clear();
		outIndices.clear();
		outLayout = subs[0].layout;
		for (const auto& sub : subs) {
			const uint32_t offset = (uint32_t)(outVertices.size() / kFloatsPerVertex);
			outVertices.insert(outVertices.end(), sub.vertices.begin(), sub.vertices.end());
			for (uint32_t idx : sub.indices) outIndices.push_back(idx + offset);
		}
		return true;
	}

	bool SMeshLoader::Parse(const SPath& path, bool flipUV, float scale, const glm::vec3& pivot,
		SVertexLayout& outLayout,
		std::vector<float>& outVertices,
		std::vector<uint32_t>& outIndices) {
		SResult result;
		if (!Parse(path, flipUV, result)) return false;

		std::vector<SSubMesh> subs;
		if (!Flatten(result, scale, pivot, subs)) {
			std::cerr << "[MeshLoader] No geometry in: " << path.ToString() << std::endl;
			return false;
		}
		if (!MergeToBuffer(subs, outLayout, outVertices, outIndices)) return false;

		std::cout << "[MeshLoader] Loaded: " << path.toAbs().string()
			<< "  <br>  | Verts: " << outVertices.size() / kFloatsPerVertex
			<< "  <br>  | Indices: " << outIndices.size() << std::endl;
		return true;
	}

	std::shared_ptr<SMesh> SMeshLoader::Load(const SPath& path, bool flipUV, float scale) {
		SVertexLayout layout;
		std::vector<float> vertices;
		std::vector<uint32_t> indices;
		if (!Parse(path, flipUV, scale, glm::vec3(0.f), layout, vertices, indices)) {
			return nullptr;
		}

		SMesh* rawMesh = SMesh::Create(layout, vertices, indices);
		if (!rawMesh) {
			std::cerr << "[MeshLoader] Failed to create SMesh from layout!" << std::endl;
			return nullptr;
		}

		std::shared_ptr<SMesh> result(rawMesh);
		result->Type = SAssetsType::Mesh;
		result->LoadState = SAssetsLoadState::Loaded;
		return result;
	}

} // namespace Six
