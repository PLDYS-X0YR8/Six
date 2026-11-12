#include "spch.h"
#include "Input.h"
#include "../Application.h"
#include "../AppContext.h"
#include "../Timer.h"
#include <glfw3.h>
#include <map>

namespace Six {
	// ★ SCodeButton::IsPressed() 的实现(声明在 Core/Defines/AllDefines.h)。
	//   放在这里是因为只有本文件能同时看到 SCodeButton 和完整的 SInput。
	bool SCodeButton::IsPressed() const {
		if (type == SButtonType::Keyboard)
			return SInput::Get().IsKeyDown(code);
		else
			return SInput::Get().IsMouseButtonDown(code);
	}

	void SInput::Update() {
		auto events = Six::SEventQueue::Get().GetAll();
		for (auto* ev:events)
		{
			// ★ 按来源窗口判断这个事件属于哪个环境:
			//   Runtime 窗口的事件 -> Runtime
			//   Editor  窗口的事件 -> Runtime(仅当 Runtime 输入上下文激活时)
			//   找不到来源窗口的旧事件 -> 按 Editor(保守, 不驱动游戏)
			const SWindowEnvironment winEnv = SWindow::GetEnvironmentOf(ev->GetSourceWindow());
			const bool isRuntime = (winEnv == SWindowEnvironment::Runtime) ||
				(m_runtimeActive && winEnv == SWindowEnvironment::Editor);

			bool accept = false;
			switch (m_env) {
			case SRuntimeEnvironment::Runtime: accept = isRuntime;  break;
			case SRuntimeEnvironment::Editor:  accept = !isRuntime; break;
			case SRuntimeEnvironment::Both:    accept = true;       break;
			}
			// ★ 抬起类事件无条件接受 —— 否则"按下"状态永远清不掉:
			//   按住 W 时焦点切走 -> 松手被过滤 -> m_KeysDown[W] 永远 true -> 相机一直走
			const bool isRelease = ev->is<SKeyReleasedEvent>() || ev->is<SMouseButtonReleasedEvent>();
			if (!accept && !isRelease) continue;

			// ★ Both 模式: 键盘两边都收, 但鼠标只跟 Runtime 窗口
			//   (两个窗口坐标系不同, 混着算 delta 会是巨大跳变 -> 视角疯转)
			if (m_env == SRuntimeEnvironment::Both && !isRuntime &&
				SWindow::GetRuntimeWindow() != nullptr &&
				(ev->is<SMouseMovedEvent>() || ev->is<SMouseScrolledEvent>()))
				continue;

			// ★★ TEMP PROBE (验证用, 完事删掉) ★★
			if (ev->is<SKeyPressedEvent>()) {
				const int pk = (int)static_cast<const SKeyPressedEvent*>(ev)->GetKeyCode();
				if (pk == 87 || pk == 76 || pk == 27) {
					static int lastAccept = -1;
					if (lastAccept != (int)accept) {
						lastAccept = (int)accept;
						std::cerr << "[INP] accept=" << (int)accept
							<< " key=" << pk
							<< " srcEnv=" << (int)winEnv
							<< " isRuntime=" << (int)isRuntime << std::endl;
					}
				}
			}

			// ★ 环境切换的那一帧: 鼠标 delta 会是跨坐标系的巨大跳变 -> 视角疯转
			if (accept && isRuntime != m_lastEventWasRuntime) {
				m_LastMousePos = m_MousePos;
				m_lastEventWasRuntime = isRuntime;
			}

			if (ev->is<SKeyPressedEvent>())
			{
				auto event = static_cast<const SKeyPressedEvent*>(ev);
				if (event->GetRepeat() == 0) {
					m_KeysPressed[(int)event->GetKeyCode()] = true;
				}
				m_KeysDown[(int)event->GetKeyCode()] = true;
			}
			else if (ev->is<SKeyReleasedEvent>()) {
				auto event = static_cast<const SKeyReleasedEvent*>(ev);
				m_KeysReleased[(int)event->GetKeyCode()] = true;
				m_KeysDown[(int)event->GetKeyCode()] = false;
			}
			else if (ev->is<SMouseButtonPressedEvent>())
			{
				auto event = static_cast<const SMouseButtonPressedEvent*>(ev);
				m_MousePressed[(int)event->GetMouseButton()] = event->GetRepeat() == 0;
				m_MouseDown[(int)event->GetMouseButton()] = true;
			}
			else if (ev->is<SMouseButtonReleasedEvent>()) {
				auto event = static_cast<const SMouseButtonReleasedEvent*>(ev);
				m_MouseReleased[(int)event->GetMouseButton()] = true;
				m_MouseDown[(int)event->GetMouseButton()] = false;
			}
			else if (ev->is<SMouseMovedEvent>())
			{
				auto event = static_cast<const SMouseMovedEvent*>(ev);
				m_MousePos = { event->GetX(),event->GetY() };
			}
			else if (ev->is<SMouseScrolledEvent>())
			{
				auto event = static_cast<const SMouseScrolledEvent*>(ev);
				m_MouseScroll = { event->GetX(),event->GetY() };
			}
		}
		for (auto& axis : m_axises) {
			float dt = Six::SGetTimer()->deltatime;
			// 1. 鼠标增量轴（如 Mouse X/Y）特殊处理，直接读 Delta
			if (axis.type == SAxisType::MouseX) {
				axis.calc = (m_MousePos.first - m_LastMousePos.first) * axis.sensitivity;
				continue;
			}
			else if (axis.type == SAxisType::MouseY) {
				axis.calc = (m_MousePos.second - m_LastMousePos.second) * axis.sensitivity;
				continue;
			}

			// 2. 纯按键轴（键盘或鼠标按键）的平滑计算
			double target = 0.0;

			// 只要任何一个正向键按下，target 就 +1
			if (axis.positiveButton.IsPressed() || axis.alt_positiveButton.IsPressed()) {
				target += 1.0;
			}
			// 只要任何一个负向键按下，target 就 -1
			if (axis.negativeButton.IsPressed() || axis.alt_negativeButton.IsPressed()) {
				target -= 1.0;
			}

			// 3. 平滑插值 (Gravity / Sensitivity)
			if (target != 0.0) {
				// 如果有输入，按灵敏度靠近目标值
				double step = axis.sensitivity * dt;
				if (axis.calc < target) {
					axis.calc = std::min(axis.calc + step, target);
				}
				else if (axis.calc > target) {
					axis.calc = std::max(axis.calc - step, target);
				}
			}
			else {
				// 如果没有输入，按重力回弹到 0
				double step = axis.gravity * dt;
				if (axis.calc < target) {
					axis.calc = std::min(axis.calc + step, target);
				}
				else if (axis.calc > target) {
					axis.calc = std::max(axis.calc - step, target);
				}
			}
		}
		
	}

