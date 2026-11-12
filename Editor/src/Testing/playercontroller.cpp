#include "playercontroller.h"
#include <imgui.h>

bool PlayerController::Init() {
	// 必需组件: 没有就先建上, 再取一次
	SIX_REQUARED_COMPONENT(Six::STransform)
	m_transform = m_owner->GetComponent<Six::STransform>();
	// ★ 只有"主窗口就是游戏窗口"时(Sandbox)才在初始化时锁鼠标。
	//   Editor 里锁了会把编辑器的光标也藏掉 —— 而且锁的还是编辑器窗口,
	//   游戏窗口压根没锁上(视角转不动)。
	if (Six::SGetApp() &&
		Six::SGetApp()->GetMainWindowEnvironment() == Six::SWindowEnvironment::Runtime)
		M_INPUT.SetMouseState(true, true);
	return m_transform != nullptr;
}

void PlayerController::Update() {
	SIX_REQUARED_COMPONENT(Six::STransform)
	m_transform = m_owner->GetComponent<Six::STransform>();
	if (!m_transform) return;

	// ★ L 键: 重新进入游戏输入上下文(锁鼠标)。
	//   必须放在 IsRuntimeActive 检查【之前】 —— 否则焦点没了就再也进不去。
	if (M_INPUT.IsKeyDown(Six::SKeyCodes::SKEY_L)) {
		M_INPUT.SetRuntimeActive(true);
	}
	// ★ ESC 必须【在】WantCaptureKeyboard 检查之前处理:
	//   ImGui 捕获键盘时(比如在输入框里打字), ESC 是唯一能把鼠标解锁的出口,
	//   放在后面会被 WantCaptureKeyboard 拦掉 -> 鼠标永久锁死。
	if (M_INPUT.IsKeyDown(Six::SKeyCodes::SKEY_ESCAPE)) {
		M_INPUT.SetRuntimeActive(false);
	}

	// ★ 焦点不在 Runtime -> 游戏不响应输入
	//   (编辑器窗口的 WASD 永远不驱动游戏)
	if (!M_INPUT.IsRuntimeActive()) return;
	// ★ ImGui 正在吃键盘(输入框 / 快捷键面板) -> 不抢
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureKeyboard) return;

	Move();
	Look();
}

void PlayerController::End() {
	 
}

void PlayerController::Move()
{

	Six::SInput& input = Six::SInput::Get();
	float h = input.GetAxis("Horizontal");
	float v = input.GetAxis("Vertical");
	glm::vec3 movement = m_transform->GetForward() * v + m_transform->GetRight() * h;
	if (glm::length(movement) > 0.0f) {
		movement = glm::normalize(movement);
	}
	m_transform->Translate(movement*Six::SGetTimer()->deltatime*speed);
}
void PlayerController::Look()
{
	Six::SInput& input = Six::SInput::Get();
	float mx = -input.GetAxis("Mouse X");
	float my = -input.GetAxis("Mouse Y");
	yaw += mx * sensitivity;
	pitch += my * sensitivity;
	if (pitch > 89.0f)  pitch = 89.0f;
	if (pitch < -89.0f) pitch = -89.0f;
	glm::quat yawQuat = glm::angleAxis(glm::radians(yaw), glm::vec3(0, 1, 0));
	glm::quat pitchQuat = glm::angleAxis(glm::radians(pitch), glm::vec3(1, 0, 0));
	m_transform->rotation = glm::normalize(yawQuat * pitchQuat);
}
