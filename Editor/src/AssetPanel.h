#pragma once
#include "PanelBase.h"
#include <imgui.h>

namespace SixEditor {
	class SEAssetPanel :public SEPanel {
	public:
		void OnEvent(Six::SEvent& ev) override;
		void Render() override;
		const char* GetTitle() override { return "Asset Panel"; }
	};

}
