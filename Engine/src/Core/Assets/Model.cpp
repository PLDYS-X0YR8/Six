#include "spch.h"
#include "../Log.h"
#include "Model.h"
#include "Json.h"
#include "../Render/MeshLoader.h"
#include "../Scene/Entity.h"
#include "../Scene/ECS/component/Transform.h"
#include "../Scene/ECS/component/RenderRes.h"
#include <glm/gtc/quaternion.hpp>
#include <cmath>

namespace Six {
	namespace {
		// ★ mat4 -> (position, rotation, scale)
		//   模型文件给的是 mat4, 而 STransform 存的是 pos/quat/scale, 要拆开。
		void DecomposeTransform(const glm::mat4& m, glm::vec3& pos, glm::quat& rot, glm::vec3& scl) {
			pos = glm::vec3(m[3][0], m[3][1], m[3][2]);
			glm::mat3 r(m);
			scl = glm::vec3(glm::length(r[0]), glm::length(r[1]), glm::length(r[2]));
			// 退化保护: 列长为 0 会让后面除以 0 -> NaN
			for (int i = 0; i < 3; ++i) {
				if (scl[i] < 1e-12f) scl[i] = 1.f;
			}
			// ★ 镜像(负缩放)判定: 用行列式符号, 不要"逐列 dot 世界轴" ——
			//   后者会把"绕 Y 转 180 度"(第 0 列 = (-1,0,0))误判成 X 镜像。
			if (glm::determinant(r) < 0.f) {
				// 有镜像的前提下, dot 判据才安全(纯旋转已经被 det>0 排除了)
				const glm::vec3 axes[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
				bool found = false;
				for (int i = 0; i < 3; ++i) {
					if (glm::dot(r[i], axes[i]) < 0.f) { scl[i] = -scl[i]; found = true; }
				}
				if (!found) {
					// 斜着镜(没有干净的轴) -> 负号给绝对值最大的轴
					int axis = 0;
					for (int i = 1; i < 3; ++i) if (scl[i] > scl[axis]) axis = i;
					scl[axis] = -scl[axis];
				}
			}
			// 去掉缩放 -> 剩下纯旋转
			r[0] /= scl.x; r[1] /= scl.y; r[2] /= scl.z;
			rot = glm::quat_cast(r);
		}

		// ★ 模型树 -> entity 树
		//   nameOverride: 只给根节点用(模型文件里的根节点名通常是 "ROOT"/文件名, 没意义)
		SEntity* BuildModelNode(SEntity* parent, const SModel& model, int nodeIndex, const std::string& nameOverride) {
			const auto& node = model.nodes[nodeIndex];
			const std::string nodeName = !nameOverride.empty() ? nameOverride
				: (node.name.empty() ? std::string("Node") : node.name);
			SEntity* e = parent->CreateChild(nodeName);
			auto* t = e->CreateComponent<STransform>();
			glm::vec3 pos, scl; glm::quat rot;
			DecomposeTransform(node.localTransform, pos, rot, scl);
			t->position = pos; t->rotation = rot; t->scale = scl;

			// ★ 该节点挂的每块几何 -> 一个子 entity(各带自己的材质)。
			//   必须拆开: SEntity::CreateComponent 同类型只允许存在一个,
			//   所以一个 entity 只能有一个 SRenderRes。
			for (size_t i = 0; i < node.subMeshes.size(); ++i) {
				const auto& sub = node.subMeshes[i];
				if (!sub.mesh) continue;
				SEntity* se = e->CreateChild(node.name + "_" + std::to_string(i));
				se->CreateComponent<STransform>();                 // 局部变换 = 单位阵
				se->CreateComponent<SRenderRes>(sub.mesh, sub.material);
			}

			for (int ci : node.children) BuildModelNode(e, model, ci, std::string());
			return e;
		}
	}

	std::shared_ptr<SModel> SModel::Create() {
		auto m = std::make_shared<SModel>();
		m->Type = SAssetsType::Model;
		m->LoadState = SAssetsLoadState::Unloaded;
		return m;
	}

