#include "spch.h"
#include "Instantiate.h"
#include "Entity.h"
#include <iostream>

namespace Six {
	SEntity* Instantiate(SEntity* parent, const std::shared_ptr<SAsset>& asset, const std::string& name) {
		if (!parent || !asset) return nullptr;
		// ★ 资产自己决定怎么实例化(SModel 覆盖了 SAsset::Instantiate)
		return asset->Instantiate(parent, name);
	}

	SEntity* Instantiate(SEntity* parent, const SAssetsHandle& handle, const std::string& name) {
		if (!parent || !handle.IsValid()) return nullptr;
		auto& mgr = SAssetsManager::GetInstance();
		auto asset = mgr.GetAssetAs<SAsset>(handle.uuid);
		if (!asset) {
			std::cerr << "[Instantiate] 资产句柄无效: uuid=" << handle.uuid << std::endl;
			return nullptr;
		}
		return Instantiate(parent, asset, name);
	}
}
