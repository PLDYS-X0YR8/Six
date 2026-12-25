#include "spch.h"
#include "../Log.h"
#include "ProjectSetting.h"
#include "ProjectConf.h"
#include "Core/Render/Shader.h"
#include "Core/Render/Mesh.h"
#include "Core/Render/graphicObj/Material.h"
#include "Core/Assets/Model.h"
#include "Core/Scene/SceneTree.h"
#include "Core/Audio/Audio.h"
#include <algorithm>
#include <iostream>

namespace Six {
	// ★ json 相关的成员全部关在这里: 头文件看不到 Json / SProjConfig 的定义
	struct SProjSetting::Impl {
		std::string name;
		std::string entryPoint;
		SPath assetsPath;
		std::vector<std::shared_ptr<SProjConfig>> configs;
		std::vector<std::shared_ptr<SSceneTree>> scenes;

		// ★ 可编辑物化缓存(P 版本用): key -> 值
		//   第一次被 P 版本访问时从 json 取值填进来, 之后指针稳定。
		std::map<std::string, std::string> strSlots;
		std::map<std::string, int>         intSlots;
		std::map<std::string, bool>        boolSlots;
		std::map<std::string, float>        floatSlots;

		// ★ key -> 它来自哪个 conf 文件(绝对路径)
		//   Save() 靠它把改动写回正确的文件
		std::map<std::string, std::string> keyOrigin;

		// ★ proj 文件自身的路径(Save 时写回)
		std::string projFile;
	};

	namespace {
		// 在所有 conf 文件里按 key 查找, 第一个命中即返回
		// origin(可选): 命中的那个文件的绝对路径
		template <typename T>
		bool LookupInConfigs(const std::vector<std::shared_ptr<SProjConfig>>& configs,
			const std::string& key, T& out, std::string* origin = nullptr) {
			for (const auto& conf : configs) {
				if (!conf) continue;
				const Json& js = conf->GetJson();
				if (!js.is_object()) continue;
				// ★ 新格式: 配置项在 "items" 子对象里
				//   (顶层是元信息: engine_version / config-name)
				auto items = js.find("items");
				if (items == js.end() || !items->is_object()) continue;
				auto it = items->find(key);
				if (it == items->end()) continue;
				try {
					out = it->get<T>();
				}
				catch (const Json::exception&) {
					continue;   // 类型对不上 -> 当没这个 key
				}
				if (origin) *origin = conf->GetPath().ToString();
				return true;
			}
			return false;
		}

		// ★ 资产/配置文件的后缀判定 —— 两个名字都认:
		//   ".sixasset.json"  现在在用的
		//   ".sixassets.json" 之前的旧名(留着兼容, 已有的老文件不用改名)
		// ★ 这里只做粗筛: 到底是配置还是资产, 由文件里的 "asset-type" 字段决定
		//   (SAssetsManager 按文件头派发), 不靠扩展名区分职责。
		inline bool IsSixAssetFile(const std::filesystem::path& p) {
			const std::string n = Six::SPathToUtf8(p.filename());
			return n.ends_with(".sixasset.json") || n.ends_with(".sixassets.json");
		}

		inline bool IsSixSceneFile(const SPath& p) {
			if (!IsSixAssetFile(p.ToPath())) return false;
			auto js = SLoadJS(p);
			if (!js.is_object()) return false;
			auto it = js.find("asset-type");
			if (it == js.end() || !it->is_string()) return false;
			return it->get<std::string>() == "SceneTree";
		}
	}

	SProjSetting::SProjSetting() : m_impl(std::make_unique<Impl>()) {
		m_impl->assetsPath = SPath("./assets");
	}
	SProjSetting::~SProjSetting() = default;

