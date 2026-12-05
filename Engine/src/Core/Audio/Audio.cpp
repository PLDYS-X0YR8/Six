#include "spch.h"
#include "Audio.h"
#include "../Log.h"

namespace Six {
	std::shared_ptr<SAudioRes> SAudioRes::Create() {
		auto m = std::make_shared<SAudioRes>();
		m->LoadState = SAssetsLoadState::Unloaded;
		return m;
	}
	SAsset* SAudioRes::Load(SPath& path) {
		if (!SLoadJS(path, m_js)) {
			SIXLOG(SLogLevel::Error, "failed to load audio asset: " + path.ToString(), "Audio Loader");
			return nullptr;
		}
		if(m_js.contains("items")){
			if (m_js["items"].contains("path")) {
				SPath realPath(m_js["items"]["path"].get<std::string>());
				m_audioPath = realPath.ToString();
			}
		}
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}
	SEntity* SAudioRes::Instantiate(SEntity* parent, const std::string& name) {
		return nullptr;
	}
}