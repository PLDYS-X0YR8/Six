#pragma once
#include "PanelBase.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <SixEngine.h>
#include "Log.h"

namespace SixEditor {
	class SEProjSetting :public SEPanel {
	public:

		virtual bool IsImportant() override {return false;}
		void Render() override;
		void OnInit() override;
		const char* GetTitle() override {
			return "Project Setting";
		}
		void OnEvent(Six::SEvent& e) override {};
	};
}