	bool SProjSetting::Load(const SPath& path) {
		// 值语义:不用 &SLoadJS(...)(那是对临时对象取地址)
		Json js;
		if (!SLoadJS(path, js)) {
			return false;
		}

		m_impl->projFile = path.ToString();
		m_impl->name = js.value("Project Name", std::string());
		m_impl->entryPoint = js.value("Entry Point", std::string());
		m_impl->assetsPath = SPath(js.value("Assets Path", std::string("./assets")));
		m_impl->scenes.clear();
		m_impl->configs.clear();
		const std::string confDir = js.value("Config Path", std::string("./conf"));
		{
			const auto dir = SPath(confDir).ToPath();
			std::error_code ec;
			std::vector<std::filesystem::path> confFiles;
			for (auto it = std::filesystem::directory_iterator(dir, ec);
				!ec && it != std::filesystem::directory_iterator();
				it.increment(ec)) {
				if (IsSixAssetFile(it->path()))
					confFiles.push_back(it->path());
			}
			std::sort(confFiles.begin(), confFiles.end());
			if (confFiles.empty()) {
				SIX_WARNING(std::string("配置目录里没有 *.sixassets.json: ") + Six::SPathToUtf8(dir), "ProjectSetting");
			}
			auto& mgr = Six::SAssetsManager::GetInstance();
			mgr.RegisterCreator(Six::SAssetsType::Config, &SProjConfig::Create);
			for (const auto& f : confFiles) {
				// ★ 非 const: Load(SPath&) 收的是可写引用
				Six::SPath confPath(f);
				const auto handle = mgr.LoadAsset(confPath);
				auto conf = mgr.GetAssetAs<SProjConfig>(handle.uuid);
				if (!conf) {
					SIX_ERROR(std::string("配置资产加载失败: ") + Six::SPathToUtf8(f), "ProjectSetting");
					continue;
				}
				// Manager 里可能已经有这个路径的缓存(重新 Load 时), 再读一次盘保证内容是最新的
				if (!conf->Load(confPath)) {
					SIX_ERROR(std::string("配置资产读取失败: ") + Six::SPathToUtf8(f), "ProjectSetting");
					continue;
				}
				conf->LoadState = Six::SAssetsLoadState::Loaded;
				m_impl->configs.push_back(conf);
			}
			SIX_INFO(SFORMAT("配置集加载完成: {} 个", m_impl->configs.size()), "ProjectSetting");
		}
		const std::string scnDir = js.value("Scene Path", std::string("./scenes"));
		{
			const auto dir = SPath(scnDir).ToPath();
			std::error_code ec;
			std::vector<std::filesystem::path> scnFiles;
			for (auto it = std::filesystem::directory_iterator(dir, ec);
				!ec && it != std::filesystem::directory_iterator();
				it.increment(ec)) {
				if (IsSixSceneFile(it->path()))
					scnFiles.push_back(it->path());
			}
			std::sort(scnFiles.begin(), scnFiles.end());
			if (scnFiles.empty()) {
				SIX_WARNING(std::string("场景目录里没有 *.sixassets.json: ") + Six::SPathToUtf8(dir), "ProjectSetting");
			}
			auto& mgr = Six::SAssetsManager::GetInstance();
			mgr.RegisterCreator(Six::SAssetsType::SceneTree, &SSceneTree::Create);
			for (const auto& f : scnFiles) {
				// ★ 非 const: Load(SPath&) 收的是可写引用
				Six::SPath scnPath(f);
				const auto handle = mgr.LoadAsset(scnPath);
				auto scn = mgr.GetAssetAs<SSceneTree>(handle.uuid);
				if (!scn) {
					SIX_ERROR(std::string("场景资产加载失败: ") + Six::SPathToUtf8(f), "ProjectSetting");
					continue;
				}
				// Manager 里可能已经有这个路径的缓存(重新 Load 时), 再读一次盘保证内容是最新的
				if (!scn->Load(scnPath)) {
					SIX_ERROR(std::string("场景资产读取失败: ") + Six::SPathToUtf8(f), "ProjectSetting");
					continue;
				}
				scn->LoadState = Six::SAssetsLoadState::Loaded;
				m_impl->scenes.push_back(scn);
			}
			SIX_INFO(SFORMAT("场景资产加载完成: {} 个", m_impl->scenes.size()), "ProjectSetting");
		}

		// 重新加载 -> 之前的物化缓存作废
		m_impl->strSlots.clear();
		m_impl->intSlots.clear();
		m_impl->boolSlots.clear();
		m_impl->keyOrigin.clear();
		return true;
	}

