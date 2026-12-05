#include "Utils.h"
namespace SixEditor {
    bool ShowConfirmDialog(const char* popupId, const char* title, const char* message, const char* okText, const char* cancelText) {
        bool confirmed = false;

        // 设置模态窗口，注意不要加 ImGuiWindowFlags_AlwaysAutoResize 之外的奇怪 flag
        ImGui::SetNextWindowSize(ImVec2(300, 0), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            ImGui::Text("%s", message);
            ImGui::Separator();

            // 居中放按钮
            float buttonWidth = 100.0f;
            float availWidth = ImGui::GetContentRegionAvail().x;
            float offsetX = (availWidth - (buttonWidth * 2 + 10.0f)) * 0.5f; // 两个按钮加间距居中

            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);

            // 确认按钮（红色警告）
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
            if (ImGui::Button(okText, ImVec2(buttonWidth, 0))) {
                confirmed = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopStyleColor();

            ImGui::SameLine();

            // 取消按钮
            if (ImGui::Button(cancelText, ImVec2(buttonWidth, 0))) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
        return confirmed;
    }
}