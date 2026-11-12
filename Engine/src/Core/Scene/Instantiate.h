#pragma once
#include "spch.h"
#include "Core/Assets/AssetsManager.h"
#include <memory>
#include <string>

namespace Six {
	class SEntity;

	// ★ 通用实例化: 把资产变成场景里的 entity。
	//   派发点 = SAsset::Instantiate 虚函数 —— 资产自己决定怎么实例化:
	//     SModel        -> 按 node 树建 entity 层级
	//     SPrefab(以后) -> 建预制体
	//   ★ 以后加新资产类型只加类型 + 覆盖虚函数, 这个入口一个字不用改。
	//
	//   ★ 刻意【不】提供 entity -> entity 的克隆:
	//     组件/程序/系统一律"同类型唯一", 克隆要牵扯每一种组件的复制方式。
	//     需要"摆两个一样的物体"时, 用同一个 Model 资产实例化两次就行。
	//
	//   用法:
	//     auto h = SAssetsManager::GetInstance().LoadAsset(SPath("//table.sixasset.json"));
	//     auto root = Instantiate(GetActiveScene(), h, "Table");
	SIXAPI SEntity* Instantiate(SEntity* parent, const SAssetsHandle& handle, const std::string& name = "");
	SIXAPI SEntity* Instantiate(SEntity* parent, const std::shared_ptr<SAsset>& asset, const std::string& name = "");
}