	// ★ 加载项目资源目录下的资产文件(*.sixasset.json)
	//   和 conf 不同: 资产会被真的建出来(网格上传 GPU / 着色器编译 / 贴图解码),
	//   所以【必须在 GL context 活着的时候调】。
	bool SProjSetting::LoadAssets() const {
		auto& mgr = Six::SAssetsManager::GetInstance();

		// ★ 注册各类型的"建空壳工厂" —— Manager 拿到空壳后调资产自己的 Load(path)
		mgr.RegisterCreator(Six::SAssetsType::Shader, []() -> std::shared_ptr<Six::SAsset> {
			return std::shared_ptr<Six::SAsset>(Six::SShader::Create());
		});
		mgr.RegisterCreator(Six::SAssetsType::Material, []() -> std::shared_ptr<Six::SAsset> {
			return Six::SMaterial::Create();
		});
		mgr.RegisterCreator(Six::SAssetsType::Mesh, []() -> std::shared_ptr<Six::SAsset> {
			return std::shared_ptr<Six::SAsset>(Six::SMesh::Create());
		});
		// ★ Model = 一棵树(node 层级 + N 块几何), 实例化后变成 entity 父子层级
		mgr.RegisterCreator(Six::SAssetsType::Model, []() -> std::shared_ptr<Six::SAsset> {
			return Six::SModel::Create();
		});
		mgr.RegisterCreator(Six::SAssetsType::SceneTree, []() -> std::shared_ptr<Six::SAsset> {
			return Six::SSceneTree::Create();
			});
		mgr.RegisterCreator(Six::SAssetsType::Audio, []() -> std::shared_ptr<Six::SAsset> {
			return Six::SAudioRes::Create();
			});

		const auto dir = m_impl->assetsPath.ToPath();
		std::error_code ec;
		std::vector<std::filesystem::path> assetFiles;
		for (auto it = std::filesystem::directory_iterator(dir, ec);
			 !ec && it != std::filesystem::directory_iterator();
			 it.increment(ec)) {
			if (IsSixAssetFile(it->path()))
				assetFiles.push_back(it->path());
		}
		// ★ 排序: directory_iterator 的遍历顺序不保证
		std::sort(assetFiles.begin(), assetFiles.end());

		size_t ok = 0;
		for (const auto& f : assetFiles) {
			Six::SPath p(f);
			const auto handle = mgr.LoadAsset(p);
			if (!handle.IsValid()) {
				SIX_ERROR(std::string("资产加载失败: ") + f.string(), "ProjectSetting");
				continue;
			}
			++ok;
		}
		SIX_INFO(SFORMAT("资产加载完成: {}/{} (目录 {})", ok, assetFiles.size(), Six::SPathToUtf8(dir)), "ProjectSetting");
		return ok > 0;
	}

	// ---------------- 只读 ----------------
	const std::string& SProjSetting::GetName() const {
		return m_impl->name;
	}
	const std::string& SProjSetting::GetEntryPoint() const {
		return m_impl->entryPoint;
	}
	SPath SProjSetting::GetAssetsPath() const {
		return m_impl->assetsPath;
	}

	std::string SProjSetting::GetConfigStr(const std::string& key, const std::string& fallback) const {
		// ★ 已被 P 版本物化过 -> 返回内存里的值(可能已被改过)
		auto it = m_impl->strSlots.find(key);
		if (it != m_impl->strSlots.end()) return it->second;
		std::string v;
		if (LookupInConfigs(m_impl->configs, key, v)) return v;
		return fallback;
	}
	int SProjSetting::GetConfigInt(const std::string& key, int fallback) const {
		auto it = m_impl->intSlots.find(key);
		if (it != m_impl->intSlots.end()) return it->second;
		int v = 0;
		if (LookupInConfigs(m_impl->configs, key, v)) return v;
		return fallback;
	}
	bool SProjSetting::GetConfigBool(const std::string& key, bool fallback) const {
		auto it = m_impl->boolSlots.find(key);
		if (it != m_impl->boolSlots.end()) return it->second;
		bool v = false;
		if (LookupInConfigs(m_impl->configs, key, v)) return v;
		return fallback;
	}

	float SProjSetting::GetConfigFloat(const std::string& key, float fallback) const
	{
		auto it = m_impl->floatSlots.find(key);
		if (it != m_impl->floatSlots.end()) return it->second;
		bool v = false;
		if (LookupInConfigs(m_impl->configs, key, v)) return v;
		return fallback;
	}

	// ---------------- 可写(P 版本) ----------------
	std::string* SProjSetting::GetNameP() const {
		return &m_impl->name;
	}
	std::string* SProjSetting::GetEntryPointP() const {
		return &m_impl->entryPoint;
	}
	SPath* SProjSetting::GetAssetsPathP() const {
		return &m_impl->assetsPath;
	}

