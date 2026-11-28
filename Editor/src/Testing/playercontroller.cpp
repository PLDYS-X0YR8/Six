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
	if (M_INPUT.IsKeyDown(Six::SKeyCodes::SKEY_L)) {
		M_INPUT.SetRuntimeActive(true);
	}
	if (M_INPUT.IsKeyDown(Six::SKeyCodes::SKEY_ESCAPE)) {
		M_INPUT.SetRuntimeActive(false);
		Six::SUtils::BeepSound(800);
	}
	if (!M_INPUT.IsRuntimeActive()) return;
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
