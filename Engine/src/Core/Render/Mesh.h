#pragma once
#include "spch.h"
#include <glm/glm.hpp>
#include "../Assets/AssetsManager.h"

namespace Six {
	// 前置声明即可: SMesh 要持有材质引用, 但不需要 Material.h 的全部细节
	class SMaterial;

	struct SIXAPI SVertexElement {
		int location = 0;
		int size = 0;
		int type = 0;
		int offset = 0;
		SVertexElement(int l,int s,int t,int o)
			:location(l),size(s),type(t),offset(o){ }
	};
	struct SIXAPI SVertexLayout {
		std::vector<SVertexElement> elements;
		int stride = 0;
	};
	// ★ 必须是 public 继承: class 默认 private 继承, private 的话
	//   1) SAsset 的 public 成员(Type/LoadState) 在 SMesh* 上访问不到
	//   2) SAssetsHandle::Get<SMesh>() 里的 dynamic_cast 会永远返回 nullptr
	class SIXAPI SMesh : public SAsset {
	public:
		static SMesh* Create(SVertexLayout& layout, std::vector<float>& vertices, std::vector<uint32_t>& indices);
		// ★ 空壳工厂: 只造对象不填数据, 等 Load(path) 把顶点读进来。
		static SMesh* Create();
		// ★ 资产自己读盘。网格资产文件长这样:
		//     {"asset-type":"Mesh","items":{"mesh":"#Mesh/teapot.obj","material":"//mat1.sixasset.json"}}
		//   -> 读 json -> 解析 mesh 指向的模型文件填顶点 -> 顺着 material 引用拿材质
		//   成功返回 this, 失败返回 nullptr。
		//   ★ 实现在 Mesh.cpp(不是 GL 层) —— assimp 头文件不进 GL 类。
		SAsset* Load(SPath& path) override;
		SEntity* Instantiate(SEntity* parent, const std::string& name) override;
		// ★ 网格资产可以自带材质引用(见 teapot.sixasset.json 的 "material" 字段)
		std::shared_ptr<SMaterial> material;
		virtual void Destroy() = 0;
		virtual void MeshSetup() = 0;
		virtual void Bind() const = 0;
		virtual void Unbind() const = 0;
		// ★ 实例化绘制: 一次画 count 个实例。
		//   引擎【统一】走 glDrawElementsInstanced —— 单体就是 count=1 的批次,
		//   所以 shader 里只有 iTransform attribute, 没有 uTransform uniform 分支。
		virtual void Draw(int instanceCount = 1) const = 0;
		// ★ 上传本批次的实例矩阵(每个实例一个 mat4)并绑定到 instance VBO。
		//   矩阵数据由调用方保证在本次 Draw 之前有效。
		virtual void BindInstances(const glm::mat4* matrices, int count) = 0;
	protected:
		std::vector<float> m_vertices;
		std::vector<uint32_t> m_indices;
		uint32_t m_VAO = 0, m_VBO = 0,m_EBO = 0;
		SVertexLayout m_layout;
	};
}