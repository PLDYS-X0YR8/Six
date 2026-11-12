#pragma once
#include "FileSystem.h"
#include "spch.h"

namespace Six {
	enum class SAssetsType {
		Texture,
		Mesh,
		Material,
		Model,
		Shader,
		SceneTree,
		Config,
		Json,
		Unknown
	};
	// ★ 类型名 <-> 枚举 互转: 资产文件里用 "asset-type": "Config" 这样的字符串声明类型
	SIXAPI const char* SAssetsTypeName(SAssetsType type);
	SIXAPI SAssetsType SAssetsTypeFromName(const std::string& name);
	enum class SAssetsLoadState {
		Unloaded,
		Loading,
		Loaded,
		Error,
		Unloading
	};
	// ★ 前向声明:SAssetsHandle::Get() 里要用 SAssetsManager
	class SIXAPI SAssetsManager;
	// ★ 前向声明:SAsset::Instantiate 要用它(只前置声明, 不 include Scene/Entity.h -> 无循环)
	class SIXAPI SEntity;

	// ★ 必须定义在 SAssetsHandle 之前 —— 它的 Get() 里要用 SAsset*
	class SIXAPI SAsset {
	public:
		virtual ~SAsset() = default;

		// 每个资产自带类型和状态
		SAssetsType Type = SAssetsType::Unknown;
		SAssetsLoadState LoadState = SAssetsLoadState::Unloaded;

		virtual void OnLoadComplete() {} // 异步加载完成时的回调

		// ★ 资产自己从文件里读数据: 成功返回 this, 失败返回 nullptr。
		//   path 传的是【可写】引用 —— 实现可以就地把它规范化成绝对路径。
		//   Manager 的做法是"建空壳 -> 调这个虚函数", 所以它必须是虚的。
		virtual SAsset* Load(SPath& path) = 0;

		// ★ 这个资产能不能实例化成场景实体?
		//   默认不支持(返回 nullptr); SModel / 以后的 SPrefab 覆盖它。
		//   派发点在 Core/Scene/Instantiate.cpp 的通用入口 Instantiate()。
		//   ⚠ 这会改 SAsset 的 vtable 布局 -> 外部项目如果继承了 SAsset 需要重编译。
		virtual SEntity* Instantiate(SEntity* parent, const std::string& name) { return nullptr; }
	};

	struct SIXAPI SAssetsHandle {
		uint64_t uuid = 0;
		bool operator==(const SAssetsHandle& other) const {
			return uuid == other.uuid;
		}

		// 2. 判断句柄是否有效
		bool IsValid() const { return uuid != 0; }
		template<typename T>
		T* Get() {
			if (!IsValid()) return nullptr;

			// 调用 Manager 获取基类指针
			SAsset* asset = SAssetsManager::GetInstance().GetAsset(uuid);

			// 安全向下转型（如果你关了 RTTI，可以改成 static_cast<T*>）
			return dynamic_cast<T*>(asset);
		}
	};
}

namespace std {
	template<>
	struct hash<Six::SAssetsHandle> {
		size_t operator()(const Six::SAssetsHandle& handle) const {
			return hash<uint64_t>()(handle.uuid);
		}
	};
}

namespace Six{
	class SIXAPI SAssetsManager {
	public:
		// 某种类型的资产怎么从文件里读出来
		using SAssetLoaderFn = std::function<std::shared_ptr<SAsset>(const SPath&)>;
		// ★ 建空壳工厂: 只造一个空对象出来, 不碰文件。
		//   Manager 拿到空壳后调 asset->Load(path), 由资产自己把数据填进去。
		//   例: RegisterCreator(SAssetsType::Config, &SProjConfig::Create);
		using SAssetCreatorFn = std::function<std::shared_ptr<SAsset>()>;

		static SAssetsManager& GetInstance() {
			static SAssetsManager m;
			return m;
		}
		SAsset* GetAsset(uint64_t uuid) {
			auto it = m_UuidToAsset.find(uuid);
			if (it != m_UuidToAsset.end()) {
				return it->second.get();
			}
			return nullptr;
		}

		// ★ 注册某个类型的 loader —— 资产文件用 "asset-type" 声明自己是什么,
		//   Manager 就按类型找到对应的 loader 来读。
		//   例: RegisterLoader(SAssetsType::Config, &SProjConfig::Create);
		void RegisterLoader(SAssetsType type, SAssetLoaderFn loader);

