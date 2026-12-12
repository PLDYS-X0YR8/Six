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
        Six::SAppContext::LoadProject("E:/Six/SixEngine/Editor/Editor.sixproj.json");
        if (!CreateMainWindow()) return false;
        const std::string entry = Six::SGetProject()->GetEntryPoint();
        const auto& scenes = Six::SGetProject()->GetSetting()->GetScenes();

        std::shared_ptr<Six::SSceneTree> targetSceneTree = nullptr;

        // 3. 在列表里按名字匹配
        for (const auto& sceneTree : scenes) {
            // 假设 SSceneTree 的 GetName() 能拿到资产名，或者在加载时你用文件名作为了它的标识
            if (sceneTree && sceneTree->GetName() == entry) {
                targetSceneTree = sceneTree;
                break;
            }
        }

        if (!targetSceneTree && !scenes.empty()) {
            targetSceneTree = scenes[0];
			SIX_ERROR(SFORMAT("[Editor] 找不到对应的 EntryPoint: {}，自动回退到第一个场景: {}", entry, targetSceneTree->GetName()),"Editor");
        }

        // 5. 构建实体树
        // ★ scene 必须在 if 块外面声明: 下面 1000 个 teapot / 相机 / 系统都要用它
        Six::SEntity* scene = nullptr;
        if (targetSceneTree) {
            scene = targetSceneTree->BuildScene(entry);
            if (!scene) {
				SIX_ERROR(SFORMAT("[Editor] 场景树建实体树失败: {}", entry), "Editor");
                return false;
            }
            // 此时 scene 就是生成出来的根节点了
        }
        else {
			SIX_ERROR("[Editor] 项目中没有可用的场景树！", "Editor");
            return false;
        }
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
        // ★ 临时探针 System: 挂在 Scene 上, 用来验证 Inspector 的
        //   Enum / Vector / Dict / Func 四种形态能不能正确画出来。验证完删掉。
        scene->CreateSystem<SReflProbe>();
        AddSceneToRoot(scene);
        SetActiveScene(scene->GetName());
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
        if (auto* rs = scene->GetSystem<Six::SRenderSystem>())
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
        // ★ 日志面板 = 宿主(main.cpp 的 Six::CreateLogger)创建的 logger 实例,
        //   同一个对象既是 ImGui 面板, 又注册成 Engine 的全局 logger ——
        //   不注册的话 SGetLogger() 是 null, 任何 SIXLOG 调用都会空指针崩
        {
            auto* logger = static_cast<SixEditor::SELogWin*>(Six::CreateLogger());
            m_panels["Logger"] = logger;
            Six::SAppContext::SetLogger(logger);
        }
        m_panels["Inspector"] = new SEInspector();
        m_panels["Hierarchy"] = new SEHierarchy();
        m_panels["Project Setting"] = new SEProjSetting();
        m_panels["Project Setting"]->SetOpen(false);
        SyncPanelVisibility();
        m_inited = ok;
        // ★ 主动回放等待队列: 建场景时发的 SSceneLoadedEvent 是在 app 初始化完之前
        //   派发的(被总线排队了), 而 Hierarchy 面板这时才刚建好 -> 这里回放一次,
        //   面板才收得到(否则要等到下一次 Dispatch 才触发, 不碰鼠标就一直没有)。
        Six::SEventBus::Get().FlushWaiting();
        return ok;
    }

    void SEditorApp::OnUpdate() {
        // 用上一帧 Game View 的面板尺寸同步 FBO。
        // 必须在 m_scene->Update()(内部会 DrawTo)之前,否则这一帧的 projection
        // 和 glViewport 跟 texture 尺寸对不上。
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
        // ★ Runtime 输入焦点同步 —— 放在面板 Render 之后
        //   (Game View 的点击标记这时候才刚设上)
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

        // ===== 主菜单栏 =====
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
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
                                    AddSceneToRoot(scene);
                                    SetActiveScene(scene->GetName());
                                }
                            }
                        }
                    }
                }//TODO
                ImGui::Separator();
                if (ImGui::MenuItem("Project Settings")) {
                    m_panels["Project Setting"]->SetOpen(true);
                };
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                if (ImGui::MenuItem("Game View", nullptr, nullptr, true)) {
                    m_panels["Game View"]->SetOpen(true);
                };
                if(ImGui::MenuItem("Log", nullptr, nullptr, true)) m_panels["Logger"]->SetOpen(true);
                if(ImGui::MenuItem("Inspector", nullptr, nullptr, true)) m_panels["Inspector"]->SetOpen(true);
                if(ImGui::MenuItem("Hierarchy", nullptr, nullptr, true)) m_panels["Hierarchy"]->SetOpen(true);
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

    // 让面板的开关状态跟随当前 preset:
    //   preset 里列出的 -> 打开;没列出的 -> 保持关闭(不占 dock 位置)
    // 按 GetTitle() 匹配窗口名,所以 m_panels 的 key 叫什么都无所谓
    // ("Logger" 对应窗口名 "Log" 这个坑就自动消失了)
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
                auto* gameview = static_cast<SEGameView*>(m_panels["Game View"]);
                if (gameview)
                {
                    scene->GetSystem<Six::SRenderSystem>()->SetViewport(gameview->GetViewport());
                }
            }
        }
    }

    bool SEditorApp::ShouldClose() {
        auto* win = GetWindow();
        return (win && win->ShouldClose()) || !m_running;
    }

}
