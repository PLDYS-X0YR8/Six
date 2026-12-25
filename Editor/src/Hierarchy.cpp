#include "Hierarchy.h"

namespace SixEditor {
	void SEHierarchy::Render() {
		if (m_open) {
			if (ImGui::Begin("Hierarchy", &m_open)) {
				if (ImGui::TreeNodeEx("Scene", ImGuiTreeNodeFlags_DefaultOpen, "Scene")) {
					if (!m_scene) {
						m_scene = Six::SGetApp()->GetActiveScene();
					}
					auto* selected = SEContext::Get().selected;
					if (!selected && m_scene) {
						SEContext::Get().selected = m_scene;
					}

					if (ImGui::BeginPopupContextWindow("HierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
						if (m_scene != nullptr) {
							if (ImGui::MenuItem("Create Positioned Entity")) {
								auto* newEntity = m_scene->CreateChild("New Entity");
								newEntity->CreateComponent<Six::STransform>();
								m_scene->MarkDirty();     // ★ 新建实体 -> 场景脏
							}
							if (ImGui::MenuItem("Create Logical Entity")) {
								auto* newEntity = m_scene->CreateChild("New Entity");
								m_scene->MarkDirty();     // ★ 新建实体 -> 场景脏
							}
						}
						ImGui::EndPopup();
					}
					if (m_scene != nullptr) {
						for (auto& e : m_scene->GetChildren()) {
							DrawEntityTree(m_scene, e);
						}
					}
					if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered()) {
						if (m_scene) SEContext::Get().selected = m_scene;
					}
					ImGui::TreePop();
				} // 结束 TreeNodeEx

				// ★ 核心修复：把 F2 的检测移进 Begin/End 里面
				if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
					if (ImGui::IsKeyPressed(ImGuiKey_F2, false)) {
						if (SEContext::Get().selected && SEContext::Get().selected != Six::SGetApp()->GetActiveScene()) {
							SEContext::Get().renameing = SEContext::Get().selected;
							strncpy_s(m_renameBuffer, sizeof(m_renameBuffer), SEContext::Get().selected->GetName().c_str(), _TRUNCATE);
							m_focusNextFrame = true;
						}
					}
				}

			} // 结束 Begin
			ImGui::End();
		}
	}

	void SEHierarchy::OnEvent(Six::SEvent& e)
	{
		if (e.is<Six::SSceneLoadedEvent>())
		{
			auto& signal = static_cast<Six::SSceneLoadedEvent&>(e);
			if (auto scene = signal.GetScene())
			{
				SIX_DEBUG(SFORMAT("Hierarchy received scene loaded event: {}", scene->GetName()),"Debug");
				m_scene = scene;
			}
		}
	}

	void SEHierarchy::DrawEntityTree(Six::SEntity* scn, Six::SEntity* ent) {
		if (!ent) return;
		ImGui::PushID(ent);
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
		if (ent->GetChildren().empty()) {
			flags |= ImGuiTreeNodeFlags_Leaf;
		}
		if (SEContext::Get().selected == ent) {
			flags |= ImGuiTreeNodeFlags_Selected;
		}

		float rowStartX = ImGui::GetCursorPosX();
		float rowStartY = ImGui::GetCursorPosY();

		if (SEContext::Get().renameing == ent) {
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.0f);
		}
		const std::string& entName = ent->GetName();
		const char* entLabel = entName.empty() ? "(unnamed)" : entName.c_str();
		bool isLogicalEntity = !ent->HasComponent<Six::STransform>();
		bool isEnabled = ent->GetEnable();
		if (isLogicalEntity) {
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.85f, 0.25f, 1.0f));
		}
		if (!isEnabled)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.75f, 0.75f, 1.f));
		}
		bool opened = ImGui::TreeNodeEx((void*)(uintptr_t)ent, flags, "%s", entLabel);
		ImGui::PopStyleColor(isLogicalEntity+!isEnabled);
		if (SEContext::Get().renameing == ent) {
			ImGui::PopStyleVar();
			ImGui::SetCursorPosX(rowStartX + ImGui::GetTreeNodeToLabelSpacing());
			ImGui::SetCursorPosY(rowStartY);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (m_focusNextFrame) {
				ImGui::SetKeyboardFocusHere();
				m_focusNextFrame = false;
			}

			bool confirm = ImGui::InputText("##RenameInput", m_renameBuffer, sizeof(m_renameBuffer),
				ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);

			// 回车确认 / ESC 取消 / 鼠标点别处取消
			if (confirm) {
				// ★ 不允许把名字清空 —— 清空后树上就是一个看不见的空白节点,
				//   既分不清是哪个实体, 也没法再点回去重命名。
				if (m_renameBuffer[0] != '\0') {
					ent->SetName(std::string(m_renameBuffer));
				}
				SEContext::Get().renameing = nullptr;
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsItemDeactivated()) {
				SEContext::Get().renameing = nullptr;
			}
		}
		else {
			// 5. 没在重命名时，才处理点击选中
			if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
				SEContext::Get().selected = ent;
			}
		}
		// =========================================================

		// 6. 右键菜单（保持原样）
		if (ImGui::BeginPopupContextItem()) {
			if (ImGui::MenuItem("Create Child Entity")) {
				auto* newChild = ent->CreateChild("New Child");
				if (newChild) newChild->CreateComponent<Six::STransform>();
				ent->MarkDirty();         // ★ 新建子实体 -> 场景脏
			}
			if (ImGui::MenuItem("Create Logical Child Entity")) {
				ent->CreateChild("New Child");
				ent->MarkDirty();         // ★ 新建子实体 -> 场景脏
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Create Parent Entity")) {
				auto* newParent = ent->CreateParent("New Parent");
				if (newParent) newParent->CreateComponent<Six::STransform>();
				ent->MarkDirty();         // ★ 新建父实体 -> 场景脏
			}
			if (ImGui::MenuItem("Create Logical Parent Entity")) {
				ent->CreateParent("New Parent");
				ent->MarkDirty();         // ★ 新建父实体 -> 场景脏
			}
			ImGui::Separator();

			if (ImGui::MenuItem("Delete Entity")) {
				if (SEContext::Get().selected == ent) {
					SEContext::Get().selected = nullptr;
				}
				// ★ 必须在 Delete 之前标脏: Delete() 内部是 delete this,
				//   之后 ent 就是野指针了。
				ent->MarkDirty();
				ent->Delete();
				ImGui::EndPopup();
				if (opened) ImGui::TreePop();
				ImGui::PopID();
				return;
			}
			ImGui::EndPopup();
		}

		// 7. 递归渲染子节点（保持原样）
		if (opened) {
			for (auto* child : ent->GetChildren()) {
				DrawEntityTree(scn, child);
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	REGISTER_PANEL(SEHierarchy, "Hierarchy");
}
