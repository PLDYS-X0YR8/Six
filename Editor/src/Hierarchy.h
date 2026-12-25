#pragma once
#include "PanelBase.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <SixEngine.h>
#include "EditorContext.h"

namespace SixEditor {
	class SEHierarchy :public SEPanel {
	public:
		virtual bool IsImportant() override {return true;}
		void Render() override;
		const char* GetTitle() override { return "Hierarchy"; }
		void OnEvent(Six::SEvent& e) override;
	private:
		void DrawEntityTree(Six::SEntity* scn,Six::SEntity* ent);
		char m_renameBuffer[128] = { 0 }; // 用于接收输入文字的缓冲区
		bool m_focusNextFrame = false;
		Six::SEntity* m_scene = nullptr;
	};
}