	SAsset* SModel::Load(SPath& path) {
		// ★ 模型资产文件:
		//   {"asset-type":"Model","items":{"mesh":"#Mesh/table.glb","material":"//mat1.sixasset.json",
		//    "generateMaterial":true,"merge":false,"scaleFactor":1,"pivot":[0,0,0]}}
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			SIX_ERROR(std::string("[ModelAsset] 读不了: ") + path.ToString(), "ModelAsset");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		auto items = js.find("items");
		if (items == js.end() || !items->is_object()) {
			SIX_ERROR(std::string("[ModelAsset] 缺 items: ") + path.ToString(), "ModelAsset");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}

		// ---- 模型文件 ----
		const std::string meshRef = items->value("mesh", std::string());
		if (meshRef.empty()) {
			SIX_ERROR(std::string("[ModelAsset] 缺 \"mesh\": ") + path.ToString(), "ModelAsset");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// ★ merge 默认 true: 拍平成 1 块几何(和现在的 Mesh 资产行为一致)
		const bool merge = items->value("merge", true);
		const float scaleFactor = items->value("scaleFactor", 1.0f);
		// ★ pivot: 缩放中心(模型最终空间), 默认 [0,0,0] = 绕原点缩放
		glm::vec3 pivot(0.f);
		if (items->contains("pivot")) {
			const auto& pa = (*items)["pivot"];
			if (pa.is_array() && pa.size() >= 3)
				pivot = glm::vec3(pa[0].get<float>(), pa[1].get<float>(), pa[2].get<float>());
		}
		// ---- 材质: 三级优先级(和 Mesh 资产共用同一套) ----
		const bool genMat = items->value("generateMaterial", false);
		const std::string matRef = items->value("material", std::string());

		// ★ 解析 -> node 树(几何保持【局部】坐标, 节点变换由 entity 层级累积)
		SMeshLoader::SResult result;
		if (!SMeshLoader::Parse(SPath(meshRef), false, result)) {
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}

		nodes.clear();

		if (merge) {
			// ★ merge=true: 拍平成一块几何 -> 根节点 1 个 subMesh
			//   scale/pivot 只作用在这条路径(几何已经烘进顶点)
			std::vector<SMeshLoader::SSubMesh> subs;
			if (!SMeshLoader::Flatten(result, scaleFactor, pivot, subs)) {
				SIX_ERROR(std::string("[ModelAsset] 模型里没有几何: ") + meshRef, "ModelAsset");
				LoadState = SAssetsLoadState::Error;
				return nullptr;
			}
			SVertexLayout layout;
			std::vector<float> verts;
			std::vector<uint32_t> idx;
			if (!SMeshLoader::MergeToBuffer(subs, layout, verts, idx)) {
				LoadState = SAssetsLoadState::Error;
				return nullptr;
			}
			auto mesh = std::shared_ptr<SMesh>(SMesh::Create(layout, verts, idx));
			if (!mesh) {
				SIX_ERROR(std::string("[ModelAsset] 建 SMesh 失败: ") + meshRef, "ModelAsset");
				LoadState = SAssetsLoadState::Error;
				return nullptr;
			}
			// 材质: 合并成一块 -> 只能用第一个 subMesh 的材质参数
			const SMaterialParams params = subs.empty() ? SMaterialParams() : subs[0].material;
			auto mat = ResolveMaterial(genMat, matRef, params);
			if (!mat) {
				LoadState = SAssetsLoadState::Error;
				return nullptr;
			}
			SNode root;
			root.name = "Model";
			SSubMesh sm;
			sm.mesh = mesh;
			sm.material = mat;
			root.subMeshes.push_back(sm);
			nodes.push_back(std::move(root));
		} else {
			// ★ merge=false: 保留 node 树 -> 每块几何一个 SMesh(局部坐标)
			//   scaleFactor 作用在【根 entity】的 STransform::scale 上(见 Instantiate)
			//   pivot 在这条路径不生效: 缩放中心是"模型最终空间"的概念,
			//   拆成 entity 层级后每个 node 有各自的局部空间, 没有统一的缩放中心。
			if (pivot != glm::vec3(0.f)) {
				SIX_WARNING(std::string("[ModelAsset] merge=false 时 \"pivot\" 不生效") + "(缩放中心是模型最终空间的概念)。scaleFactor 会作用在根 entity 的 scale 上。", "ModelAsset");
			}
			this->scale = scaleFactor;
			for (auto& node : result.nodes) {
				SNode out;
				out.name = node.name;
				out.localTransform = node.localTransform;
				// ★ 与 result.nodes 严格同序同长度 -> children 下标直接可用
				out.children = node.children;
				for (auto& sub : node.subMeshes) {
					// 每块几何按【自己的】材质参数生成材质
					//   -> merge:false 时自然得到"绿色桌面 + 灰白桌腿"(Unity 的行为)
					auto mat = ResolveMaterial(genMat, matRef, sub.material);
					if (!mat) {
						LoadState = SAssetsLoadState::Error;
						return nullptr;
					}
					auto mesh = std::shared_ptr<SMesh>(SMesh::Create(sub.layout, sub.vertices, sub.indices));
					if (!mesh) {
						SIX_ERROR(std::string("[ModelAsset] 建 SMesh 失败: ") + meshRef, "ModelAsset");
						LoadState = SAssetsLoadState::Error;
						return nullptr;
					}
					SSubMesh sm;
					sm.mesh = mesh;
					sm.material = mat;
					out.subMeshes.push_back(sm);
				}
				nodes.push_back(std::move(out));
			}
		}

		LoadState = SAssetsLoadState::Loaded;
		return this;
	}

	SEntity* SModel::Instantiate(SEntity* parent, const std::string& name) {
		if (!parent || nodes.empty()) return nullptr;
		// ★ merge=true: 拍平后只剩根节点 + 一块几何 -> 直接 1 个 entity(不拆子层)
		if (nodes.size() == 1 && nodes[0].children.empty() && nodes[0].subMeshes.size() == 1) {
			SEntity* e = parent->CreateChild(name.empty() ? "Model" : name);
			auto* t = e->CreateComponent<STransform>();
			// ★ merge=true 的几何已经烘进顶点(带 scale/pivot), 局部变换用单位阵
			//   rotation 用显式的单位四元数, 不要用 glm::quat() —— 那是零长度四元数
			t->position = glm::vec3(0.f);
			t->rotation = glm::quat(1.f, 0.f, 0.f, 0.f);
			t->scale = glm::vec3(1.f);
			const auto& sub = nodes[0].subMeshes[0];
			if (sub.mesh) e->CreateComponent<SRenderRes>(sub.mesh, sub.material);
			return e;
		}
		// ★ merge=false: 按 node 树递归
		//   根 entity 用调用方给的 name(模型文件里的根节点名没意义)
		const std::string rootName = !name.empty() ? name
			: (nodes[0].name.empty() ? std::string("Model") : nodes[0].name);
		SEntity* root = BuildModelNode(parent, *this, 0, rootName);
		// ★ scaleFactor 只作用在【根 entity】上:
		//   施加在每个 node 上会被层级累积(父的 scale × 子的 scale -> 缩放平方),
		//   施加在根上才是"整个模型缩放 N 倍"(和 Unity 的 root transform scale 一致)。
		if (root && scale != 1.f) {
			auto* t = root->GetComponent<STransform>();
			if (t) t->scale *= scale;
		}
		return root;
	}
}
