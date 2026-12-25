#include "SEditorApp.h"
#include "Testing/Edt_Registry.h"
#include "Layout.h"
#include <imgui_internal.h>
#include <iostream>
#include <format>
#include <random>
#include <Core/Render/MeshLoader.h>
#include "Core/Event/Signal.h"
namespace SixEditor {

    bool SEditorApp::OnInit() {
		bool ok = true;
        Six::Registry();
		Registry();
        Six::SGetTimer()->SetFPS(60);
        if (!CreateMainWindow()) return false;
        SEPanelRegistry::Get().CreateAll(m_panels);
        for (auto& [n, p] : m_panels) {
            if (p) p->OnInit();
        }
        Six::SEntity* scene = nullptr;
        // ★ 启动时的项目: 自动发现 —— <exe名>.sixproj.json, 没有同名就找
        //   <项目根>/*.sixproj.json(SGetProjectFile 就是这么定的)。
        //   找不到就以"无项目"启动: 编辑器面板照常可用, 只是没有场景。
        const Six::SPath projFile = Six::SGetProjectFile();
        if (projFile.ToString().empty()) {
            SIX_WARNING("No *.sixproj.json found, starting without a project", "Editor");
        }
        else {
            m_loadedproject = OpenProj(projFile, scene);
        }
        if (!scene) {
            // ★ 没有项目 -> 没有场景。压力测试整块跳过(原来这里会空指针解引用)
            SIX_WARNING("No active scene, skip the 1000-teapot stress test", "Editor");
        }
        else {
            if (!BuildStressTest(scene)) return false;
        }
        m_panels["Game View"] = new SEGameView();
        static_cast<SEGameView*>(m_panels["Game View"])->SetViewport(Six::SViewport::Create(1280, 720));
        const bool gameViewWindowed = Six::SGetConfigBoolIn("window", "windowed", false);
        static_cast<SEGameView*>(m_panels["Game View"])->SetWindowed(gameViewWindowed);
        if (gameViewWindowed) {
            // ★ 独立渲染窗口: 真 GLFW 窗口, 共享主窗口的 GL context。
            //   场景照旧渲到 FBO(主 context), 每帧把 FBO 颜色纹理 blit 过去。
            if (!static_cast<SEGameView*>(m_panels["Game View"])->CreateStandaloneWindow(
                    1280, 720, "SixEngine Editor - Game View")) {
                std::cerr << "[Editor] 独立 Game View 窗口创建失败, 退回内嵌模式" << std::endl;
                static_cast<SEGameView*>(m_panels["Game View"])->SetWindowed(false);
            }
        }
        if (!scene) {
            // ★ 没有项目 -> 没有场景, 没有渲染系统可挂 viewport
            SIXLOG(Six::SLogLevel::Warning, "No active scene, no render system to bind.", "Editor");
        }
        else if (auto* rs = scene->GetSystem<Six::SRenderSystem>())
        {
            rs->SetViewport(static_cast<SEGameView*>(m_panels["Game View"])->GetViewport());
        }
        else {
			SIXLOG(Six::SLogLevel::Warning, "Missing render system!", "Editor");
        }
        Six::SApplication::OnInit();

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
        {
            ImFontConfig cfg; 
            ImFont* cjk = io.Fonts->AddFontFromFileTTF(
                "C:/Windows/Fonts/msyh.ttc", 16.0f, &cfg,
                io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
            if (cjk) io.FontDefault = cjk;
            else std::cerr << "[Editor] Failed to load Chinese font" << std::endl;
        }
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOpenGL(GetWindow()->GetNativeWindow(), true);
        ImGui_ImplOpenGL3_Init("#version 330");
        // 注: viewport system 在 ImGui_ImplGlfw_Init 内部自动初始化
        m_imguiReady = true;
        SyncPanelVisibility();
        m_inited = ok;
        // ★ 主动回放等待队列: 建场景时发的 SSceneLoadedEvent 是在 app 初始化完之前
        //   派发的(被总线排队了), 而 Hierarchy 面板这时才刚建好 -> 这里回放一次,
        //   面板才收得到(否则要等到下一次 Dispatch 才触发, 不碰鼠标就一直没有)。
        Six::SEventBus::Get().FlushWaiting();
        return ok;
    }

    void SEditorApp::OnUpdate() {
        if (auto* gv = static_cast<SEGameView*>(m_panels["Game View"])) {
            if (gv->GetViewport()) {
                int fw = 0, fh = 0;
                if (gv->IsWindowed()) {
                    // 独立窗口模式: FBO 跟着独立窗口的像素尺寸
                    gv->GetStandaloneSize(fw, fh);
                }
                else {
                    // 内嵌模式: FBO 跟着 ImGui 面板尺寸
                    fw = (int)gv->GetSize().x;
                    fh = (int)gv->GetSize().y;
                }
                if (fw > 0 && fh > 0) gv->GetViewport()->ResizeViewport(fw, fh);
            }
        }
        //render
        Six::SApplication::OnUpdate();
        if (!m_imguiReady) return;

        ImGui_ImplGlfw_NewFrame();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();

        BuildDockLayout();

        for (auto&[n,p]:m_panels)
        {
            if (p) p->Render();   // 要在 ImGui::Render() 之前 — Render() ends frame
        }
        UpdateStyle();
        SyncRuntimeFocus();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // viewport / platform windows: Update + render  detached OS windows
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        // ★ 独立渲染窗口: 切到它的 context -> blit FBO 颜色纹理 -> swap -> 切回主 context
        if (auto* gv = static_cast<SEGameView*>(m_panels["Game View"])) {
            if (gv->IsWindowed()) gv->PresentStandalone();
        }
        if (auto* win = GetWindow()) {
            glfwMakeContextCurrent(win->GetNativeWindow());
            win->OnUpdate();
        }
    }

    // ★ Runtime 输入焦点同步 —— 决定编辑器的输入要不要驱动游戏。
    //   独立窗口: 游戏窗口拿到 OS 焦点 -> 进入游戏输入上下文
    //   内嵌模式: 用户点了 Game View 画面 -> 进入游戏输入上下文
    void SEditorApp::SyncRuntimeFocus() {
        auto* gv = static_cast<SEGameView*>(m_panels["Game View"]);
        if (!gv) return;
        Six::SInput& input = Six::SInput::Get();

        // ★ L 键兜底: 内嵌模式下焦点关着时, 引擎那边收不到 L
        //   (事件被环境过滤掉了), 这里用 ImGui 的原始按键状态救回来。
        if (ImGui::GetCurrentContext() && ImGui::IsKeyPressed(ImGuiKey_L))
            input.SetRuntimeActive(true);

        if (gv->IsWindowed()) {
            const bool focused = gv->StandaloneHasFocus();
            if (!m_standaloneFocusInit) {
                // 首帧只记录状态, 不激活 —— 免得编辑器一启动就把鼠标锁死
                m_standaloneFocusInit = true;
                m_lastStandaloneFocus = focused;
                return;
            }
            if (focused != m_lastStandaloneFocus) {
                m_lastStandaloneFocus = focused;
                // ★ 只在"由无到有"的跃迁上激活 —— ESC 释放掉的焦点
                //   不会被"游戏窗口还挂着 OS 焦点"顶回来
                input.SetRuntimeActive(focused);
            }
        }
        else {
            // 内嵌模式: 用户点了 Game View 画面 -> 进入游戏输入上下文
            if (gv->ConsumeRuntimeFocusRequest()) {
                input.SetRuntimeActive(true);
            }
            // 点别处 -> 交还控制权
            else if (ImGui::GetCurrentContext() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                input.SetRuntimeActive(false);
            }
        }
    }

    bool SEditorApp::OpenProj(const Six::SPath& path, Six::SEntity*& scn)
    {
        scn = nullptr;
        // ★ LoadProject 内部会先把项目根切到新项目的目录,
        //   否则 "Config Path" / "Scene Path" / "Assets Path" 还会按旧项目解析。
        if (!Six::SAppContext::LoadProject(path)) {
            SIX_ERROR(SFORMAT("Failed to load project: {}", path.ToString()), "Editor");
            return false;
        }

        auto* project = Six::SGetProject();
        if (!project || !project->IsLoaded()) {
            SIX_ERROR("SGetProject() returns null or the project is not loaded", "Editor");
            return false;
        }

        // ★ 资产要真的建出来(网格上传 GPU / 着色器编译 / 贴图解码),
        //   所以必须在 GL context 活着的时候调 —— 主窗口建好之后才安全。
        if (!project->LoadAssets()) {
            SIX_WARNING("Project has no loadable assets", "Editor");
        }

        const std::string entry = project->GetEntryPoint();
        const auto& scenes = project->GetSetting()->GetScenes();

        std::shared_ptr<Six::SSceneTree> targetSceneTree = nullptr;
        for (const auto& sceneTree : scenes) {
            if (sceneTree && sceneTree->GetName() == entry) {
                targetSceneTree = sceneTree;
                break;
            }
        }

        if (!targetSceneTree && !scenes.empty()) {
            targetSceneTree = scenes[0];
            SIX_ERROR(SFORMAT("No EntryPoint: {}，Back to the first scene: {}",
                entry, targetSceneTree->GetName()), "Editor");
        }

        if (!targetSceneTree) {
            SIX_ERROR("Have no scene tree", "Editor");
            return false;
        }

        SIX_INFO(SFORMAT("Entry Point 场景: {} (共 {} 个场景资产)", targetSceneTree->GetName(), scenes.size()), "Editor");
        Six::SEntity* scene = targetSceneTree->BuildScene(entry);
        if (!scene) {
            SIX_ERROR(SFORMAT("Failed to make scenetree: {}", entry), "Editor");
            return false;
        }

        // ★ 旧场景必须先拆掉, 再 SetActiveScene(新场景):
        //   SetActiveScene 遇到同名场景会【直接早退】—— 不换 m_activeScene、
        //   也不派发 SSceneLoadedEvent —— Hierarchy 会一直指着已经删掉的旧场景。
        UnloadActiveScene();
        // ★ 记住当前场景资产 -> Save Scene 要靠它写回文件
        //   (必须在 UnloadActiveScene 之后设: 它会把旧引用 reset 掉)
        m_activeSceneTree = targetSceneTree;
        SIX_INFO(SFORMAT("旧场景已卸载, 切换到新场景: {}", scene->GetName()), "Editor");

        AddSceneToRoot(scene);
        SetActiveScene(scene->GetName());

        auto it = m_panels.find("Game View");
        if (it != m_panels.end()) {
            auto* gv = static_cast<SEGameView*>(it->second);
            if (gv) {
                if (auto* rs = scene->GetSystem<Six::SRenderSystem>()) {
                    rs->SetViewport(gv->GetViewport());
                }
            }
        }
        scn = scene;
        return true;
    }

    // ★ 1000 茶壶压力测试: 在场景里铺一片实例化网格, 压渲染/实例化批处理。
    //   单独拆出来是因为它只在"项目打开成功、有场景"的时候才跑。
    bool SEditorApp::BuildStressTest(Six::SEntity* scene)
    {
        if (!scene) return false;
        auto teapotMesh = Six::SMeshLoader::Load(Six::SPath("#Mesh/teapot.obj"), false, 0.3f);
        auto teapotMat  = Six::SMaterial::MakeDefault();
        if (!teapotMesh || !teapotMat) {
            std::cerr << "[Editor] 1000 teapot 压力测试资源加载失败"
                << "(#Mesh/teapot.obj 或默认 shader)" << std::endl;
            return false;
        }
        const int kGridSide = 32;
        const float kSpacing = 2.2f;
        const float kHalf = 0.5f * (kGridSide - 1) * kSpacing;
        for (int i = 0;i < 1000;i++) {
            auto entt = scene->CreateChild(std::format("Testing #{}", i));
            auto trans = entt->CreateComponent<Six::STransform>();
            const int gx = i % kGridSide;
            const int gz = i / kGridSide;
            // ★ y=0: 不挂刚体 -> 不会掉下来, 必须放在地面上, 不然飘在相机上方
            trans->position = { (gx * kSpacing) - kHalf, 0.f, (gz * kSpacing) - kHalf };
            // ★ 压力测试本体: 挂渲染资源 -> 每个实体一次 draw call
            entt->CreateComponent<Six::SRenderRes>(teapotMesh, teapotMat);
            // ★ 挂上实例化标记 -> RenderSystem 会把这 1000 个连续实体合成 1 批,
            //   也就是 1 次 glDrawElementsInstanced, 而不是 1000 次。
            entt->CreateComponent<Six::SRenderInstanceableTag>();
        }
        for (auto* child : scene->GetChildren()) {
            if (child->GetName() != "Main Camera") continue;
            auto* camTr = child->GetComponent<Six::STransform>();
            if (camTr) {
                //   站在网格外(z=58, 网格最远 z=46.5), 压低到 y=12 贴地平视:
                //   近处茶壶 ~84px 清楚看得出是茶壶, 远处一路排到地平线。
                //   俯角 11 度 -> 视线中心落在 z=-3.8(≈原点)。
                camTr->position = glm::vec3(0.0f, 18.0f, 40.0f);
                camTr->rotation = glm::radians(glm::vec3(-24.0f, 0.0f, 0.0f));
            }
            break;
        }
        return true;
    }

    // ★ 拆掉当前激活场景:
    //   End() 让 systems 收尾(物理 ClearScene / 渲染 Shutdown),
    //   DeleteScene 把 m_activeScene 置空(避开 SetActiveScene 的同名早退),
    //   Delete() 真正释放实体树 —— 它内部是 delete this, 之后不能再碰这个指针。
    void SEditorApp::UnloadActiveScene()
    {
        auto* old = GetActiveScene();
        if (!old) return;
        // ★ 编辑器选中态里存的全是旧场景的实体/组件裸指针, 场景一拆就全成悬垂指针:
        //   Inspector 每帧都读 SEContext::Get().selected -> 直接访问已释放的内存。
        //   必须先把选中态清干净。
        SEContext::Get().selected = nullptr;
        SEContext::Get().pendingDeleteETT = nullptr;
        SEContext::Get().pendingDeleteComp = nullptr;
        SEContext::Get().pendingDeleteProg = nullptr;
        SEContext::Get().pendingDeleteSys = nullptr;
        SEContext::Get().renameing = nullptr;
        // ★ 旧场景资产引用一起丢 —— 不然 Save Scene 会写到上一个场景的文件
        m_activeSceneTree.reset();
        old->End();
        DeleteScene(old);
        old->Delete();
    }

    void SEditorApp::BuildDockLayout() {
        const ImGuiViewport* vp = ImGui::GetMainViewport();

        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::SetNextWindowViewport(vp->ID);

        const ImGuiWindowFlags hostFlags =
            ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("##EditorDockHost", nullptr, hostFlags);
        ImGui::PopStyleVar(3);

        const ImGuiID dockspaceId = ImGui::GetID("##EditorDockSpace");

        // ★ 标题栏的 "*" = 场景有未保存的改动
        {
            Six::SEntity* scene = GetActiveScene();
            const bool dirty = scene && scene->IsDirty();
            if (auto* w = GetWindow()) {
                std::string title = w->GetData().title;
                // 去掉上一帧追加的 " *"
                if (title.size() >= 2 && title.compare(title.size() - 2, 2, " *") == 0)
                    title.resize(title.size() - 2);
                if (dirty) title += " *";
                if (title != m_lastTitle) {
                    w->SetTitle(title);
                    m_lastTitle = title;
                }
            }
        }
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                // ★ 当前项目(打开别的项目后会跟着变) —— 顺带一个"打开成功没有"的直观反馈
                if (m_loadedproject) {
                    if (auto* proj = Six::SGetProject()) {
                        ImGui::TextDisabled("Project: %s", proj->GetName().c_str());
                        ImGui::Separator();
                    }
                }
                // ★ Save Scene —— 有未保存改动时菜单项后面带 "*"
                {
                    Six::SEntity* scene = GetActiveScene();
                    const bool dirty = scene && scene->IsDirty();
                    if (ImGui::MenuItem(dirty ? "Save Scene*" : "Save Scene", nullptr, nullptr,
                                           (bool)m_activeSceneTree)) {
                        if (!m_activeSceneTree || !m_activeSceneTree->Apply()) {
                            SIX_ERROR("Failed to save scene", "Editor");
                        } else {
                            SIX_INFO("Scene saved", "Editor");
                            // ★ 存盘成功 -> 清脏(失败不清, 让用户知道没存上)
                            if (scene) scene->ClearDirtyRecursive();
                        }
                    }
                }
                if (ImGui::MenuItem("Exit")) m_running = false;
                if (ImGui::MenuItem("Open Scene Tree")) {
					const std::string filePath = Six::SUtils::FileDialog(
                        L"Open Scene Tree",
                        L"Six Asset (*.sixasset.json)\0*.sixasset.json\0Six Asset-Legacy (*.sixassets.json)\0*.sixassets.json\0All Files (*.*)\0*.*\0"
                    );
                    SIX_DEBUG(SFORMAT("Path:{}", filePath),"Debug");
                    if(!filePath.empty()){
                        auto handle = Six::SAssetsManager::GetInstance().LoadAsset(filePath);
                        if (!handle.IsValid()) SIX_ERROR("handle invalid", "Editor");
                        else {
                            auto sceneTree = Six::SAssetsManager::GetInstance().GetAssetAs<Six::SSceneTree>(handle.uuid);
                            if (!sceneTree) SIX_ERROR("asset is not a scene tree", "Editor");
                            else {
                                auto* scene = sceneTree->BuildScene(sceneTree->GetName());
                                if (!scene) SIX_ERROR("build scene failed", "Editor");
                                else {
                                    m_activeSceneTree = sceneTree;   // ★ 记住场景资产 -> Save Scene
                                    AddSceneToRoot(scene);
                                    SetActiveScene(scene->GetName());
                                }
                            }
                        }
                    }
                }
                if (ImGui::MenuItem("Open Project"))
                {
                    const std::string filePath = Six::SUtils::FileDialog(
                        L"Open Project",
                        L"Six Project (*.sixproj.json)\0*.sixproj.json\0All Files (*.*)\0*.*\0"
                    );
                    if (!filePath.empty()) {
                        Six::SEntity* newScene = nullptr;
                        if (OpenProj(Six::SPath(filePath), newScene)) {
                            SIX_INFO(SFORMAT("Project opened: {}", filePath), "Editor");
                        }
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Project Settings")) {
                    m_panels["Project Setting"]->SetOpen(true);
                };
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                for (const auto& [name, panel] : m_panels) {
                    if(panel->IsImportant()){
                        if (ImGui::MenuItem(name.c_str(), nullptr, nullptr, true)) {
                            panel->SetOpen(true);
                        };
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Layout")) {
                for (const auto& kv : SELayout::Get().Presets()) {
                    const bool cur = (kv.first == SELayout::Get().CurrentName());
                    if (ImGui::MenuItem(kv.first.c_str(), nullptr, cur) && !cur) {
                        SELayout::Get().SetCurrent(kv.first);
                        SyncPanelVisibility();   // preset 里没列出的面板保持关闭
                    }
                }
                if (ImGui::MenuItem("Close All Panels")) CloseAll();
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Testing")) {
                if (ImGui::MenuItem("Try Log", nullptr, nullptr, true)) {
                    SIXLOG(Six::SLogLevel::Info, "Testing Log", "Testing");
                    SIXLOG(Six::SLogLevel::Debug, "Testing Log", "Testing");
                    SIXLOG(Six::SLogLevel::Warning, "Testing Log", "Testing");
                    SIXLOG(Six::SLogLevel::Error, "Testing Log", "Testing");
                    SIXLOG(Six::SLogLevel::Fatal, "Testing Log", "Testing");
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("SixEngine")) {
                if (ImGui::MenuItem("About", nullptr, nullptr, true)) {
                    m_panels["About"]->SetOpen(true);
                }
                ImGui::TextLinkOpenURL("Bilibili", "https://www.bilibili.com/video/BV1e9UHzxEey/?share_source=copy_web&vd_source=149dfe976b27421b6a228fbd616a2039");
                if (ImGui::MenuItem("Santa!", nullptr, nullptr, true)) {
                    Six::SAudioManager::Get().PlayOnce(Six::SAssetsManager::GetInstance().LoadAsset("//santa.sixasset.json"));
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }

        // 布局交给 SELayout 管:首次启动 / 用户切换 preset 时重建,其余帧不动
        SELayout& layout = SELayout::Get();
        if (layout.NeedsRebuild()) {
            // ★ Game View 独立窗口时不能进 dock —— dock 里的窗口 DockIsActive=true,
            //   ImGui 就不会给它建独立 viewport。
            std::vector<std::string> skip;
            if (static_cast<SEGameView*>(m_panels["Game View"])->IsWindowed())
                skip.push_back("Game View");
            layout.Apply(dockspaceId, layout.Current(), skip);
            layout.MarkBuilt();
        }

        ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();
    }

    void SEditorApp::CloseAll()
    {
        for (auto& [n, p] : m_panels)
        {
            p->SetOpen(false);
        }
    }

    void SEditorApp::SyncPanelVisibility()
    {
        CloseAll();
        const SEGUILayout& cur = SELayout::Get().Current();
        for (const auto& e : cur.elements)
        {
            for (auto& kv : m_panels)
            {
                SEPanel* p = kv.second;
                if (p && p->GetTitle() == e.title)
                {
                    p->SetOpen(true);
                    break;
                }
            }
        }
    }

    void SEditorApp::UpdateStyle()
    {
        auto& style = ImGui::GetStyle();
        auto border_color = Six::SGetConfigFloatArrayIn("style", "border-color", {0.f,0.f,0.f,0.7f});
        auto background_color = Six::SGetConfigFloatArrayIn("style", "background-color", {0.f,0.f,0.f,1.f});
        auto text_color = Six::SGetConfigFloatArrayIn("style", "text-color", {0.f,0.f,0.f,1.f});
        auto alpha = Six::SGetConfigFloatIn("style", "alpha", 1.f);
        auto dalpha = Six::SGetConfigFloatIn("style", "disabled-alpha", 0.6f);
        auto rounding = Six::SGetConfigFloatIn("style", "rounding", 0.0f);
        style.Colors[ImGuiCol_Border] = ImVec4(border_color[0], border_color[1], border_color[2], border_color[3]);
        style.Colors[ImGuiCol_WindowBg] = ImVec4(background_color[0], background_color[1], background_color[2], background_color[3]);
        style.Colors[ImGuiCol_Text] = ImVec4(text_color[0], text_color[1], text_color[2], text_color[3]);
        style.Alpha = std::clamp(alpha,0.1f,1.f);
        style.DisabledAlpha = dalpha;
        style.WindowRounding = rounding;
    }

    void SEditorApp::OnShutdown() {
        if (static_cast<SELogWin*>(m_panels["Logger"])) {
            static_cast<SELogWin*>(m_panels["Logger"])->Send(Six::SLogLevel::Info, "Editor shutting down.", "Shutdown", __FILE__, __TIME__, __LINE__);
            m_panels["Logger"] = nullptr;
        }
        if (m_imguiReady) {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();  // viewposrt system SHUTDOWN 也在内部
            ImGui::DestroyContext();
        }
        Six::SApplication::OnShutdown();
        // ★ 独立窗口要在主窗口之前销毁(它共享主窗口的 context)
        if (static_cast<SEGameView*>(m_panels["Game View"])) {
            static_cast<SEGameView*>(m_panels["Game View"])->DestroyStandaloneWindow();
        }
        if (static_cast<SEGameView*>(m_panels["Game View"])->GetViewport()) { delete static_cast<SEGameView*>(m_panels["Game View"])->GetViewport(); m_panels["Game View"] = nullptr; }
        for (auto& [n, p] : m_panels)
        {
            p = nullptr;
        }
    }

    void SEditorApp::OnEvent(Six::SEvent& e)
    {
        if (e.is<Six::SSceneLoadedEvent>())
        {
            auto& signal = static_cast<Six::SSceneLoadedEvent&>(e);
            if (auto scene = signal.GetScene())
            {
                auto it = m_panels.find("Game View");
                auto* gameview = (it != m_panels.end()) ? static_cast<SEGameView*>(it->second) : nullptr;
                if (gameview)
                {
                    // ★ 场景可能没有 RenderSystem(空场景 / 没配渲染系统) —— 直接解引用会崩
                    if (auto* rs = scene->GetSystem<Six::SRenderSystem>())
                        rs->SetViewport(gameview->GetViewport());
                }
            }
        }
    }

    bool SEditorApp::ShouldClose() {
        auto* win = GetWindow();
        return (win && win->ShouldClose()) || !m_running;
    }

}
