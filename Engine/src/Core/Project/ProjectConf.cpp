#include "spch.h"
#include "ProjectConf.h"
#include <algorithm>

namespace Six {
	SAsset* SProjConfig::Load(SPath& path) {
		// ★ 路径就地规范化成绝对路径: 存下来的是"文件到底在哪",
		//   Save() 写回磁盘时不受调用方用什么写法打开的影响。
		path.path_str = path.ToString();
		// ★ 记住自己来自哪个文件: Save() 靠它把改动写回正确的文件
		m_path = path;
		// 直接写进成员,不走临时对象(见 ProjectConf.h 的说明)
		if (!SLoadJS(path, m_js)) {
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// 资产名(只是分组用的元信息, 查 key 时不用它)
		m_assetName = m_js.value("asset-name", std::string());
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}

	std::shared_ptr<SProjConfig> SProjConfig::Create() {
		auto conf = std::make_shared<SProjConfig>();
		conf->Type = SAssetsType::Config;
		conf->LoadState = SAssetsLoadState::Unloaded;
		return conf;
	}

	namespace {
		// 在配置集自己的 "items" 子对象里找 key。
		//   找不到 / 类型对不上 -> 返回 false(调用方用 fallback)。
		//   ★ 这里【不】跨配置集找 —— 跨配置集的平铺查找是 SProjSetting 的活。
		template <typename T>
		bool LookupInItems(const Json& js, const std::string& key, T& out) {
			if (!js.is_object()) return false;
			auto items = js.find("items");
			if (items == js.end() || !items->is_object()) return false;
			auto it = items->find(key);
			if (it == items->end()) return false;
			try {
				out = it->get<T>();
			}
			catch (const Json::exception&) {
				return false;   // 类型对不上 -> 当没这个 key
			}
			return true;
		}

		// 在配置集自己的 "items" 子对象里找 key, 返回该值的指针(没有则 nullptr)
		const Json* FindItem(const Json& js, const std::string& key) {
			if (!js.is_object()) return nullptr;
			auto items = js.find("items");
			if (items == js.end() || !items->is_object()) return nullptr;
			auto it = items->find(key);
			if (it == items->end()) return nullptr;
			return &(*it);
		}
	}

	std::string SProjConfig::GetStr(const std::string& key, const std::string& fallback) const {
		std::string v;
		return LookupInItems(m_js, key, v) ? v : fallback;
	}
	int SProjConfig::GetInt(const std::string& key, int fallback) const {
		int v = 0;
		return LookupInItems(m_js, key, v) ? v : fallback;
	}
	bool SProjConfig::GetBool(const std::string& key, bool fallback) const {
		bool v = false;
		return LookupInItems(m_js, key, v) ? v : fallback;
	}
	float SProjConfig::GetFloat(const std::string& key, float fallback) const {
		float v = 0.0f;
		return LookupInItems(m_js, key, v) ? v : fallback;
	}
	std::vector<float> SProjConfig::GetFloatArray(const std::string& key, const std::vector<float>& fallback) const {
		const Json* v = FindItem(m_js, key);
		if (!v || !v->is_array()) return fallback;
		std::vector<float> out;
		out.reserve(v->size());
		for (const auto& el : *v) {
			if (!el.is_number()) return fallback;   // 元素类型不符 -> 整体 fallback
			out.push_back(el.get<float>());
		}
		return out;
	}
	std::vector<std::string> SProjConfig::GetStrArray(const std::string& key, const std::vector<std::string>& fallback) const {
		const Json* v = FindItem(m_js, key);
		if (!v || !v->is_array()) return fallback;
		std::vector<std::string> out;
		out.reserve(v->size());
		for (const auto& el : *v) {
			if (!el.is_string()) return fallback;
			out.push_back(el.get<std::string>());
		}
		return out;
	}
	std::vector<bool> SProjConfig::GetBoolArray(const std::string& key, const std::vector<bool>& fallback) const {
		const Json* v = FindItem(m_js, key);
		if (!v || !v->is_array()) return fallback;
		std::vector<bool> out;
		out.reserve(v->size());
		for (const auto& el : *v) {
			if (!el.is_boolean()) return fallback;
			out.push_back(el.get<bool>());
		}
		return out;
	}
	bool SProjConfig::Has(const std::string& key) const {
		if (!m_js.is_object()) return false;
		auto items = m_js.find("items");
		if (items == m_js.end() || !items->is_object()) return false;
		return items->find(key) != items->end();
	}
	std::vector<std::string> SProjConfig::GetKeys() const {
		std::vector<std::string> keys;
		if (!m_js.is_object()) return keys;
		auto items = m_js.find("items");
		if (items == m_js.end() || !items->is_object()) return keys;
		for (auto it = items->begin(); it != items->end(); ++it)
			keys.push_back(it.key());
		std::sort(keys.begin(), keys.end());
		return keys;
	}
}
