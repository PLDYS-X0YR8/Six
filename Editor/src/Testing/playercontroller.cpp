#include "playercontroller.h"
#include <imgui.h>
#include <glm/gtc/quaternion.hpp>

bool PlayerController::Init() {
	// 必需组件: 没有就先建上, 再取一次
	SIX_REQUARED_COMPONENT(Six::STransform)
	m_transform = m_owner->GetComponent<Six::STransform>();
	// ★ 从场景里已经设好的相机朝向反解初始 yaw/pitch。
	//   否则 Look() 里的 yaw/pitch 从 0 起算, 一有鼠标输入就把相机掰成贴地平视:
	//   SEditorApp 给的 -24° 俯角被直接覆盖, 1000 茶壶网格就挤成地平线一条线。
	//   分解顺序要和 Look() 组装时一致(rotation = yawQuat * pitchQuat)。
	if (m_transform) {
		const glm::quat& q = m_transform->rotation;
		// 相机朝局部 -Z: forward = q * (0,0,-1)
		const glm::vec3 fwd = q * glm::vec3(0.f, 0.f, -1.f);
		yaw   = glm::degrees(std::atan2(-fwd.x, -fwd.z));
		pitch = glm::degrees(std::asin(glm::clamp(fwd.y, -1.f, 1.f)));
	}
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
	// ★ 游戏输入走 EventBus(SInput 自己的按键状态), 跟 ImGui 是两套独立系统。
	//   旧代码用 WantCaptureKeyboard 拦截: 内嵌模式下点完 Game View 后 ImGui
	//   仍持有键盘焦点, WantCaptureKeyboard=true -> Move/Look 永远不执行 -> 相机"控制不了"。
	//   只在真正输入文本(Inspector 里改数值)时才让路。
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput) return;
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
