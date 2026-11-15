#include "SEditorApp.h"
#include "Testing/YSpin.h"
#include "Testing/playercontroller.h"
#include "Testing/FPSShow.h"
#include "Layout.h"
#include <imgui_internal.h>
#include <iostream>
#include <format>
#include <random>

namespace SixEditor {

    bool SEditorApp::OnInit() {
		bool ok = true;
        Six::SGetTimer()->SetFPS(0);
        Six::SAppContext::LoadProject("E:/Six/SixEngine/Editor/Editor.sixproj.json");
        const std::string entry = Six::SGetProject()->GetEntryPoint();
        // 窗口由 SApplication 创建并拥有(尺寸/标题走项目配置), Renderer 只借用
        if (!CreateMainWindow()) return false;
        // 场景名直接用 proj 的 "Entry Point"(和 Sandbox 同一个模式)
        AddSceneToRoot(Six::SEntity::Create(entry,Six::SEntityType::Scene));
        SetActiveScene(entry);
        auto layout = Six::SVertexLayout();
        layout.elements.push_back({ 0, 3, 0x1406, 0 });                     // pos @ offset 0
        layout.elements.push_back({ 1, 2, 0x1406, 3 * sizeof(float) });       // uv @ offset 12
        layout.elements.push_back({ 2, 3, 0x1406, 5 * sizeof(float) });       // normal @ offset 20
        layout.stride = 8 * sizeof(float);
        // shared_ptr: resource ownership moves to SRenderRes, material/mesh may be shared by several entities
        auto shader = std::shared_ptr<Six::SShader>(Six::SShader::Create((Six::SGetEngineDllDir() / "builtins" / "Shader" / "DefaultShader.vert").string(), (Six::SGetEngineDllDir() / "builtins" / "Shader" / "DefaultShader.frag").string()));
        auto teapot_h = Six::SAssetsManager::GetInstance().LoadAsset("//teapot.sixasset.json");
        auto teapot_M = Six::SAssetsManager::GetInstance().GetAssetAs<Six::SMesh>(teapot_h.uuid);
        if (!teapot_M)
        {
            // ★ 只打日志, 不 ok &= false:
            //   OnInit() 返回 false 的话主循环一次都不跑, 整个 Editor 静默什么都不渲染,
            //   但退出码还是 0 —— 这种失败最难查。
            std::cout << "failed to load teapot" << "\n";
        }
        // ★ 桌子是 Model 资产 -> 实例化成 entity 层级(merge=false)
        //   Hierarchy: Table -> 柱体 -> 柱体_0(绿色桌面) / 柱体.001 -> 柱体.001_0(灰白桌腿)
        //   通用入口: 资产类型自己决定怎么实例化(SModel 覆盖了 SAsset::Instantiate)
        auto table_h = Six::SAssetsManager::GetInstance().LoadAsset("//table.sixasset.json");
        auto table = Six::Instantiate(GetActiveScene(), table_h, "Table");
        if (!table)
        {
            std::cout << "failed to load table" << "\n";
        }
        auto mat = Six::SMaterial::MakeDefault(shader);
        auto teapot = GetActiveScene()->CreateChild("Teapot");
        auto camera = GetActiveScene()->CreateChild("Main Camera");
        auto light = GetActiveScene()->CreateChild("Sun");
        {
            auto dirLight = light->CreateComponent<Six::SDirLight>();
            dirLight->dir = glm::normalize(glm::vec3(0.5f, 0.8f, 0.5f));
            dirLight->color = glm::vec3(1.f, 1.f, 1.f);
            dirLight->intensity = 3.f;
            auto transform = light->CreateComponent<Six::STransform>();
            transform->position = { 1.f,1.f,1.f };
        }
        {
            auto transform = teapot->CreateComponent<Six::STransform>();
            transform->position = glm::vec3(0.0f, 10.f, 0.0f);
            teapot->CreateComponent<Six::SRenderRes>(teapot_M, mat);
            auto teapotBody = teapot->CreateComponent<Six::SRigidBody>(glm::vec3(0.643f, 0.315f, 0.400f), 1.0f, false);
            // ★ 光滑桌面(friction = 0):
            //   YSpin 现在是靠"期望角速度"驱动自转的, 而 Bullet 的接触摩擦
            //   会在求解器阶段把角速度一步刹掉(Bullet 里没有 hook 能绕开,
            //   internalTickCallback 在 integrateTransforms 之后才调用)。
            //   摩擦为 0 时自转才能全程维持(探针实测 2.000005 rad / 10 秒)。
            teapotBody->friction = 0.f;
            teapot->CreateProgram<YSpin>();
        }
        {
            auto transform = camera->CreateComponent<Six::STransform>();
            // 相机现在朝局部 -Z 看(OpenGL 约定), 所以要站在 +Z 侧才能看到原点的方块
            transform->position = glm::vec3(0.0f, 0.0f, 3.0f);
            transform->rotation = glm::radians(glm::vec3(0.f, 0.f, -1.f));
            auto camcom = camera->CreateComponent<Six::SCamera>();
            camcom->is_main = true;
            camera->CreateProgram<PlayerController>();
        }
        {
            // ★ 桌子: 只挪根 entity 的位置, 层级内部的变换是模型自己的
            if (table) {
                auto transform = table->GetComponent<Six::STransform>();
                if (transform) transform->position = glm::vec3(0.0f, -0.5f, 0.0f);
				// ★ 碰撞盒高度必须跟【渲染出来的桌面顶面】对齐, 不能用整张桌子的包围盒:
				//   渲染(Model, merge=false, scaleFactor 0.5, transform y=-0.5),
				//   引擎实测 world matrix:
				//     根 'Table'  WM = diag(0.5, 0.5, 0.5)              <- scaleFactor
				//     子 '柱体'  WM = diag(-0.5,-0.5,0.5) + 绕Z 180°   <- node 旋转
				//   => 绿板(桌面) 世界 y ∈ [-0.55215, -0.39718]   ← 桌面顶面 = -0.39718
				//      桌腿      世界 y ∈ [-1.35190, -0.55190]
				//   盒心 = transform 位置(-0.5), 要让盒顶 = -0.39718
				//   => 盒高 = 2 * (-0.39718 + 0.5) = 0.20564
				//   ★ 之前用 0.655(整桌包围盒高) -> 盒顶在 -0.1725, 比渲染桌面高 0.2247
				//     -> 茶壶停在物理盒顶, 视觉上就悬空 0.2247 米。
				table->CreateComponent<Six::SRigidBody>(glm::vec3(1.0f, 0.20564f, 1.0f), 1.0f, true);
            }
        }
        GetActiveScene()->CreateSystem<Six::SRenderSystem>();
        GetActiveScene()->CreateSystem<Six::SPhysicsSystem>();
        GetActiveScene()->CreateSystem<FPSPrint>();
        auto env = GetActiveScene()->CreateSystem<Six::SEnvironment>();
        env->SetIntensity(3);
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
        GetActiveScene()->GetSystem<Six::SRenderSystem>()->SetViewport(static_cast<SEGameView*>(m_panels["Game View"])->GetViewport());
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

    bool SEditorApp::ShouldClose() {
        auto* win = GetWindow();
        return (win && win->ShouldClose()) || !m_running;
    }

}