	std::string* SProjSetting::GetConfigStrP(const std::string& key, const std::string& fallback) const {
		auto it = m_impl->strSlots.find(key);
		if (it != m_impl->strSlots.end()) return &it->second;

		std::string v = fallback;
		std::string origin;
		if (LookupInConfigs(m_impl->configs, key, v, &origin)) {
			m_impl->keyOrigin[key] = origin;
		}
		auto res = m_impl->strSlots.emplace(key, std::move(v));
		return &res.first->second;
	}
	int* SProjSetting::GetConfigIntP(const std::string& key, int fallback) const {
		auto it = m_impl->intSlots.find(key);
		if (it != m_impl->intSlots.end()) return &it->second;

		int v = fallback;
		std::string origin;
		if (LookupInConfigs(m_impl->configs, key, v, &origin)) {
			m_impl->keyOrigin[key] = origin;
		}
		auto res = m_impl->intSlots.emplace(key, v);
		return &res.first->second;
	}
	bool* SProjSetting::GetConfigBoolP(const std::string& key, bool fallback) const {
		auto it = m_impl->boolSlots.find(key);
		if (it != m_impl->boolSlots.end()) return &it->second;

		bool v = fallback;
		std::string origin;
		if (LookupInConfigs(m_impl->configs, key, v, &origin)) {
			m_impl->keyOrigin[key] = origin;
		}
		auto res = m_impl->boolSlots.emplace(key, v);
		return &res.first->second;
	}

	// ---------------- 写回磁盘 ----------------
	bool SProjSetting::Save() const {
		bool ok = true;

		// ---- 1. proj 文件自身: 结构字段 ----
		if (!m_impl->projFile.empty()) {
			Json js;
			if (!SLoadJS(SPath(m_impl->projFile), js) || !js.is_object()) {
				SIX_ERROR(std::string("Failed to save") + m_impl->projFile, "ProjectSetting");
				ok = false;
			} else {
				js["Project Name"] = m_impl->name;
				js["Entry Point"] = m_impl->entryPoint;
				js["Assets Path"] = m_impl->assetsPath.path_str;
				if (!SDumpJS(SPath(m_impl->projFile), js)) {
					SIX_ERROR(std::string("Failed to save:") + m_impl->projFile, "ProjectSetting");
					ok = false;
				}
			}
		}

		// ---- 2. conf 文件: 按 key 的来源文件分组 ----
		std::map<std::string, std::map<std::string, Json>> changes;
		auto collect = [&](const std::string& key, const Json& v) {
			auto it = m_impl->keyOrigin.find(key);
			if (it != m_impl->keyOrigin.end()) {
				changes[it->second][key] = v;
				return;
			}
			// 新增的 key(原来不存在) -> 归到第一个 conf 文件
			if (!m_impl->configs.empty() && m_impl->configs.front()) {
				changes[m_impl->configs.front()->GetPath().ToString()][key] = v;
			}
		};
		for (const auto& kv : m_impl->strSlots) collect(kv.first, Json(kv.second));
		for (const auto& kv : m_impl->intSlots)  collect(kv.first, Json(kv.second));
		for (const auto& kv : m_impl->boolSlots) collect(kv.first, Json(kv.second));

		for (const auto& fc : changes) {
			const std::string& file = fc.first;
			Json js;
			if (!SLoadJS(SPath(file), js) || !js.is_object()) {
				SIX_ERROR(std::string("Failed to save: ") + file, "ProjectSetting");
				ok = false;
				continue;
			}
			// ★ 新格式: 值写进 items 子对象
			//   只覆盖被访问过的 key, 文件里其他键原样保留
			if (!js.contains("items") || !js["items"].is_object()) js["items"] = Json::object();
			for (const auto& kv : fc.second) js["items"][kv.first] = kv.second;
			if (!SDumpJS(SPath(file), js)) {
				SIX_ERROR(std::string("Failed to save: ") + file, "ProjectSetting");
				ok = false;
			}
		}

		// ---- 3. ★ 每个配置集自己的物化改动 -> 写回它自己的文件 ----
		//   上面的分组写回是【平铺】语义(key -> 来源文件);
		//   这里走的是【按配置集】语义: 在 UI 里改的是哪个配置集的哪一项,
		//   就写回哪个配置集自己的文件, 不会串到别的配置集。
		for (const auto& conf : m_impl->configs) {
			if (!conf) continue;
			if (!conf->HasPendingChanges()) continue;
			std::string err;
			if (!conf->ApplySlots(&err)) {
				SIX_ERROR(std::string("Failed to analyze: ") + err, "ProjectSetting");
				ok = false;
				continue;
			}
			if (!SDumpJS(conf->GetPath(), conf->GetJson())) {
				SIX_ERROR(std::string("Failed to save: ") + conf->GetPath().ToString(), "ProjectSetting");
				ok = false;
			}
			else {
			}
		}
		return ok;
	}

