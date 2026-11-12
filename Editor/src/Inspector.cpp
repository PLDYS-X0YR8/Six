#include "Inspector.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "Testing/YSpin.h"

namespace SixEditor {
	void SEInspector::Render() {
		if (m_open) {
			if (ImGui::Begin("Inspector", &m_open))
			{
				ImGui::SeparatorText("Components");
				if (ImGui::TreeNodeEx("Transform", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed)) {
					auto selected = SEContext::Get().selected;
					Six::STransform* trans = nullptr;
					if(selected) 
					{
						trans = selected->GetComponent<Six::STransform>();
						ImGui::PushID(selected);
					}
					if(trans){
						ImGui::Text("position");
						ImGui::SameLine();
						ImGui::PushID("Transform");
						float pos[3] = { trans->position.x, trans->position.y, trans->position.z };
						if (ImGui::DragFloat3("##Position", pos, 0.1f))
							trans->position = glm::vec3(pos[0], pos[1], pos[2]);
						ImGui::Text("rotation");
						ImGui::SameLine();
						// ★ 改成欧拉角(度)显示+编辑 —— Unity/Unreal 的做法。
						//   原来显示的是四元数的 x/y/z, w 被隐式固定住:
						//   拖动时 w 不变 -> 改出来的旋转轴是歪的
						//   (normalize 只是把歪的拉回单位长度, 轴向已经错了)。
						//   GLM 的 eulerAngles(q) 返回 (X角, Y角, Z角),
						//   和 quat(x, y, z) 的构造顺序一致 -> 显示->编辑能原样往返。
						const glm::vec3 eulerRad = glm::eulerAngles(trans->rotation);
						float rot[3] = { glm::degrees(eulerRad.x), glm::degrees(eulerRad.y), glm::degrees(eulerRad.z) };
						if (ImGui::DragFloat3("##Rotation", rot, 0.5f)) {
							// ★ GLM 1.0.3 没有 quat(x,y,z) 三参构造, 从欧拉角只能用 quat(vec3)
							//   (顺序 pitch=X, yaw=Y, roll=Z, 和 eulerAngles() 的返回顺序一致)
							trans->rotation = glm::normalize(glm::quat(glm::vec3(
								glm::radians(rot[0]), glm::radians(rot[1]), glm::radians(rot[2]))));
						}
						ImGui::Text("scale   ");
						ImGui::SameLine();
						float scl[3] = { trans->scale.x, trans->scale.y, trans->scale.z };
						if (ImGui::DragFloat3("##Scale", scl, 0.1f))
							trans->scale = glm::vec3(scl[0], scl[1], scl[2]);
						ImGui::PopID();
					}
					// 配对 line17 的 PushID(selected): selected 为空时那里根本没 push,
					// 这里就不能 pop —— 否则 ID 栈多弹一层,TreePop 会撞 7419 的 assert
					if (selected) ImGui::PopID();
					ImGui::TreePop();
				}
				ImGui::SeparatorText("Programs");
				//if (ImGui::TreeNodeEx("YSpin", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed)) {
				//	auto yspin = Six::SGetApp()->GetActiveScene()->GetChild("Square")->GetProgram<YSpin>();
				//	if (yspin)
				//	{
				//		ImGui::Text("speed");
				//		ImGui::SameLine();
				//		ImGui::DragFloat("##Speed", &yspin->speed, 0.1f);
				//	}
				//	ImGui::TreePop();
				//}
				//ImGui::SeparatorText("Systems");
				//if (ImGui::TreeNodeEx("Environment-Scene", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed)) { 
				//	auto env = Six::SGetApp()->GetActiveScene()->GetSystem<Six::SEnvironment>();
				//	if (env)
				//	{
				//		ImGui::Text("intensity");
				//		ImGui::SameLine();
				//		ImGui::DragFloat("##Intensity", env->GetIntensityPtr(), 0.1f);
				//	}
				//	ImGui::TreePop();
				//} 
			}
			ImGui::End();
		}
	}
}
