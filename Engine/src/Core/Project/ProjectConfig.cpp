#include "spch.h"
#include "ProjectConfig.h"
#include "Project.h"
#include "../AppContext.h"

namespace Six {
	// ★ 全是薄转发: 真正的实现在 SProjSetting / SProject 里
	//   (json 相关的查找逻辑关在 ProjectSetting.cpp, 这里只碰头文件)

	bool SHasProjectConfig() {
		return Six::SGetProject()->IsLoaded();
	}

	// ---------------- 平铺查找(所有配置集里第一个命中) ----------------
	std::string SGetConfigStr(const std::string& key, const std::string& fallback) {
		return Six::SGetProject()->GetConfigStr(key, fallback);
	}
	int SGetConfigInt(const std::string& key, int fallback) {
		return Six::SGetProject()->GetConfigInt(key, fallback);
	}
	bool SGetConfigBool(const std::string& key, bool fallback) {
		return Six::SGetProject()->GetConfigBool(key, fallback);
	}

	float SGetConfigFloat(const std::string& key, float fallback)
	{
		return Six::SGetProject()->GetConfigFloat(key, fallback);
	}

	// ---------------- ★ 指定配置集 ----------------
	std::string SGetConfigStrIn(const std::string& configName, const std::string& key, const std::string& fallback) {
		return Six::SGetProject()->GetConfigStrIn(configName, key, fallback);
	}
	int SGetConfigIntIn(const std::string& configName, const std::string& key, int fallback) {
		return Six::SGetProject()->GetConfigIntIn(configName, key, fallback);
	}
	bool SGetConfigBoolIn(const std::string& configName, const std::string& key, bool fallback) {
		return Six::SGetProject()->GetConfigBoolIn(configName, key, fallback);
	}
	float SGetConfigFloatIn(const std::string& configName, const std::string& key, float fallback) {
		return Six::SGetProject()->GetConfigFloatIn(configName, key, fallback);
	}
	std::vector<float> SGetConfigFloatArrayIn(const std::string& configName, const std::string& key, const std::vector<float>& fallback) {
		return Six::SGetProject()->GetConfigFloatArrayIn(configName, key, fallback);
	}
	std::vector<std::string> SGetConfigStrArrayIn(const std::string& configName, const std::string& key, const std::vector<std::string>& fallback) {
		return Six::SGetProject()->GetConfigStrArrayIn(configName, key, fallback);
	}
	std::vector<bool> SGetConfigBoolArrayIn(const std::string& configName, const std::string& key, const std::vector<bool>& fallback) {
		return Six::SGetProject()->GetConfigBoolArrayIn(configName, key, fallback);
	}

	// ---------------- ★ 拿对象 / 拿列表 ----------------
	const SProjConfig* SGetConfig(const std::string& configName) {
		return Six::SGetProject()->GetConfigByName(configName);
	}
	std::vector<std::string> SGetConfigNames() {
		return Six::SGetProject()->GetConfigSetNames();
	}
	std::vector<std::string> SGetConfigKeys() {
		return Six::SGetProject()->GetAllConfigKeys();
	}

	bool SSaveProjectConfig() {
		return Six::SGetProject()->Save();
	}
}