	void SInput::EndFrame() {
		memset(m_KeysPressed, 0, sizeof(m_KeysPressed));
		memset(m_KeysReleased, 0, sizeof(m_KeysReleased));
		memset(m_MousePressed, 0, sizeof(m_MousePressed));
		memset(m_MouseReleased, 0, sizeof(m_MouseReleased));
		m_MouseScroll = { 0.0f, 0.0f };
		m_LastMousePos = m_MousePos;
	}

	double SInput::GetAxis(std::string name) const
	{
		auto it = std::find_if(
			m_axises.begin(),
			m_axises.end(),
			[&name](const SAxis& axis) {
				return axis.name == name;
			}
		);
		if (it != m_axises.end())
		{
			return it->calc;
		}
	}

	std::vector<SAxis> SInput::GetAxises() const
	{
		return m_axises;
	}

	void SInput::AddAxis(SAxis a)
	{
		m_axises.push_back(a);
	}

	void SInput::DelAxis(std::string name)
	{
		auto it = std::find_if(
			m_axises.begin(),
			m_axises.end(),
			[&name](const SAxis& axis) {
				return axis.name == name;
			}
		);
		if (it != m_axises.end())
		{
			m_axises.erase(it);
		}
	}

	void SInput::SetMouseState(bool lock, bool hide)
	{
		m_lockMouse = lock;
		m_hideMouse = hide;

		// ★ 锁【Runtime 环境的窗口】(游戏窗口), 不是主窗口 ——
		//   独立窗口模式下主窗口是编辑器, 锁它等于没锁游戏(视角转不了)。
		void* target = SWindow::GetRuntimeWindow();
		if (!target) {
			// 内嵌模式 / Sandbox: 没有独立的游戏窗口 -> 退回主窗口
			if (auto* app = Six::SGetApp()) {
				if (auto* w = app->GetWindow()) target = w->GetNativeWindow();
			}
		}
		if (!target) return;
		auto window = (GLFWwindow*)target;
		if (m_lockMouse) {
			m_LastMousePos = m_MousePos;
			if (m_hideMouse)
			{
				glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			}
			else {
				glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_CAPTURED);
			}
		}
		else {
			if (m_hideMouse)
			{
				glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
			}
			else {
				glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
			}
		}
	}

	void SInput::SetRuntimeActive(bool on) {
		if (m_runtimeActive == on) return;
		m_runtimeActive = on;
		// ★ 焦点与鼠标锁定状态保持一致: 进游戏 -> 锁+藏; 退出 -> 放开
		SetMouseState(on, on);
	}

	bool SInput::IsRuntimeActive() const {
		const SApplication* app = Six::SGetApp();
		if (!app) return true;
		// ★ Sandbox: 主窗口本身就是游戏窗口 -> 永远处于 Runtime 输入上下文
		if (app->GetMainWindowEnvironment() == SWindowEnvironment::Runtime) return true;
		// ★ Editor: 由 Editor 每帧写入
		//   (独立窗口 = 游戏窗口有 OS 焦点; 内嵌 = 点过 Game View 画面)
		return m_runtimeActive;
	}

	bool SInput::IsKeyDown(int keycode) const {
		if (keycode < 0 || keycode >= 512) return false;
		return m_KeysDown[keycode];
	}

	bool SInput::IsKeyPressed(int keycode) const {
		if (keycode < 0 || keycode >= 512) return false;
		return m_KeysPressed[keycode];
	}

	bool SInput::IsKeyReleased(int keycode) const {
		if (keycode < 0 || keycode >= 512) return false;
		return m_KeysReleased[keycode];
	}
	bool SInput::IsMouseButtonDown(int button) const {
		if (button < 0 || button >= 8) return false;
		return m_MouseDown[button];
	}

	bool SInput::IsMouseButtonPressed(int button) const {
		if (button < 0 || button >= 8) return false;
		return m_MousePressed[button];
	}

	bool SInput::IsMouseButtonReleased(int button) const {
		if (button < 0 || button >= 8) return false;
		return m_MouseReleased[button];
	}

	bool SInput::IsKeyDown(SKeyCodes keycode) const{
		return IsKeyDown(static_cast<int>(keycode));
	}
	bool SInput::IsKeyPressed(SKeyCodes keycode) const {
		return IsKeyPressed(static_cast<int>(keycode));
	}
	bool SInput::IsKeyReleased(SKeyCodes keycode) const {
		return IsKeyReleased(static_cast<int>(keycode));
	}
	bool SInput::IsMouseButtonDown(SMouseButton keycode) const {
		return IsMouseButtonDown(static_cast<int>(keycode));
	}
	bool SInput::IsMouseButtonPressed(SMouseButton keycode) const {
		return IsMouseButtonPressed(static_cast<int>(keycode));
	}
	bool SInput::IsMouseButtonReleased(SMouseButton keycode) const {
		return IsMouseButtonReleased(static_cast<int>(keycode));
	}
}