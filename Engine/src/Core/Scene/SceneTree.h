#pragma once
#include "spch.h"
#include "Core/Assets/AssetsManager.h"
#include "Core/Assets/Json.h"

namespace Six {
	class SIXAPI SSceneTree : public SAsset {
	public:
		SSceneTree() = default;
		virtual ~SSceneTree() = default;
		SAsset* Load(SPath& path) override;
		SEntity* BuildScene(const std::string& name);
		SEntity* Instantiate(SEntity* parent, const std::string& name) override;
		bool Apply();
		static std::shared_ptr<SSceneTree> Create();
	private:
		SEntity* m_obj = nullptr;
		Json m_root;
	};
}