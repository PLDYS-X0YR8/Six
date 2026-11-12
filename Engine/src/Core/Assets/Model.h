#pragma once
#include "spch.h"
#include "AssetsManager.h"
#include "../Render/Mesh.h"
#include "../Render/graphicObj/Material.h"
#include <glm/glm.hpp>

namespace Six {
	class SIXAPI SModel : public SAsset {
	public:
		// ★ 一块几何(对应 aiScene 的 aiMesh)
		struct SSubMesh {
			std::shared_ptr<SMesh> mesh;
			std::shared_ptr<SMaterial> material;
		};
		// ★ 一个节点(对应 aiScene 的 aiNode) —— 直接拥有挂在它上面的几何。
		//   不另开一个平行的 subMeshes 数组 + meshIndices 间接索引:
		//   数据挨着放, 遍历时不用查间接索引, 和 aiScene 的结构一致。
		struct SNode {
			std::string name;
			glm::mat4 localTransform = glm::mat4(1.f);   // ★ 相对父节点的局部变换
			std::vector<SSubMesh> subMeshes;              // ★ 挂在这个节点上的几何
			std::vector<int> children;                    // 子节点下标
		};

		std::vector<SNode> nodes;         // nodes[0] 是根

		// ★ 资产级缩放(对应 json 里的 "scaleFactor"):
		//   merge=true  -> 已经烘进顶点, 这里保持 1
		//   merge=false -> 作用在【根 entity】的 STransform::scale 上
		//     (只能作用在根上: 施加在每个 node 上会被层级累积成平方)
		float scale = 1.f;

		// ★ 建空壳工厂
		static std::shared_ptr<SModel> Create();
		// ★ 资产自己读盘
		SAsset* Load(SPath& path) override;
		// ★ 覆盖派发点: 模型 -> entity 层级
		//   (SAsset::Instantiate 默认返回 nullptr, 只有 SModel 支持)
		SEntity* Instantiate(SEntity* parent, const std::string& name) override;
	};
}
