#pragma once
#include "../Assets/AssetsManager.h"
#include "../Assets/Json.h"

namespace Six {
	class SIXAPI SAudioRes : public SAsset {
	public:
		SAudioRes() = default;
		virtual ~SAudioRes() = default;
		static std::shared_ptr<SAudioRes> Create();
		SAsset* Load(SPath& path) override;
		SEntity* Instantiate(SEntity* parent, const std::string& name) override;
		std::string GetAudioPath() const { return m_audioPath; }
		std::string GetAudioPath() { return m_audioPath; }
	private:
		Json m_js;
		std::string m_audioPath;
	};
}