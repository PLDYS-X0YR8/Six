#include "About.h"
#include <SixEngine.h>

namespace SixEditor {

	REGISTER_PANEL(SEAbout, "About");
	void SEAbout::OnEvent(Six::SEvent& ev)
	{
	}
	void SEAbout::Render()
	{
		if (m_open) {
			ImGui::SetNextWindowBgAlpha(0.85f);
			if (ImGui::Begin("About", &m_open, ImGuiWindowFlags_NoResize))
			{
				ImGui::SetWindowSize("About", { 500,500 });
				Six::STexture* myIconTex = Six::STexture::Create(Six::SPath("#Icon/logo128.png"));
				ImTextureID sixLogo = (ImTextureID)(intptr_t)myIconTex->GetID();
				ImGui::SetCursorPosX(150);
				ImGui::Image({ sixLogo }, ImVec2(200, 200), {0,1}, {1,0});
				ImGui::Separator();
				ImGui::PushFont(NULL, 25.f);
				auto textcenter = [](const char* text) {
					auto textWidth = ImGui::CalcTextSize(text).x;
					ImGui::SetCursorPosX((500 - textWidth) * 0.5f);
					ImGui::TextUnformatted(text);
					};
				textcenter("Version: v0.Merry.Christmas");
				textcenter("Author: ItYu5");
				ImGui::PopFont();
			}
			ImGui::End();
		}
	}
}
