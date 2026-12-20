#pragma once
#include "SixEngine.h"
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <glfw3.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "Log.h"
#include "GameView.h"
#include "Inspector.h"
#include "PanelBase.h"
#include "Hierarchy.h"
#include "ProjectSetting.h"

namespace SixEditor {
    class SEditorApp : public Six::SApplication {
    public:
        SEditorApp() = default;
        ~SEditorApp() override = default;

        bool OnInit() override;
        void OnUpdate() override;
        void OnShutdown() override;
		void OnEvent(Six::SEvent& e) override;
        bool ShouldClose() override;

        // ★ 编辑器主窗口属于 Editor 环境 —— 它的键盘不驱动游戏逻辑
        Six::SWindowEnvironment GetMainWindowEnvironment() const override {
            return Six::SWindowEnvironment::Editor;
        }
    private:
        // ★ Runtime 输入焦点同步(见 .cpp)
        void SyncRuntimeFocus();
        // ★ 出参用【引用】: 按值传指针的话, 函数里 scn = scene 对调用方无效
        bool OpenProj(const Six::SPath& path, Six::SEntity*& scn);
        // 拆掉当前激活场景(切项目 / 换场景前必须先做)
        void UnloadActiveScene();
        bool BuildStressTest(Six::SEntity* scene);
        // 独立窗口的焦点状态(用来判断"由无到有"的跃迁)
        bool m_lastStandaloneFocus = false;
        bool m_standaloneFocusInit = false;
        void BuildDockLayout();
        void CloseAll();
        void SyncPanelVisibility();
        std::unordered_map<std::string, SEPanel*> m_panels;
        bool m_imguiReady = false;
        bool m_loadedproject = false;
    }; 
}
