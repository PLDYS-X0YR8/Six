#include "spch.h"
#include "ProjectConf.h"
#include "../Log.h"
#include <algorithm>
#include <cstring>

namespace Six {
	namespace {
		// ★ 资产名兜底: 文件名去掉 .sixasset.json / .sixassets.json / .json 后缀。
		//   为什么必须有兜底: 资产名会一路传到 UI 的 ImGui::Selectable(label),
		//   而 ImGui 的 ImHashStr("",0,seed) 对空串直接返回 seed(== 窗口自己的 ID)
		//   -> ItemAdd() 里 IM_ASSERT(id != window->ID) 当场炸。
		std::string FallbackAssetName(const SPath& path) {
			std::string n = SPathToUtf8(path.ToPath().filename());
			static const char* kSuffixes[] = { ".sixasset.json", ".sixassets.json", ".json" };
			for (const char* suf : kSuffixes) {
				const size_t len = std::strlen(suf);
				if (n.size() > len && n.compare(n.size() - len, len, suf) == 0) {
					n.resize(n.size() - len);
					break;
				}
			}
			return n.empty() ? std::string("Config") : n;
		}
	}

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
		// ★ 兜底: 不能是空串(理由见 FallbackAssetName 的注释)
		if (m_assetName.empty()) {
			m_assetName = FallbackAssetName(path);
			SIXLOG(SLogLevel::Warning, "Config asset has no \"asset-name\", fallback to: " + m_assetName, "ProjectConf");
		}
		m_name = m_assetName;
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}

	std::shared_ptr<SProjConfig> SProjConfig::Create() {
		auto conf = std::make_shared<SProjConfig>();
		conf->Type = SAssetsType::Config;
		conf->LoadState = SAssetsLoadState::Unloaded;
		return conf;
	}

	// ---------------- 可编辑(P 版本) ----------------
	namespace {
		// 在 json 的 "items" 子对象里找 key 的值(找不到返回 nullptr)
		const Json* FindItemValue(const Json& js, const std::string& key) {
			if (!js.is_object()) return nullptr;
			auto items = js.find("items");
			if (items == js.end() || !items->is_object()) return nullptr;
			auto it = items->find(key);
			if (it == items->end()) return nullptr;
			return &(*it);
		}
	}

	SConfValueType SProjConfig::GetValueType(const std::string& key) const {
		const Json* v = FindItemValue(m_js, key);
		if (!v) return SConfValueType::Unknown;
		if (v->is_boolean()) return SConfValueType::Bool;
		if (v->is_number_integer()) return SConfValueType::Int;
		if (v->is_number_float()) return SConfValueType::Float;
		if (v->is_string()) return SConfValueType::String;
		if (v->is_array()) return SConfValueType::Array;
		// ★ Color: 对象形式 {"r":..,"g":..,"b":..,"a":..}
		if (v->is_object() && v->contains("r") && v->contains("g") && v->contains("b"))
			return SConfValueType::Color;
		return SConfValueType::Unknown;
	}

	SProjConfig::Slot& SProjConfig::EnsureSlot(const std::string& key) {
		auto it = m_slots.find(key);
		if (it != m_slots.end()) return it->second;
		Slot s;
		const Json* v = FindItemValue(m_js, key);
		if (v) {
			if (v->is_boolean())             { s.type = SConfValueType::Bool;   s.b = v->get<bool>(); }
			else if (v->is_number_integer()) { s.type = SConfValueType::Int;    s.i = v->get<int>(); }
			else if (v->is_number_float())   { s.type = SConfValueType::Float;  s.f = v->get<float>(); }
			else if (v->is_string())         { s.type = SConfValueType::String; s.str = v->get<std::string>(); }
			else if (v->is_array())          { s.type = SConfValueType::Array;  s.str = v->dump(); }
			// ★ Color: 对象形式 {"r":..,"g":..,"b":..,"a":..}
			else if (v->is_object() && v->contains("r") && v->contains("g") && v->contains("b")) {
				s.type = SConfValueType::Color;
				auto num = [&](const char* k, float def) -> float {
					auto it = v->find(k);
					if (it == v->end() || !it->is_number()) return def;
					return it->get<float>();
				};
				s.color[0] = num("r", 0.0f);
				s.color[1] = num("g", 0.0f);
				s.color[2] = num("b", 0.0f);
				s.color[3] = num("a", 1.0f);
			}
			else                             { s.type = SConfValueType::String; s.str = v->dump(); }
		}
		else {
			s.type = SConfValueType::Unknown;
		}
		// 原值快照: 后面用它判断"到底改没改"
		s.origStr = s.str; s.origI = s.i; s.origB = s.b; s.origF = s.f;
		// ★ origColor 也要快照 —— 漏了的话, 光是【读】一次颜色就会被判成"改过",
		//   于是打开面板不动它、随手点个 Save 也会把这个文件重写一遍。
		for (int k = 0; k < 4; ++k) s.origColor[k] = s.color[k];
		return m_slots.emplace(key, std::move(s)).first->second;
	}

	bool SProjConfig::IsSlotDirty(const Slot& s) {
		switch (s.type) {
		case SConfValueType::Bool:   return s.b != s.origB;
		case SConfValueType::Int:    return s.i != s.origI;
		case SConfValueType::Float:  return s.f != s.origF;
		case SConfValueType::String:
		case SConfValueType::Array:  return s.str != s.origStr;
		case SConfValueType::Color:
			return s.color[0] != s.origColor[0] || s.color[1] != s.origColor[1]
				|| s.color[2] != s.origColor[2] || s.color[3] != s.origColor[3];
		default: return false;
		}
	}

	std::string* SProjConfig::GetStrP(const std::string& key, const std::string& fallback) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::String; s.str = fallback; s.origStr = fallback;
		}
		if (s.type != SConfValueType::String) return nullptr;
		return &s.str;
	}
	int* SProjConfig::GetIntP(const std::string& key, int fallback) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::Int; s.i = fallback; s.origI = fallback;
		}
		// ★ int / float 互转: json 里 1280 也能当 float 编辑(反之亦然)
		if (s.type == SConfValueType::Float) {
			s.i = (int)s.f; s.origI = s.i;
			s.type = SConfValueType::Int;
		}
		if (s.type != SConfValueType::Int) return nullptr;
		return &s.i;
	}
	bool* SProjConfig::GetBoolP(const std::string& key, bool fallback) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::Bool; s.b = fallback; s.origB = fallback;
		}
		if (s.type != SConfValueType::Bool) return nullptr;
		return &s.b;
	}
	float* SProjConfig::GetFloatP(const std::string& key, float fallback) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::Float; s.f = fallback; s.origF = fallback;
		}
		if (s.type == SConfValueType::Int) {
			s.f = (float)s.i; s.origF = s.f;
			s.type = SConfValueType::Float;
		}
		if (s.type != SConfValueType::Float) return nullptr;
		return &s.f;
	}
	std::string* SProjConfig::GetArrayJsonP(const std::string& key) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::Array; s.str = "[]"; s.origStr = "[]";
		}
		if (s.type != SConfValueType::Array) return nullptr;
		return &s.str;
	}
	float* SProjConfig::GetColorP(const std::string& key) {
		Slot& s = EnsureSlot(key);
		if (s.type == SConfValueType::Unknown) {
			s.type = SConfValueType::Color;
			s.color[0] = s.color[1] = s.color[2] = 0.0f; s.color[3] = 1.0f;
			s.origColor[0] = s.origColor[1] = s.origColor[2] = 0.0f; s.origColor[3] = 1.0f;
		}
		if (s.type != SConfValueType::Color) return nullptr;
		return s.color;
	}

	bool SProjConfig::HasPendingChanges() const {
		for (const auto& kv : m_slots) {
			if (IsSlotDirty(kv.second)) return true;
		}
		return false;
	}

	bool SProjConfig::ApplySlots(std::string* errMsg) {
		if (m_slots.empty()) return true;
		if (!m_js.is_object()) return true;
		if (!m_js.contains("items") || !m_js["items"].is_object()) m_js["items"] = Json::object();
		for (const auto& kv : m_slots) {
			const std::string& key = kv.first;
			const Slot& s = kv.second;
			if (!IsSlotDirty(s)) continue;          // 没改就不动
			switch (s.type) {
			case SConfValueType::Bool:   m_js["items"][key] = s.b; break;
			case SConfValueType::Int:    m_js["items"][key] = s.i; break;
			case SConfValueType::Float:  m_js["items"][key] = s.f; break;
			case SConfValueType::String: m_js["items"][key] = s.str; break;
			case SConfValueType::Array: {
				// 数组存的是 JSON 文本 —— 解析失败就整次放弃(别把坏数据写进文件)
				Json arr = Json::parse(s.str, nullptr, false);
				if (arr.is_discarded() || !arr.is_array()) {
					if (errMsg) *errMsg = "配置项 '" + key + "' 的数组格式不合法: " + s.str;
					return false;
				}
				m_js["items"][key] = arr;
				break;
			}
			case SConfValueType::Color: {
				// ★ 写回对象形式 —— 和读的时候是同一个形状
				Json c = Json::object();
				c["r"] = s.color[0];
				c["g"] = s.color[1];
				c["b"] = s.color[2];
				c["a"] = s.color[3];
				m_js["items"][key] = c;
				break;
			}
			default: break;
			}
		}
		return true;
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
		if (!v) return fallback;
		// ★ Color 的对象形式({r,g,b,a})也当 4 个 float 返回:
		//   引擎侧一直按数组用这个 key(Application.cpp 的窗口清屏色),
		//   配置改成对象形式后要是这里直接退回 fallback,
		//   窗口清屏色会【静默变回默认白色】还不报错 —— 最难查的那种。
		if (v->is_object() && v->contains("r") && v->contains("g") && v->contains("b")) {
			auto num = [&](const char* k, float def) -> float {
				auto it = v->find(k);
				if (it == v->end() || !it->is_number()) return def;
				return it->get<float>();
			};
			return { num("r", 0.0f), num("g", 0.0f), num("b", 0.0f), num("a", 1.0f) };
		}
		if (!v->is_array()) return fallback;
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
