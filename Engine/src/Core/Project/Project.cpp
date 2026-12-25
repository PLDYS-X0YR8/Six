#include "spch.h"
#include "../Log.h"
#include "Project.h"

namespace Six {
	SProject::SProject(const SPath& path) {
		m_setting = std::make_unique<SProjSetting>();
		// ★ 不能丢掉返回值: 加载失败必须留下状态,否则调用方无从察觉
		m_loaded = m_setting->Load(path);
		if (!m_loaded && !path.path_str.empty()) {
			SIX_ERROR(std::string("项目配置加载失败: ") + path.ToString(), "Project");
		}
	}

	const std::string& SProject::GetName() const {
		return m_setting->GetName();
	}
	bool SProject::LoadAssets() const {
		return m_setting ? m_setting->LoadAssets() : false;
	}
	const std::string& SProject::GetEntryPoint() const {
		return m_setting->GetEntryPoint();
	}
	SPath SProject::GetAssetsPath() const {
		return m_setting->GetAssetsPath();
	}
	std::string SProject::GetConfigStr(const std::string& key, const std::string& fallback) const {
		return m_setting->GetConfigStr(key, fallback);
	}
	int SProject::GetConfigInt(const std::string& key, int fallback) const {
		return m_setting->GetConfigInt(key, fallback);
	}
	bool SProject::GetConfigBool(const std::string& key, bool fallback) const {
		return m_setting->GetConfigBool(key, fallback);
	}

	float SProject::GetConfigFloat(const std::string& key, float fallback) const
	{
		return m_setting->GetConfigFloat(key, fallback);
	}

	std::string* SProject::GetNameP() const {
		return m_setting->GetNameP();
	}
	std::string* SProject::GetEntryPointP() const {
		return m_setting->GetEntryPointP();
	}
	SPath* SProject::GetAssetsPathP() const {
		return m_setting->GetAssetsPathP();
	}
	std::string* SProject::GetConfigStrP(const std::string& key, const std::string& fallback) const {
		return m_setting->GetConfigStrP(key, fallback);
	}
	int* SProject::GetConfigIntP(const std::string& key, int fallback) const {
		return m_setting->GetConfigIntP(key, fallback);
	}
	bool* SProject::GetConfigBoolP(const std::string& key, bool fallback) const {
		return m_setting->GetConfigBoolP(key, fallback);
	}

	std::vector<std::string> SProject::GetConfigSetNames() const {
		return m_setting->GetConfigSetNames();
	}
	const SProjConfig* SProject::GetConfigByName(const std::string& name) const {
		return m_setting ? m_setting->GetConfigByName(name) : nullptr;
	}
	std::string SProject::GetConfigStrIn(const std::string& configName, const std::string& key, const std::string& fallback) const {
		return m_setting ? m_setting->GetConfigStrIn(configName, key, fallback) : fallback;
	}
	int SProject::GetConfigIntIn(const std::string& configName, const std::string& key, int fallback) const {
		return m_setting ? m_setting->GetConfigIntIn(configName, key, fallback) : fallback;
	}
	bool SProject::GetConfigBoolIn(const std::string& configName, const std::string& key, bool fallback) const {
		return m_setting ? m_setting->GetConfigBoolIn(configName, key, fallback) : fallback;
	}
	float SProject::GetConfigFloatIn(const std::string& configName, const std::string& key, float fallback) const
	{
		return m_setting ? m_setting->GetConfigFloatIn(configName, key, fallback) : fallback;
	}
	std::vector<float> SProject::GetConfigFloatArrayIn(const std::string& configName, const std::string& key, const std::vector<float>& fallback) const {
		return m_setting ? m_setting->GetConfigFloatArrayIn(configName, key, fallback) : fallback;
	}
	std::vector<std::string> SProject::GetConfigStrArrayIn(const std::string& configName, const std::string& key, const std::vector<std::string>& fallback) const {
		return m_setting ? m_setting->GetConfigStrArrayIn(configName, key, fallback) : fallback;
	}
	std::vector<bool> SProject::GetConfigBoolArrayIn(const std::string& configName, const std::string& key, const std::vector<bool>& fallback) const {
		return m_setting ? m_setting->GetConfigBoolArrayIn(configName, key, fallback) : fallback;
	}
	std::vector<std::string> SProject::GetAllConfigKeys() const {
		return m_setting ? m_setting->GetAllConfigKeys() : std::vector<std::string>();
	}
	std::vector<std::string> SProject::GetAllConfigNames() const
	{
		return m_setting ? m_setting->GetAllConfigNames() : std::vector<std::string>();
	}
	std::string SProject::GetMeta(const std::string& key, const std::string& fallback) const {
		return m_setting->GetMeta(key, fallback);
	}
	bool SProject::Save() const {
		return m_setting->Save();
	}
}
