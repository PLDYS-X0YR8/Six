#include "Log.h"

namespace SixEditor {
	static ImVec4 GetLogColor(Six::SLogLevel level) {
		switch (level) {
		case Six::SLogLevel::Debug:   return ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
		case Six::SLogLevel::Info:    return ImVec4(0.00f, 1.00f, 0.50f, 1.0f);
		case Six::SLogLevel::Warning: return ImVec4(1.00f, 0.80f, 0.20f, 1.0f);
		case Six::SLogLevel::Error:   return ImVec4(1.00f, 0.30f, 0.30f, 1.0f);
		case Six::SLogLevel::Fatal:   return ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
		default:                      return ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
		}
	}

	static ImVec4 GetLogBGColor(Six::SLogLevel level) {
		switch (level) {
		case Six::SLogLevel::Debug:   return ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
		case Six::SLogLevel::Info:    return ImVec4(0.00f, 0.33f, 0.16f, 1.0f);
		case Six::SLogLevel::Warning: return ImVec4(0.33f, 0.26f, 0.06f, 1.0f);
		case Six::SLogLevel::Error:   return ImVec4(0.40f, 0.10f, 0.10f, 1.0f);
		case Six::SLogLevel::Fatal:   return ImVec4(1.00f, 0.00f, 0.00f, 1.0f);
		default:                      return ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
		}
	}
	void SELogWin::Render() {
		if(m_open){
			if (ImGui::Begin("Log", &m_open))
			{
				static int selected = 0;
				static std::string filter;
				ImGui::SetNextItemWidth(-150.0f);
				ImGui::InputTextWithHint("##ContentFilter", "filter text", &filter);
				const char* items[] = { "Debug","Info","Warning","Error","Fatal" };
				static int current_item = 0;
				ImGui::SameLine();
				ImGui::TextUnformatted("log type:");
				ImGui::SameLine();
				ImGui::SetNextItemWidth(80.f);
				ImGui::Combo("##logType", &current_item, items, IM_ARRAYSIZE(items));
				m_filterLevel = static_cast<Six::SLogLevel>(current_item);
				ImGui::Checkbox("Show Filename", &show_filename);ImGui::SameLine();
				ImGui::Checkbox("Show Time", &show_time);ImGui::SameLine();
				ImGui::Checkbox("Show Line", &show_line);ImGui::SameLine();
				if (ImGui::Button("Clear", ImVec2(80, 0)))
				{
					Clear();
				}
				ImGui::Separator();
				int columnCount = 1;
				if (show_time)     ++columnCount;
				if (show_filename) ++columnCount;
				if (show_line)     ++columnCount;

				ImVec2 tableSize(0, -FLT_MIN);
				if (ImGui::BeginTable("##LogMessages", columnCount,
					ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
					tableSize))
				{
					if (show_time)     ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 70.0f);
					ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);
					if (show_filename) ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthFixed, 120.0f);
					if (show_line)     ImGui::TableSetupColumn("Line", ImGuiTableColumnFlags_WidthFixed, 50.0f);

					// 表头（可选，但建议加）
					ImGui::TableHeadersRow();
					for (int i = 0; i < Six::g_GlobalLogMessages.size(); ++i) {
						const auto& msg = Six::g_GlobalLogMessages[i];
						if (!filter.empty()) {
							if (filter[0] == '@') {
								if (msg.category.find(filter.substr(1)) == std::string::npos) {
									continue;
								}
							}
							else {
								if (msg.content.find(filter) == std::string::npos) {
									continue;
								}
							}
						}
						
						if ((int)msg.level < (int)m_filterLevel) continue;

						ImGui::TableNextRow();
						ImGui::PushID(i);
						// 1. 背景色逻辑
						ImVec4 bgColor = GetLogBGColor(msg.level);
						if (bgColor.w > 0.0f) {
							ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(bgColor));
						}

						// 2. 文字颜色逻辑
						ImVec4 textColor = GetLogColor(msg.level);
						ImGui::PushStyleColor(ImGuiCol_Text, textColor);

						int idx = 0;
						if (show_time) {
							ImGui::TableSetColumnIndex(idx++);
							ImGui::TextUnformatted(msg.time.c_str());
						}

						// ★ 3. 核心修改：把 TextUnformatted 换成 Selectable
						ImGui::TableSetColumnIndex(idx++);
						bool is_selected = (selected == i);
						// ★ 空日志内容不能直接进 ImGui::Selectable:
						//   ImHashStr("",0,seed) 对空串直接返回 seed(== 窗口自己的 ID)
						//   -> ItemAdd() 里 IM_ASSERT(id != window->ID) 当场炸。
						const char* content = msg.content.empty() ? "(empty)" : msg.content.c_str();
						if (ImGui::Selectable(content, is_selected, ImGuiSelectableFlags_SpanAllColumns)) {
							selected = i;
						}

						if (ImGui::IsItemHovered() && !msg.category.empty()) {
							ImGui::SetTooltip("%s", msg.category.c_str());
						}

						ImGui::PopStyleColor();
						if (ImGui::BeginPopupContextItem()) {
							if (ImGui::MenuItem("Copy")) {
								std::string copyText;
								if (!msg.time.empty()) {
									copyText += "[" + msg.time + "]";
								}
								if (!msg.category.empty()) {
									copyText += "[" + msg.category + "]";
								}
								copyText += msg.content;

								// 4. (filename:line)
								if (!msg.filename.empty() || msg.line > 0) {
									copyText += "(";
									if (!msg.filename.empty()) {
										copyText += msg.filename;
									}
									if (msg.line > 0) {
										if (!msg.filename.empty()) copyText += ":";
										copyText += std::to_string(msg.line);
									}
									copyText += ")";
								}
								ImGui::SetClipboardText(copyText.c_str());
							}
							ImGui::EndPopup();
						}
						ImGui::PushStyleColor(ImGuiCol_Text, textColor);

						if (show_filename) {
							ImGui::TableSetColumnIndex(idx++);
							ImGui::TextUnformatted(msg.filename.c_str());
						}

						if (show_line) {
							ImGui::TableSetColumnIndex(idx++);
							ImGui::Text("%d", msg.line);
						}
						ImGui::PopID();
						ImGui::PopStyleColor();
					}

					ImGui::EndTable();
				}
			}
			ImGui::End();
		}
	}

	void SELogWin::Clear() {
		Six::g_GlobalLogMessages.clear();
	}

	void SELogWin::Send(Six::SLogLevel level, const std::string& content, const std::string& category, const std::string& filename, const std::string& time, int line) {
		Six::SLogMessage message{ level, content, category, filename, time, line };
		Six::g_GlobalLogMessages.push_back(message);
	}

	void  SELogWin::Send(Six::SLogMessage message) {
		Six::g_GlobalLogMessages.push_back(message);
	}
	REGISTER_PANEL_FACTORY(Logger, "Logger", []() -> SixEditor::SEPanelRegistry::PanelPtr {
		auto* logger = static_cast<SELogWin*>(Six::CreateLogger());
		return std::unique_ptr<SixEditor::SEPanel>(logger);
		});

	void SELogWin::OnInit() {
		Six::SAppContext::SetLogger(this);
	}
}