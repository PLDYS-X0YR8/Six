#include "spch.h"
#include "SceneTree.h"
#include "../Log.h"
#include "Entity.h"
#include "Instantiate.h"
#include "TypeRegistry.h"
#include "../Application.h"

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
            // ★ 记住这个实体是从哪个资产来的 —— 回写 json 时 "asset" 字段靠它
            e->SetSourceAsset(ref);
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
        m_obj = scene;
        return scene;
	}

    SEntity* SSceneTree::Instantiate(SEntity* parent, const std::string& name) {
        if (!parent) return m_obj=BuildScene(name);
        return m_obj=BuildNode(parent, m_root, name);
    }
    static Json BuildJsonFromEntity(SEntity* e);   // 递归
    bool SSceneTree::Apply() {
        if (!m_path.empty()) {
            // 写盘: m_path 是虚拟路径 "//scenes/scene1.sixasset.json"
            Json js = Json::object();
            js["asset-name"] = m_name;
            js["asset-type"] = "SceneTree";
            js["items"]["root"] = BuildJsonFromEntity(m_obj ? m_obj : SGetApp()->GetActiveScene());
            return SDumpJS(SPath(m_path), js);   // 绝对路径, 注意 UTF-8
        }
        return false;
    }
    static Json BuildJsonFromEntity(SEntity* e) {
        Json node = Json::object();
        node["name"] = e->GetName();
        node["entityType"] = (e->GetType() == SEntityType::Scene) ? "Scene" : "Entity";
        if (!e->GetSourceAsset().empty()) node["asset"] = e->GetSourceAsset(); 
        auto& reg = STypeRegistry::GetInstance();
        Json comps = Json::array();
        for (SComponent* c : e->GetComponents()) {
            Json jc = Json::object();
            jc["type"] = c->GetName();
            const auto* d = reg.FindComponentType(c->GetName());
            jc["attr"] = (d && d->capturer) ? d->capturer(c) : Json::object();
            comps.push_back(jc);
        }
        if (!comps.empty()) node["components"] = comps;
        Json progs = Json::array();
        for (SProgram* p : e->GetPrograms()) {
            Json jp = Json::object();
            jp["type"] = p->GetName();
            const auto* d = reg.FindProgramType(p->GetName());
            jp["attr"] = (d && d->capturer) ? d->capturer(p) : Json::object();
            progs.push_back(jp);
        }
        if (!progs.empty()) node["programs"] = progs;
        // systems 只在 Scene 实体上
        if (e->GetType() == SEntityType::Scene) {
            Json sys = Json::array();
            for (SSystem* s : e->GetSystems()) { 
                Json jp = Json::object();
                jp["type"] = s->GetName();
                const auto* d = reg.FindSystemType(s->GetName());
                jp["attr"] = (d && d->capturer) ? d->capturer(s) : Json::object();
                sys.push_back(jp);
            }
            if (!sys.empty()) node["systems"] = sys;
        }
        Json kids = Json::array();
        for (SEntity* c : e->GetChildren()) kids.push_back(BuildJsonFromEntity(c));
        if (!kids.empty()) node["children"] = kids;
        return node;
    }
}