#include "spch.h"
#include "Mesh.h"
#include "MeshLoader.h"
#include "../Assets/Json.h"
#include "graphicObj/Material.h"
#include "RenderAPI.h"
#include "Core/Platform/GL/GLMesh.h"
#include "Core/Scene/Entity.h"
#include "Core/Scene/ECS/component/Transform.h"
#include "Core/Scene/ECS/component/RenderRes.h"

namespace Six {
	// 工厂: 按当前渲染后端创建对应实现(参照 STexture::Create 的写法)
	SMesh* SMesh::Create(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL: return S_GLMesh::Create(layout, vertices, indices);
		}
		return nullptr;
	}

	// 空壳工厂: 只有对象, 没有顶点数据
	SMesh* SMesh::Create() {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL: return S_GLMesh::Create();
		}
		return nullptr;
	}

	SAsset* SMesh::Load(SPath& path) {
		// ★ 网格资产文件: {"asset-type":"Mesh","items":{"mesh":"#Mesh/teapot.obj","material":"//mat1.sixasset.json"}}
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			std::cerr << "[MeshAsset] cannot read: " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		auto items = js.find("items");
		if (items == js.end() || !items->is_object()) {
			std::cerr << "[MeshAsset] no items: " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// ---- 模型文件: 直接解析填进【这个】实例 ----
		const std::string meshRef = items->value("mesh", std::string());
		if (meshRef.empty()) {
			std::cerr << "[MeshAsset] no \"mesh\" : " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		const float scale = items->value("scaleFactor", 1.0f);
		// ★ pivot: 缩放中心(模型最终空间), 默认 [0,0,0] = 绕原点缩放
		glm::vec3 pivot(0.f);
		if (items->contains("pivot")) {
			const auto& pa = (*items)["pivot"];
			if (pa.is_array() && pa.size() >= 3)
				pivot = glm::vec3(pa[0].get<float>(), pa[1].get<float>(), pa[2].get<float>());
		}

		// ★ 先出 node 树再拍平 —— 材质参数要从 subMesh 里拿(generateMaterial 用)
		//   只解析不建对象: 这样才能把数据填进【这个】实例,
		//   而不是另造一个 SMesh 再搬数据。
		const SPath modelPath(meshRef);
		SMeshLoader::SResult result;
		if (!SMeshLoader::Parse(modelPath, false, result)) {
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		std::vector<SMeshLoader::SSubMesh> subs;
		if (!SMeshLoader::Flatten(result, scale, pivot, subs)) {
			std::cerr << "[MeshAsset] 模型里没有几何: " << meshRef << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}

		// ---- 材质: 三级优先级 ----
		//   1) generateMaterial=true -> 从模型自带材质参数生成纯色材质
		//   2) 否则 material 字段非空    -> 用指定的材质资产
		//   3) 都没有                   -> 引擎默认材质
		const bool genMat = items->value("generateMaterial", false);
		const std::string matRef = items->value("material", std::string());
		// ★ merge=true 时整个模型合并成 1 个 SMesh -> 只能有 1 个材质
		//   -> 用第一个 subMesh 的材质参数
		const SMaterialParams params = subs.empty() ? SMaterialParams() : subs[0].material;
		material = ResolveMaterial(genMat, matRef, params);
		if (!material) {
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}

		// ---- 合并成单 buffer ----
		SVertexLayout layout;
		std::vector<float> vertices;
		std::vector<uint32_t> indices;
		if (!SMeshLoader::MergeToBuffer(subs, layout, vertices, indices)) {
			std::cerr << "[MeshAsset] 合并顶点失败: " << meshRef << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// 重新上传前先释放旧的 GL 资源, 否则 VAO/VBO/EBO 泄漏
		if (m_VAO) Destroy();
		m_layout = layout;
		m_vertices = std::move(vertices);
		m_indices = std::move(indices);
		// 上传到 GPU(虚函数 -> S_GLMesh::MeshSetup)
		MeshSetup();
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}
	SEntity* SMesh::Instantiate(SEntity* parent, const std::string& name) {
		if (!parent) return nullptr;
		// ★ 拿自己的 shared_ptr: SRenderRes 要持有 shared_ptr<SMesh>,
		//   但绝不能在这儿 new 一个 —— 资产归 AssetManager 管, 自己 new 会 double free。
		//   Self() 锁出来的和 Manager 持有的是同一个控制块。
		auto self = std::static_pointer_cast<SMesh>(Self());
		if (!self) {
			std::cerr << "[MeshAsset] Instantiate: 资产没被 AssetManager 注册, 拿不到 shared_ptr" << std::endl;
			return nullptr;
		}
		SEntity* e = parent->CreateChild(name.empty() ? "Mesh" : name);
		if (!e) return nullptr;
		// ★ 建一个【单位】transform:
		//   位置/旋转由场景文件里的 STransform 组件覆盖
		//   (组件"同类型唯一", 后建的会拿到同一个组件再改属性, 不会新建第二个)。
		//   STtransform 默认已经是 position(0) + 单位四元数 + scale(1);
		//   旋转特意用显式单位四元数 —— glm::quat() 是零长度四元数(见 Transform.h 注释)。
		e->CreateComponent<STransform>();
		// ★ 几何 + 材质: 与资产共享同一份
		e->CreateComponent<SRenderRes>(self, material);
		return e;
	}
}