	// ---------------- 配置集 ----------------
	std::vector<std::string> SProjSetting::GetConfigSetNames() const {
		std::vector<std::string> names;
		for (const auto& conf : m_impl->configs) {
			if (conf) names.push_back(conf->GetAssetName());
		}
		return names;
	}

	// ---------------- ★ 指定配置集 ----------------
	const SProjConfig* SProjSetting::GetConfigByName(const std::string& name) const {
		for (const auto& conf : m_impl->configs) {
			if (conf && conf->GetAssetName() == name) return conf.get();
		}
		return nullptr;
	}
	SProjConfig* SProjSetting::GetConfigByName(const std::string& name) {
		for (const auto& conf : m_impl->configs) {
			if (conf && conf->GetAssetName() == name) return conf.get();
		}
		return nullptr;
	}
	std::string SProjSetting::GetConfigStrIn(const std::string& configName, const std::string& key, const std::string& fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetStr(key, fallback) : fallback;
	}
	int SProjSetting::GetConfigIntIn(const std::string& configName, const std::string& key, int fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetInt(key, fallback) : fallback;
	}
	bool SProjSetting::GetConfigBoolIn(const std::string& configName, const std::string& key, bool fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetBool(key, fallback) : fallback;
	}
	float SProjSetting::GetConfigFloatIn(const std::string& configName, const std::string& key, float fallback) const
	{
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetFloat(key, fallback) : fallback;
	}
	std::vector<float> SProjSetting::GetConfigFloatArrayIn(const std::string& configName, const std::string& key, const std::vector<float>& fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetFloatArray(key, fallback) : fallback;
	}
	std::vector<std::string> SProjSetting::GetConfigStrArrayIn(const std::string& configName, const std::string& key, const std::vector<std::string>& fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetStrArray(key, fallback) : fallback;
	}
	std::vector<bool> SProjSetting::GetConfigBoolArrayIn(const std::string& configName, const std::string& key, const std::vector<bool>& fallback) const {
		const SProjConfig* conf = GetConfigByName(configName);
		return conf ? conf->GetBoolArray(key, fallback) : fallback;
	}
	std::vector<std::string> SProjSetting::GetAllConfigKeys() const {
		std::vector<std::string> all;
		for (const auto& conf : m_impl->configs) {
			if (!conf) continue;
			for (const auto& k : conf->GetKeys()) all.push_back(k);
		}
		std::sort(all.begin(), all.end());
		all.erase(std::unique(all.begin(), all.end()), all.end());
		return all;
	}
	std::vector<std::string> SProjSetting::GetAllConfigNames() const
	{
		std::vector<std::string> all;
		for (const auto& conf : m_impl->configs) {
			if (!conf) continue;
			all.push_back(conf->GetAssetName());
		}
		std::sort(all.begin(), all.end());
		all.erase(std::unique(all.begin(), all.end()), all.end());
		return all;
	}
	std::string SProjSetting::GetMeta(const std::string& key, const std::string& fallback) const {
		// 顶层元信息(engine_version / config-name 等), 不在 items 里
		for (const auto& conf : m_impl->configs) {
			if (!conf) continue;
			const Json& js = conf->GetJson();
			if (!js.is_object()) continue;
			auto it = js.find(key);
			if (it == js.end()) continue;
			try {
				return it->get<std::string>();
			}
			catch (const Json::exception&) {
				continue;
			}
		}
		return fallback;
	}

	// ---------------- 原始 json 出口 ----------------
	size_t SProjSetting::GetConfigCount() const {
		return m_impl->configs.size();
	}
	const SProjConfig* SProjSetting::GetConfigJson(size_t index) const {
		if (index >= m_impl->configs.size()) return nullptr;
		return m_impl->configs[index].get();
	}
	std::vector<std::shared_ptr<SSceneTree>>& SProjSetting::GetScenes()
	{
		return m_impl->scenes;
	}
	const std::vector<std::shared_ptr<SSceneTree>>& SProjSetting::GetScenes() const
	{
		return m_impl->scenes;
	}
}