		// ★ 注册"建空壳工厂"。注册过的类型, Manager 会走
		//   "造空壳 -> asset->Load(path)" 这条路, 而不是一次性 loader。
		void RegisterCreator(SAssetsType type, SAssetCreatorFn creator);

		// ★ 按资产文件里的 "asset-type" 字段派发加载(去重 + 注册 + 生命周期由 Manager 管)
		//   这是资产文件的标准入口; 下面那个带 loader 参数的重载是"我知道类型"时用的快捷方式。
		SAssetsHandle LoadAsset(const SPath& path);

		// 取资产的 shared_ptr(调用方也要持有所有权时用, 比如配置项要写回磁盘)
		template<typename T>
		std::shared_ptr<T> GetAssetAs(uint64_t uuid) {
			auto it = m_UuidToAsset.find(uuid);
			if (it == m_UuidToAsset.end()) return nullptr;
			return std::dynamic_pointer_cast<T>(it->second);
		}

		// 统一的注册接口（由 LoadXxx 内部调用）
		SAssetsHandle RegisterAsset(const std::string& path, std::shared_ptr<SAsset> asset) {
			// 如果已经加载过，直接返回旧句柄（防重复加载）
			if (m_PathToUuid.find(path) != m_PathToUuid.end()) {
				return { m_PathToUuid[path] };
			}

			SAssetsHandle handle;
			handle.uuid = GenerateUUID();

			m_UuidToAsset[handle.uuid] = asset;
			m_PathToUuid[path] = handle.uuid;

			return handle;
		}

		// ★ 加载一个资产: loader 负责"文件 -> 资产", Manager 只管去重 / 注册 / 生命周期。
		//   loader 可以是 lambda 或静态成员函数指针, 返回 shared_ptr<具体资产> 即可
		//   (shared_ptr<SMesh> 会隐式转成 shared_ptr<SAsset>)。
		//   用法:
		//     auto h = Six::SAssetsManager::GetInstance().LoadAsset(path,
		//         [](const Six::SPath& p) { return Six::SMeshLoader::Load(p); });
		//     SMesh* mesh = h.Get<SMesh>();
		//   ★ 文件解析放在实现层(assimp 只进 MeshLoader.cpp / Mesh.cpp),
		//     GL 类不拖 assimp 头文件; 内存构造的路
		//     (SMesh::Create(layout, verts, idx)) 也照样能走。
		SAssetsHandle LoadAsset(const SPath& path,
			const std::function<std::shared_ptr<SAsset>(const SPath&)>& loader) {
			// 用绝对路径做 key: 同一个文件用不同写法打开必须命中同一条记录
			const std::string key = path.ToString();
			auto it = m_PathToUuid.find(key);
			if (it != m_PathToUuid.end()) {
				return { it->second };              // 已经加载过, 直接返回旧句柄
			}
			std::shared_ptr<SAsset> asset = loader(path);
			if (!asset) return {};                   // 加载失败 -> 无效句柄
			asset->LoadState = SAssetsLoadState::Loaded;
			return RegisterAsset(key, asset);
		}

		// ★ 释放所有已注册资产 —— 必须在 GL context 销毁之前调用。
		//   否则 ~S_GLMesh / ~S_GLShader 里的 glDeleteBuffers / glDeleteProgram
		//   会在没有上下文的情况下调用 GL 函数, 直接崩。
		void Clear() {
			m_UuidToAsset.clear();
			m_PathToUuid.clear();
		}

		// 获取当前加载的资产总数（方便 Debug）
		size_t GetAssetCount() const { return m_UuidToAsset.size(); }
		// 统一交给 SPath 解析(项目根 / 引擎内置 / 绝对路径)。
		// ★ 不要再单独用 current_path() —— 那是进程 CWD,
		//   VS 里启动和命令行启动的结果不一样,资源路径会飘。
		static std::string ResolvePath(const std::string& virtualPath) {
			if (virtualPath.empty()) return "";
			return SPath(virtualPath).ToString();
		}
	private:
		uint64_t GenerateUUID() {
			static uint64_t nextId = 1;
			return nextId++;
		}

		// 核心存储池
		std::unordered_map<uint64_t, std::shared_ptr<SAsset>> m_UuidToAsset;
		std::unordered_map<std::string, uint64_t> m_PathToUuid;
		// 类型 -> loader
		std::unordered_map<SAssetsType, SAssetLoaderFn> m_Loaders;
		// 类型 -> 建空壳工厂
		std::unordered_map<SAssetsType, SAssetCreatorFn> m_Creators;
	};
}