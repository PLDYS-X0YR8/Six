#include "spch.h"
#include "../Log.h"
#include "AssetsManager.h"
#include "Json.h"
#include <iostream>

namespace Six {
	const char* SAssetsTypeName(SAssetsType type) {
		switch (type) {
		case SAssetsType::Texture:   return "Texture";
		case SAssetsType::Mesh:      return "Mesh";
		case SAssetsType::Material:  return "Material";
		case SAssetsType::Model:     return "Model";
		case SAssetsType::Shader:    return "Shader";
		case SAssetsType::SceneTree: return "SceneTree";
		case SAssetsType::Config:    return "Config";
		case SAssetsType::Json:      return "Json";
		case SAssetsType::Audio:     return "Audio";
		case SAssetsType::Unknown:   break;
		}
		return "Unknown";
	}

	SAssetsType SAssetsTypeFromName(const std::string& name) {
		if (name == "Texture")   return SAssetsType::Texture;
		if (name == "Mesh")      return SAssetsType::Mesh;
		if (name == "Material")  return SAssetsType::Material;
		if (name == "Model")     return SAssetsType::Model;
		if (name == "Shader")    return SAssetsType::Shader;
		if (name == "SceneTree") return SAssetsType::SceneTree;
		if (name == "Config")    return SAssetsType::Config;
		if (name == "Json")      return SAssetsType::Json;
		if (name == "Audio")      return SAssetsType::Audio;
		return SAssetsType::Unknown;
	}

	void SAssetsManager::RegisterLoader(SAssetsType type, SAssetLoaderFn loader) {
		m_Loaders[type] = std::move(loader);
	}

	void SAssetsManager::RegisterCreator(SAssetsType type, SAssetCreatorFn creator) {
		m_Creators[type] = std::move(creator);
	}

	SAssetsHandle SAssetsManager::LoadAsset(const SPath& path) {
		const std::string key = path.ToString();
		auto it = m_PathToUuid.find(key);
		if (it != m_PathToUuid.end()) {
			return { it->second };              // 已经加载过, 直接返回旧句柄
		}

		// 先读文件头认类型: 资产文件用 "asset-type" 声明自己是什么
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			SIX_ERROR(std::string("[Assets] Failed to load: ") + key, "Assets");
			return {};
		}
		const SAssetsType type = SAssetsTypeFromName(js.value("asset-type", std::string()));
		if (type == SAssetsType::Unknown) {
			SIX_ERROR(std::string("[Assets] Asset file doesn't specify \"asset-type\" (or unrecognized type): ") + key, "Assets");
			return {};
		}
		// ★ 优先走"建空壳 -> 调资产自己的 Load(path)"这条路:
		//   读文件的活儿由资产自己干(它知道自己的文件格式),
		//   Manager 只管建壳 / 派发 / 去重 / 生命周期。
		auto cf = m_Creators.find(type);
		if (cf != m_Creators.end() && cf->second) {
			std::shared_ptr<SAsset> asset = cf->second();
			if (!asset) {
				SIX_ERROR(std::string("[Assets] Creator failed for type ") + SAssetsTypeName(type) + ": " + key, "Assets");
				return {};
			}
			asset->Type = type;
			asset->LoadState = SAssetsLoadState::Loading;
			// ★ 拷一份给资产: 它拿到的是【可写】引用, 可以就地规范化路径
			SPath p = path;
			if (!asset->Load(p)) {
				asset->LoadState = SAssetsLoadState::Error;
				SIX_ERROR(std::string("[Assets] Asset load failed: ") + key, "Assets");
				return {};
			}
			asset->LoadState = SAssetsLoadState::Loaded;
			return RegisterAsset(key, asset,path.path_str);
		}

		// 回退: 老的"一次性 loader"路径(自己读盘 + 自己造对象)
		auto lf = m_Loaders.find(type);
		if (lf == m_Loaders.end() || !lf->second) {
			SIX_ERROR(std::string("[Assets] No creator/loader registered for type ") + SAssetsTypeName(type) + ": " + key, "Assets");
			return {};
		}

		std::shared_ptr<SAsset> asset = lf->second(path);
		if (!asset) return {};
		asset->Type = type;
		asset->LoadState = SAssetsLoadState::Loaded;
		return RegisterAsset(key, asset, path.path_str);
	}
}
