#pragma once
#include "EventBus.h"
#include "spch.h"


namespace Six {
    enum class SAxisType { Button,MouseX,MouseY };

    // ★ SInput 消费哪些环境的输入。
    //   Runtime: 只有游戏环境的输入(游戏窗口 / 点过 Game View 画面后的编辑器窗口)
    //   Editor : 只有编辑器环境的输入
    //   Both   : 两边都收(但鼠标仍然只跟 Runtime 窗口 —— 两个窗口坐标系不同,
    //            混在一起算 delta 会是巨大跳变)
    enum class SRuntimeEnvironment { Runtime, Editor, Both };
    struct SIXAPI SAxis {
        std::string name;
        SAxisType type;
        SCodeButton negativeButton;
        SCodeButton positiveButton;
        SCodeButton alt_negativeButton;
        SCodeButton alt_positiveButton;
        float gravity, sensitivity;
        bool snap = false;
        bool raw = false;
        double calc = 0.0;
    };
	class SIXAPI SInput : public SEventTarget {
	public:
		// priority 200: 早于场景 System/Program(300), 保证 Program 读到的是本帧最新输入
		SInput() : SEventTarget(200) {}
		~SInput() override = default;
		SInput(const SInput&) = delete;
		SInput& operator=(const SInput&) = delete;
		static SInput& Get() {
			static SInput input;
			return input;
		}

        bool IsKeyDown(int keycode) const;
        bool IsKeyPressed(int keycode) const;
        bool IsKeyReleased(int keycode) const;
        bool IsMouseButtonDown(int button) const;
        bool IsMouseButtonPressed(int button) const;
        bool IsMouseButtonReleased(int button) const;
        bool IsKeyDown(SKeyCodes keycode) const;
        bool IsKeyPressed(SKeyCodes keycode) const;
        bool IsKeyReleased(SKeyCodes keycode) const;
        bool IsMouseButtonDown(SMouseButton button) const;
        bool IsMouseButtonPressed(SMouseButton button) const;
        bool IsMouseButtonReleased(SMouseButton button) const;

        std::pair<float,float> GetMousePosition() const { return m_MousePos; }
        std::pair<float, float> GetMouseScroll() const { return m_MouseScroll; }

        void OnEvent(SEvent& e) override;
        void Update();
        void Init();
        void EndFrame();
        double GetAxis(std::string name) const;
        std::vector<SAxis> GetAxises() const;
        void AddAxis(SAxis a);
        void DelAxis(std::string name);
        void SetMouseState(bool lock, bool hide);

        // ★ 输入过滤: 默认 Runtime —— 只有游戏环境的输入驱动游戏逻辑
        //   (编辑器窗口的 WASD 永远不驱动游戏)
        void SetRuntimeEnvironment(SRuntimeEnvironment env) { m_env = env; }
        SRuntimeEnvironment GetRuntimeEnvironment() const { return m_env; }

        // ★ Runtime 输入上下文: 游戏逻辑现在该不该响应输入。
        //   Sandbox: 主窗口就是游戏窗口 -> 恒为 true
        //   Editor : 由 Editor 每帧写入
        //           (独立窗口 = 游戏窗口有 OS 焦点; 内嵌 = 点过 Game View 画面)
        // ★ 切换会同步鼠标锁定状态(进游戏 -> 锁+藏; 退出 -> 放开)
        void SetRuntimeActive(bool on);
        bool IsRuntimeActive() const;
    private:
        std::vector<SAxis> MakeDefaultAxis() {
            std::vector<SAxis> res;
            SAxis horizontal;
            horizontal.name = "Horizontal";
            horizontal.type = SAxisType::Button;
            horizontal.negativeButton = SKeyCodes::SKEY_LEFT;
            horizontal.positiveButton = SKeyCodes::SKEY_RIGHT;
            horizontal.alt_negativeButton = SKeyCodes::SKEY_A;
            horizontal.alt_positiveButton = SKeyCodes::SKEY_D;
            horizontal.gravity = 10.f;
            horizontal.sensitivity = 10.f;
            res.push_back(horizontal);
            SAxis vertical;
            vertical.name = "Vertical";
            vertical.type = SAxisType::Button;
            vertical.negativeButton = SKeyCodes::SKEY_DOWN;
            vertical.positiveButton = SKeyCodes::SKEY_UP;
            vertical.alt_negativeButton = SKeyCodes::SKEY_S;
            vertical.alt_positiveButton = SKeyCodes::SKEY_W;
            vertical.gravity = 10.f;
            vertical.sensitivity = 10.f;
            res.push_back(vertical);
            SAxis mouseX;
            mouseX.name = "Mouse X";
            mouseX.type = SAxisType::MouseX;
            mouseX.gravity = 0;
            mouseX.sensitivity = 0.1;
            res.push_back(mouseX);
            SAxis mouseY;
            mouseY.name = "Mouse Y";
            mouseY.type = SAxisType::MouseY;
            mouseY.gravity = 0;
            mouseY.sensitivity = 0.1;
            res.push_back(mouseY);
            return res;
        }
        bool m_KeysDown[512] = { false };
        bool m_KeysPressed[512] = { false };
        bool m_KeysReleased[512] = { false };

        bool m_MouseDown[8] = { false };
        bool m_MousePressed[8] = { false };
        bool m_MouseReleased[8] = { false };

        std::pair<float,float> m_MousePos = { 0.0f, 0.0f };
        std::pair<float, float> m_LastMousePos = { 0.0f, 0.0f };
        std::pair<float, float> m_MouseScroll = { 0.0f,0.0f };
        std::vector<SAxis> m_axises = MakeDefaultAxis();
        bool m_lockMouse = false;
        bool m_hideMouse = false;
        SRuntimeEnvironment m_env = SRuntimeEnvironment::Runtime;
        // ★ Runtime 输入上下文是否激活
        bool m_runtimeActive = false;
        // 上一帧处理的事件是不是 Runtime 环境 —— 环境切换时要重置鼠标 delta
        bool m_lastEventWasRuntime = false;
	};
}