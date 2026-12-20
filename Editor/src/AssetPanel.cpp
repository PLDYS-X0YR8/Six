#include "AssetPanel.h"

namespace SixEditor {
	
	REGISTER_PANEL(SEAssetPanel, "Asset Panel");
	void SEAssetPanel::OnEvent(Six::SEvent& ev)
	{
	}
	void SEAssetPanel::Render()
	{
		if (m_open) {
			if (ImGui::Begin("Asset Panel",&m_open))
			{
				ImGui::TextUnformatted("bingbingbing");
			}
			ImGui::End();
		}
	}
}
