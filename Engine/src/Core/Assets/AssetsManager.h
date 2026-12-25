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
		Audio,
		Unknown
	};
	SIXAPI const char* SAssetsTypeName(SAssetsType type);
	SIXAPI SAssetsType SAssetsTypeFromName(const std::string& name);
	enum class SAssetsLoadState {
		Unloaded,
		Loading,
		Loaded,
		Error,
		Unloading
	};
	class SIXAPI SAssetsManager;
	class SIXAPI SEntity;

	class SIXAPI SAsset {
	public:
		virtual ~SAsset() = default;

		SAssetsType Type = SAssetsType::Unknown;
		SAssetsLoadState LoadState = SAssetsLoadState::Unloaded;

		virtual void OnLoadComplete() {} 
		virtual SAsset* Load(SPath& path) = 0;
		virtual SEntity* Instantiate(SEntity* parent, const std::string& name) { return nullptr; }
		void SetSelf(const std::shared_ptr<SAsset>& self) { m_self = self; }
		std::shared_ptr<SAsset> Self() const { return m_self.lock(); }
		// ★ 资产自己知道自己的路径(Manager 注册时回填)
		//   -> Inspector 能显示"这个 mesh 来自 //teapot.sixasset.json"
		void SetPath(const std::string& p) { m_path = p; }
		const std::string& GetPath() const { return m_path; }
		const std::string& GetName() const { return m_name; }
		void SetSourcePath(const std::string& p) { m_source_path = p; }
		const std::string& GetSourcePath() const { return m_source_path; }
	protected:
		std::string m_path;
		std::string m_source_path;
		std::string m_name;
		std::weak_ptr<SAsset> m_self;
	};

	struct SIXAPI SAssetsHandle {
		uint64_t uuid = 0;
		bool operator==(const SAssetsHandle& other) const {
			return uuid == other.uuid;
		}

		bool IsValid() const { return uuid != 0; }
		template<typename T>
		T* Get() {
			if (!IsValid()) return nullptr;

			SAsset* asset = SAssetsManager::GetInstance().GetAsset(uuid);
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
		using SAssetLoaderFn = std::function<std::shared_ptr<SAsset>(const SPath&)>;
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

		void RegisterLoader(SAssetsType type, SAssetLoaderFn loader);

		void RegisterCreator(SAssetsType type, SAssetCreatorFn creator);

		SAssetsHandle LoadAsset(const SPath& path);

		template<typename T>
		std::shared_ptr<T> GetAssetAs(uint64_t uuid) {
			auto it = m_UuidToAsset.find(uuid);
			if (it == m_UuidToAsset.end()) return nullptr;
			return std::dynamic_pointer_cast<T>(it->second);
		}

		SAssetsHandle RegisterAsset(const std::string& path, std::shared_ptr<SAsset> asset,
			const std::string& sourcePath = std::string()) {
			if (m_PathToUuid.find(path) != m_PathToUuid.end()) {
				return { m_PathToUuid[path] };
			}
			SAssetsHandle handle;
			handle.uuid = GenerateUUID();
			asset->SetSelf(asset);
			asset->SetPath(path);
			asset->SetSourcePath(sourcePath);
			m_UuidToAsset[handle.uuid] = asset;
			m_PathToUuid[path] = handle.uuid;
			return handle;
		}
		SAssetsHandle LoadAsset(const SPath& path,
			const std::function<std::shared_ptr<SAsset>(const SPath&)>& loader) {
			const std::string key = path.ToString();
			auto it = m_PathToUuid.find(key);
			if (it != m_PathToUuid.end()) {
				return { it->second };
			}
			std::shared_ptr<SAsset> asset = loader(path);
			if (!asset) return {};
			asset->LoadState = SAssetsLoadState::Loaded;
			return RegisterAsset(key, asset, path.path_str);
		}
		void Clear() {
			m_UuidToAsset.clear();
			m_PathToUuid.clear();
		}

		size_t GetAssetCount() const { return m_UuidToAsset.size(); }
		static std::string ResolvePath(const std::string& virtualPath) {
			if (virtualPath.empty()) return "";
			return SPath(virtualPath).ToString();
		}
	private:
		uint64_t GenerateUUID() {
			static uint64_t nextId = 1;
			return nextId++;
		}

		std::unordered_map<uint64_t, std::shared_ptr<SAsset>> m_UuidToAsset;
		std::unordered_map<std::string, uint64_t> m_PathToUuid;
		std::unordered_map<SAssetsType, SAssetLoaderFn> m_Loaders;
		std::unordered_map<SAssetsType, SAssetCreatorFn> m_Creators;
	};
}