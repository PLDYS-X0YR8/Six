#include "spch.h"
#include "SceneTree.h"
#include "../Log.h"
#include "Entity.h"
#include "Instantiate.h"
#include "TypeRegistry.h"

namespace Six {
	static SEntity* BuildNode(SEntity* parent, const Json& node, const std::string& fallbackName) {
		auto& reg = STypeRegistry::GetInstance();
        const std::string name = node.value("name", fallbackName);
        SEntity* e = nullptr;
        // ① 有 "asset" -> 先把资产实例化出来        //    (Model 是 merge=false, Instantiate 返回根 entity, 真正的几何在它的子节点上)
        if (node.contains("asset")) {
            const std::string ref = node["asset"].get<std::string>();
            auto handle = SAssetsManager::GetInstance().LoadAsset(SPath(ref));
            if (!handle.IsValid()) {
                SIXLOG(SLogLevel::Error, "Scene: asset not found: " + ref, "Scene Loader");
                return nullptr;
            }
            e = Six::Instantiate(parent, handle, name);
            if (!e) return nullptr;
        }
        else {
            e = parent->CreateChild(name);
            if (!e) return nullptr;
        }
        // ② components
        if (node.contains("components")) {
            for (const auto& cj : node["components"]) {
                const std::string tname = cj.value("type", "");
                const auto* desc = reg.FindComponentType(tname);
                if (!desc) {
                    // ★ 未知类型: 记日志跳过, 不要整个场景挂掉
                    SIXLOG(SLogLevel::Error, "Scene: unknown component type: " + tname, "Scene Loader");
                    continue;
                }
                SComponent* c = desc->factory(e);
                if (!c) continue;                       // Scene 类型不能加组件(Entity.h:28)
                if (cj.contains("attr")) desc->apply(c, cj["attr"]);
            }
        }
        // ③ programs
        if (node.contains("programs")) {
            for (const auto& pj : node["programs"]) {
                const std::string tname = pj.value("type", "");
                const auto* desc = reg.FindProgramType(tname);
                if (!desc) {
                    SIXLOG(SLogLevel::Error, "Scene: unknown program type: " + tname, "Scene Loader");
                    continue;
                }
                SProgram* p = desc->factory(e);
                if (p && pj.contains("attr")) desc->apply(p, pj["attr"]);
            }
        }
        // ④ children
        //   ★ 必须判存在: node 是 const Json&, node["children"] 走的是
        //     nlohmann 的 const operator[] —— 键不存在时 JSON_ASSERT(it != end())
        //     -> Debug 下 assert 失败直接 abort。
        //     场景里的 Table / Teapot / Camera / Sun 都没有 "children" 键。
        if (node.contains("children")) {
            for (const auto& child : node["children"]) {
                BuildNode(e, child, "Entity");
            }
        }
        return e;
	}

    std::shared_ptr<SSceneTree> SSceneTree::Create() {
        auto m = std::make_shared<SSceneTree>();
        m->LoadState = SAssetsLoadState::Unloaded;
        return m;
    }

	SAsset* SSceneTree::Load(SPath& path) {
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			SIXLOG(SLogLevel::Error, "Failed to load scene file: " + path.string(), "Scene Loader");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		if (!js.contains("items") || !js["items"].contains("root")) {
			SIXLOG(SLogLevel::Error, "Scene file has no items.root: " + path.string(), "Scene Loader");
			return nullptr;
		}
		m_name = js.value("asset-name", std::string());
		// ★ 兜底: 空名字不能进 UI —— ImGui::Selectable("") 会撞
		//   ItemAdd() 里的 IM_ASSERT(id != window->ID)
		//   (ImHashStr("",0,seed) 对空串直接返回 seed == 窗口自己的 ID)
		if (m_name.empty()) {
			m_name = SPathToUtf8(path.ToPath().filename());
			const size_t cut = m_name.find(".sixasset");
			if (cut != std::string::npos) m_name.resize(cut);
			if (m_name.empty()) m_name = "SceneTree";
			SIXLOG(SLogLevel::Warning, "Scene asset has no \"asset-name\", fallback to: " + m_name, "Scene Loader");
		}
		m_root = js["items"]["root"];
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}

	SEntity* SSceneTree::BuildScene(const std::string& name) {
		auto& reg = STypeRegistry::GetInstance();
        // ★ 场景实体名 = 资产名(asset-name), 不能用 items.root.name:
        //   两个场景文件如果 root.name 写成一样(比如都叫 "Scene"),
        //   SApplication::SetActiveScene 按名字找场景就分不清 -> 同名早退
        //   -> 不派发 SSceneLoadedEvent -> Hierarchy 收不到场景, 切场景也切不动。
        //   m_name 在 Load() 里从 json 的 "asset-name" 取, 空了才退回传进来的 name。
        const std::string sceneName = !m_name.empty() ? m_name : name;
        // ★ 顶层场景: SEntity::Create + Scene 类型
        //   (照 Sandbox/Game.cpp:26-29 和 Editor/src/SEditorApp.cpp:21-22 的标准建法)
        SEntity* scene = SEntity::Create(sceneName, SEntityType::Scene);
        if (!scene) return nullptr;
        // systems (只有 Scene 类型能建, Entity.h:76)
        if (m_root.contains("systems")) {
            for (const auto& sj : m_root["systems"]) {
                const std::string tname = sj.value("type", "");
                const auto* desc = reg.FindSystemType(tname);
                if (!desc) {
                    SIXLOG(SLogLevel::Error, "Scene: unknown system type: " + tname, "Scene Loader");
                    continue;
                }
                SSystem* s = desc->factory(scene);
                if (s && sj.contains("attr")) desc->apply(s, sj["attr"]);
            }
        }
        // children
        if (m_root.contains("children")) {
            for (const auto& child : m_root["children"]) {
                BuildNode(scene, child, "Entity");
            }
        }
        return scene;
	}

    SEntity* SSceneTree::Instantiate(SEntity* parent, const std::string& name) {
        if (!parent) return BuildScene(name);
        return BuildNode(parent, m_root, name);
    }
}