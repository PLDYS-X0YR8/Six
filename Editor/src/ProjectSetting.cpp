#include "ProjectSetting.h"
// ★ SProjConfig 的完整定义(值类型 + P 版本取值):
//   这个头会拖进 json.hpp, 但只有这一个 TU 需要它。
#include "Core/Project/ProjectConf.h"

namespace SixEditor {
	void SEProjSetting::Render() {
		if (m_open) {
			if (ImGui::Begin("Project Setting", &m_open))
			{
				// ★ 没有项目(没找到 *.sixproj.json) -> 面板没东西可显示, 直接跳过
				if (!Six::SAppContext::Project()) {
					ImGui::TextDisabled("No project loaded");
					ImGui::End();
					return;
				}
				float footerHeight = 45.0f;
				ImVec2 fullAvail = ImGui::GetContentRegionAvail();
				float contentHeight = fullAvail.y - footerHeight;
				ImGui::BeginChild("MainContentArea", ImVec2(0, contentHeight), false);

				// --- 左侧分类 ---
				float leftPanelWidth = 180.0f;
				ImGui::BeginChild("SettingCategories", ImVec2(leftPanelWidth, 0), false);
				static int selectedCategory = 0;
				std::vector<std::string> categories;
				categories.push_back("Generial");
				auto names = Six::SGetProject()->GetAllConfigNames();
				categories.reserve(categories.size() + names.size());
				categories.insert(categories.end(), names.begin(), names.end());
				for (int i = 0; i < categories.size(); i++) {
					const char* label = categories[i].empty() ? "(unnamed)" : categories[i].c_str();
					ImGui::PushID(i);
					if (ImGui::Selectable(label, selectedCategory == i)) {
						selectedCategory = i;
					}
					ImGui::PopID();
				}
				ImGui::EndChild();

				// --- 竖分割线（保留你原来的画线逻辑）---
				ImGui::SameLine();
				ImVec2 linePos = ImGui::GetCursorScreenPos();
				ImGui::GetWindowDrawList()->AddLine(
					ImVec2(linePos.x, linePos.y),
					ImVec2(linePos.x, linePos.y + contentHeight),
					ImGui::GetColorU32(ImGuiCol_Border),
					1.0f
				);
				ImGui::Dummy(ImVec2(10.0f, 0.0f));
				ImGui::SameLine();

				// --- 右侧内容区 ---
				ImGui::BeginChild("SettingContent", ImVec2(0, 0), false); // 高度填满
				if (selectedCategory == 0)
				{

					ImGui::PushID(categories[0].c_str());
					ImGui::Text("General Settings");
					ImGui::Separator();

					ImGui::Text("Project Name");
					ImGui::SameLine();
					ImGui::InputText("##Name", Six::SAppContext::Project()->GetSetting()->GetNameP());

					ImGui::Text("Project Entry Point");
					ImGui::SameLine();
					static int idx = -1;
					auto& scenes = Six::SGetProject()->GetSetting()->GetScenes();
					if (!scenes.empty()) {
					// ★ 每次都按当前 Entry Point 重新对齐下拉框:
					//   换了项目之后场景列表整个换掉了, 旧的 idx 指向的是别的项目的场景。
					const std::string& entry = Six::SGetProject()->GetSetting()->GetEntryPoint();
					int found = -1;
					for (int i = 0; i < static_cast<int>(scenes.size()); ++i) {
						if (scenes[i] && scenes[i]->GetName() == entry) { found = i; break; }
					}
					if (found >= 0) idx = found;
					else if (idx < 0 || idx >= static_cast<int>(scenes.size())) idx = 0;
					auto getSceneName = [](void* data, int index) -> const char* {
						auto& sceneList = *(static_cast<std::vector<std::shared_ptr<Six::SSceneTree>>*>(data));
						// ★ 空名字同样不能直接进 ImGui::Combo(理由同上面的 Selectable)
						const std::string& n = sceneList[index]->GetName();
						return n.empty() ? "(unnamed)" : n.c_str();
						};
					if (ImGui::Combo("##scenes", &idx, getSceneName, &scenes, static_cast<int>(scenes.size()))) {
						*Six::SGetProject()->GetSetting()->GetEntryPointP() = scenes[idx]->GetName();
					}
				}
				ImGui::PopID();
				}
				else
				{
					// ★ 配置集: 键值表 + 按类型直接编辑
					//   值从 SProjConfig 的物化缓存取(指针稳定, 能直接绑给 ImGui 控件)
					//   改完点下面的 Save -> SProjSetting::Save() 按配置集写回它自己的文件
					const std::string& cfgName = categories[selectedCategory];
					Six::SProjConfig* conf = Six::SGetProject()->GetSetting()->GetConfigByName(cfgName);
					if (!conf) {
						ImGui::TextDisabled("配置集不存在: %s", cfgName.c_str());
					}
					else {
						ImGui::TextUnformatted(cfgName.c_str());
						ImGui::TextDisabled("%s", conf->GetPath().ToString().c_str());
						ImGui::Separator();

						const auto keys = conf->GetKeys();
						if (keys.empty()) {
							ImGui::TextDisabled("(这个配置集还没有配置项)");
						}
						else if (ImGui::BeginTable("##ConfItems", 2,
							ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp,
							ImVec2(0, 0))) {
							ImGui::TableSetupColumn("Key");
							ImGui::TableSetupColumn("Value");
							ImGui::TableHeadersRow();
							for (const auto& key : keys) {
								ImGui::TableNextRow();
								ImGui::TableSetColumnIndex(0);
								ImGui::TextUnformatted(key.c_str());
								ImGui::TableSetColumnIndex(1);
								ImGui::PushID(key.c_str());
								switch (conf->GetValueType(key)) {
								case Six::SConfValueType::Bool: {
									if (bool* v = conf->GetBoolP(key)) ImGui::Checkbox("##value", v);
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								case Six::SConfValueType::Int: {
									if (int* v = conf->GetIntP(key)) ImGui::InputInt("##value", v);
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								case Six::SConfValueType::Float: {
									if (float* v = conf->GetFloatP(key)) ImGui::InputFloat("##value", v);
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								case Six::SConfValueType::Array: {
									if (std::string* v = conf->GetArrayJsonP(key))
										ImGui::InputTextMultiline("##value", v, ImVec2(-1, 0), ImGuiInputTextFlags_AllowTabInput);
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								case Six::SConfValueType::Color: {
									// ★ 颜色选择器: 4 个 float(r,g,b,a), 指针稳定可直接绑
									if (float* v = conf->GetColorP(key)) {
										ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
										ImGui::ColorEdit4("##value", v, ImGuiColorEditFlags_AlphaBar);
									}
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								default: {
									if (std::string* v = conf->GetStrP(key)) ImGui::InputText("##value", v);
									else ImGui::TextDisabled("(类型不符)");
									break;
								}
								}
								ImGui::PopID();
							}
							ImGui::EndTable();
						}
						ImGui::Separator();
					}
				}
				ImGui::EndChild(); // 结束右侧内容区

				ImGui::EndChild(); // 结束上方主内容区

				// ==========================================
				// 3. 底部操作栏（你要的水平分割线）
				// ==========================================
				ImGui::Separator(); // <--- 这里就是贯穿左右的水平分割线

				// 为了美观，稍微往下挪一点按钮
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 5.0f);

				// 靠右对齐
				float buttonWidth = 100.0f;
				float buttonHeight = 30.0f;
				float padding = 10.0f;

				// 将按钮推到最右侧
				ImGui::SetCursorPosX(ImGui::GetWindowWidth() - buttonWidth - padding);

				// 绘制 Save 按钮
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.8f, 1.0f)); // 蓝色
				if (ImGui::Button("Save", ImVec2(buttonWidth, buttonHeight))) {
					if (Six::SSaveProjectConfig()) {
						SIXLOG(Six::SLogLevel::Info, "Project settings saved successfully.", "ProjectSetting");
					}
					else {
						SIXLOG(Six::SLogLevel::Error, "Failed to save project settings - see the log for details.", "ProjectSetting");
					}
				}
				ImGui::PopStyleColor();

			}
			ImGui::End();
		}
	}
	REGISTER_PANEL(SEProjSetting, "Project Setting");
	void SEProjSetting::OnInit() { SetOpen(false); }
}